#include "Control/XrealControl.h"

#include "Control/XrealControlProtocol.h"
#include "Tracking/XrealLink.h"
#include "Tracking/XrealNet.h"

#if XREAL_HAS_SOCKETS

#include "Log.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

namespace
{
    const unsigned short kControlPort = 52999;
    const int kConnectTimeoutMs = 1500;
    // Short, because the same read is used to notice the glasses' own unprompted messages
    // between requests.
    const int kReadTimeoutMs = 100;
    const int kReplyTimeoutMs = 2500;
    // After a mode change the glasses drop the picture and refuse requests for a moment.
    const int kSettleAfterModeChangeMs = 3000;

    struct Request
    {
        uint16_t mMessage = 0;
        bool mHasValue = false;
        uint32_t mValue = 0;
    };

    std::mutex sMutex;                  // guards sQueue, sStatus
    std::condition_variable sWake;
    std::deque<Request> sQueue;
    std::string sStatus = "Nothing asked yet";

    std::thread sThread;
    std::atomic<bool> sRunning(false);
    std::atomic<int> sInputMode(-1);
    std::atomic<int> sEdidIndex(-1);
    std::atomic<int> sBrightness(-1);
    uint32_t sNextTransaction = 1;

    // The connection stays open between requests. The glasses tie some things to the
    // connection that asked for them: the camera stops sending a moment after the connection
    // that started it closes. Only the control thread touches these.
    XrealNet::Socket sSocket = XrealNet::kNoSocket;
    std::string sSocketHost;

    void CloseConnection()
    {
        if (sSocket != XrealNet::kNoSocket)
        {
            XrealNet::Close(sSocket);
            sSocket = XrealNet::kNoSocket;
        }
        sSocketHost.clear();
    }

    void SetStatus(const std::string& status)
    {
        {
            std::lock_guard<std::mutex> lock(sMutex);
            if (sStatus == status)
            {
                return;
            }
            sStatus = status;
        }
        LogDebug("[XREAL] Control: %s", status.c_str());
    }

    const char* NameOf(uint16_t message)
    {
        switch (message)
        {
        case Xreal::kSetBrightness: return "set brightness";
        case Xreal::kGetEdidIndex:  return "read picture format";
        case Xreal::kGetInputMode:  return "read 3D mode";
        case Xreal::kSetInputMode:  return "set 3D mode";
        case Xreal::kCameraCreate:  return "prepare the camera";
        case Xreal::kCameraStart:   return "start the camera";
        case Xreal::kColorCameraStart: return "start the colour camera";
        case Xreal::kColorCameraStop:  return "stop the colour camera";
        default:                    return "request";
        }
    }

    // Sends one request on an open connection and waits for its reply.
    bool Exchange(XrealNet::Socket socket, const Request& request, Xreal::ControlReply& outReply)
    {
        using Clock = std::chrono::steady_clock;

        const uint32_t transaction = sNextTransaction++;
        if (sNextTransaction > 0x7FFFFFF0u)
        {
            sNextTransaction = 1;
        }

        const std::vector<uint8_t> frame = Xreal::BuildRequest(request.mMessage, transaction, request.mHasValue, request.mValue);
        if (!XrealNet::SendAll(socket, frame.data(), int(frame.size())))
        {
            return false;
        }

        std::vector<uint8_t> pending;
        std::vector<uint8_t> buffer(4096);
        const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(kReplyTimeoutMs);

        while (sRunning.load() && Clock::now() < deadline)
        {
            const int received = XrealNet::Receive(socket, buffer.data(), int(buffer.size()));
            if (received == 0)
            {
                return false;
            }
            if (received < 0)
            {
                continue;  // read timeout; keep waiting until the deadline
            }

            pending.insert(pending.end(), buffer.begin(), buffer.begin() + received);
            size_t used = 0;
            outReply = Xreal::FindReply(pending.data(), pending.size(), request.mMessage, transaction, used);
            if (outReply.mFound)
            {
                return true;
            }
            pending.erase(pending.begin(), pending.begin() + used);
        }
        return false;
    }

    void Remember(const Request& request, const Xreal::ControlReply& reply)
    {
        switch (request.mMessage)
        {
        case Xreal::kGetInputMode:  sInputMode.store(int(reply.mValue)); break;
        case Xreal::kGetEdidIndex:  sEdidIndex.store(int(reply.mValue)); break;
        case Xreal::kSetInputMode:  sInputMode.store(int(request.mValue)); break;
        case Xreal::kSetBrightness: sBrightness.store(int(request.mValue)); break;
        default: break;
        }
    }

    void Handle(const Request& request)
    {
        const std::string host = XrealLink::GetHost();
        if (host.empty())
        {
            SetStatus("The glasses are not connected");
            return;
        }

        if (sSocket != XrealNet::kNoSocket && sSocketHost != host)
        {
            CloseConnection();
        }

        Xreal::ControlReply reply;
        bool answered = false;
        // Two tries: a connection left open from earlier may have gone stale without notice.
        for (int attempt = 0; attempt < 2 && !answered && sRunning.load(); ++attempt)
        {
            if (sSocket == XrealNet::kNoSocket)
            {
                std::string reason;
                sSocket = XrealNet::Connect(host.c_str(), kControlPort, kConnectTimeoutMs, kReadTimeoutMs, reason);
                if (sSocket == XrealNet::kNoSocket)
                {
                    SetStatus("Could not reach the glasses' control port");
                    return;
                }
                sSocketHost = host;
            }

            answered = Exchange(sSocket, request, reply);
            if (!answered)
            {
                CloseConnection();
            }
        }

        if (!answered)
        {
            SetStatus(std::string("No answer to ") + NameOf(request.mMessage));
        }
        else if (reply.mRefused)
        {
            SetStatus(std::string("The glasses refused to ") + NameOf(request.mMessage) + " (status " + std::to_string(reply.mValue) + ")");
        }
        else
        {
            Remember(request, reply);
            if (request.mMessage == Xreal::kGetEdidIndex)
            {
                // Logged every time on purpose: reading this with the glasses set to a mode by
                // hand is how the numbers for modes nobody has identified yet get found.
                LogDebug("[XREAL] Glasses report 3D mode %d, picture format %d", sInputMode.load(), sEdidIndex.load());
            }
            SetStatus(std::string("Done: ") + NameOf(request.mMessage));
        }

        if (answered && !reply.mRefused && request.mMessage == Xreal::kSetInputMode)
        {
            for (int waited = 0; waited < kSettleAfterModeChangeMs && sRunning.load(); waited += 100)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        }
    }

    void ThreadMain()
    {
        while (sRunning.load())
        {
            Request request;
            bool haveRequest = false;
            {
                std::unique_lock<std::mutex> lock(sMutex);
                sWake.wait_for(lock, std::chrono::milliseconds(200), [] { return !sQueue.empty() || !sRunning.load(); });
                if (!sRunning.load())
                {
                    break;
                }
                if (!sQueue.empty())
                {
                    request = sQueue.front();
                    sQueue.pop_front();
                    haveRequest = true;
                }
            }

            if (haveRequest)
            {
                Handle(request);
            }
            else if (sSocket != XrealNet::kNoSocket)
            {
                // Nothing to send. Read and discard whatever the glasses have sent unprompted,
                // and notice if they have gone.
                uint8_t scratch[2048];
                const int received = XrealNet::Receive(sSocket, scratch, int(sizeof(scratch)));
                if (received == 0 || XrealLink::GetHost() != sSocketHost)
                {
                    CloseConnection();
                }
            }
        }
        CloseConnection();
    }

    void Enqueue(uint16_t message, bool hasValue, uint32_t value)
    {
        // The last line of defence. Nothing outside the short list ever reaches the glasses.
        if (!Xreal::IsAllowed(message, hasValue, value))
        {
            SetStatus("That request is not one this addon sends");
            return;
        }

        if (!sRunning.exchange(true))
        {
            if (sThread.joinable())
            {
                sThread.join();
            }
            XrealNet::Startup();
            sThread = std::thread(ThreadMain);
        }

        Request request;
        request.mMessage = message;
        request.mHasValue = hasValue;
        request.mValue = value;
        {
            std::lock_guard<std::mutex> lock(sMutex);
            sQueue.push_back(request);
        }
        sWake.notify_one();
    }
}

namespace XrealControl
{
    int GetInputMode() { return sInputMode.load(); }
    int GetEdidIndex() { return sEdidIndex.load(); }
    int GetBrightness() { return sBrightness.load(); }

    void Refresh()
    {
        Enqueue(Xreal::kGetInputMode, false, 0);
        Enqueue(Xreal::kGetEdidIndex, false, 0);
    }

    void SetFullSbs(bool on)
    {
        Enqueue(Xreal::kSetInputMode, true, on ? 1u : 0u);
        Enqueue(Xreal::kGetInputMode, false, 0);
        Enqueue(Xreal::kGetEdidIndex, false, 0);
    }

    void SetBrightness(int level)
    {
        if (level < 0) level = 0;
        if (level > 9) level = 9;
        Enqueue(Xreal::kSetBrightness, true, uint32_t(level));
    }

    void RequestCameraStart()
    {
        Enqueue(Xreal::kCameraCreate, false, 0);
        Enqueue(Xreal::kCameraStart, false, 0);
    }

    void RequestColorCamera(bool on)
    {
        // A stop first, even when starting. If the camera was left running, joining its video
        // partway through gives the decoder nothing it can begin from; stopping and starting
        // makes the glasses send a fresh beginning. The glasses refuse a stop when nothing is
        // running, which does no harm.
        Enqueue(Xreal::kColorCameraStop, false, 0);
        if (on)
        {
            Enqueue(Xreal::kColorCameraStart, false, 0);
        }
    }

    std::string GetStatus()
    {
        std::lock_guard<std::mutex> lock(sMutex);
        return sStatus;
    }

    void Shutdown()
    {
        if (!sRunning.exchange(false))
        {
            return;
        }
        sWake.notify_all();
        if (sThread.joinable())
        {
            sThread.join();
        }
        XrealNet::Cleanup();
        std::lock_guard<std::mutex> lock(sMutex);
        sQueue.clear();
    }
}

#else  // !XREAL_HAS_SOCKETS

namespace XrealControl
{
    int GetInputMode() { return -1; }
    int GetEdidIndex() { return -1; }
    int GetBrightness() { return -1; }
    void Refresh() {}
    void SetFullSbs(bool) {}
    void SetBrightness(int) {}
    void RequestCameraStart() {}
    void RequestColorCamera(bool) {}
    std::string GetStatus() { return "XREAL glasses are not supported on this platform"; }
    void Shutdown() {}
}

#endif
