#include "Camera/XrealCamera.h"

#include "Camera/XrealCameraProtocol.h"
#include "Tracking/XrealLink.h"
#include "Tracking/XrealNet.h"

#if XREAL_HAS_SOCKETS

#include "Log.h"

#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>

namespace
{
    const unsigned short kCameraPort = 52997;
    const int kConnectTimeoutMs = 1500;
    const int kReadTimeoutMs = 500;
    const int kRetryDelayMs = 1000;

    std::mutex sMutex;              // guards sFrame, sFrameIndex, sStatus
    Xreal::CameraFrame sFrame;
    uint64_t sFrameIndex = 0;
    std::string sStatus = "Not started";

    std::thread sThread;
    std::atomic<bool> sRunning(false);
    std::atomic<int> sFrameRate(0);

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
        LogDebug("[XREAL] Camera: %s", status.c_str());
    }

    void SleepWhileRunning(int ms)
    {
        for (int waited = 0; waited < ms && sRunning.load(); waited += 50)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }

    void ReadFrames(XrealNet::Socket socket)
    {
        using Clock = std::chrono::steady_clock;

        Xreal::CameraParser parser;
        Xreal::CameraFrame frame;
        std::vector<uint8_t> buffer(64 * 1024);

        Clock::time_point rateWindow = Clock::now();
        int framesThisWindow = 0;
        bool announced = false;

        while (sRunning.load())
        {
            const int received = XrealNet::Receive(socket, buffer.data(), int(buffer.size()));
            if (received == 0)
            {
                break;
            }

            if (received > 0 && parser.Feed(buffer.data(), size_t(received), frame))
            {
                {
                    std::lock_guard<std::mutex> lock(sMutex);
                    sFrame = frame;
                    ++sFrameIndex;
                }
                ++framesThisWindow;
                if (!announced)
                {
                    announced = true;
                    SetStatus("Receiving " + std::to_string(frame.mWidth) + "x" + std::to_string(frame.mHeight));
                }
            }

            const Clock::time_point now = Clock::now();
            if (now - rateWindow >= std::chrono::seconds(1))
            {
                sFrameRate.store(framesThisWindow);
                if (framesThisWindow == 0 && announced)
                {
                    announced = false;
                    SetStatus("Connected, no picture. The glasses send it only in Anchor mode");
                }
                framesThisWindow = 0;
                rateWindow = now;
            }

            // The motion stream going away means the glasses did.
            if (XrealLink::GetHost().empty())
            {
                break;
            }
        }

        sFrameRate.store(0);
    }

    void ThreadMain()
    {
        while (sRunning.load())
        {
            const std::string host = XrealLink::GetHost();
            if (host.empty())
            {
                SetStatus("Waiting for the glasses");
                SleepWhileRunning(kRetryDelayMs);
                continue;
            }

            std::string reason;
            const XrealNet::Socket socket = XrealNet::Connect(host.c_str(), kCameraPort, kConnectTimeoutMs, kReadTimeoutMs, reason);
            if (socket == XrealNet::kNoSocket)
            {
                SetStatus("The glasses are not offering a camera. Is the XREAL Eye attached?");
                SleepWhileRunning(kRetryDelayMs);
                continue;
            }

            SetStatus("Connected, no picture. The glasses send it only in Anchor mode");
            ReadFrames(socket);
            XrealNet::Close(socket);
            SleepWhileRunning(kRetryDelayMs);
        }
    }
}

namespace XrealCamera
{
    void Start()
    {
        if (sRunning.exchange(true))
        {
            return;
        }
        if (sThread.joinable())
        {
            sThread.join();
        }
        XrealNet::Startup();
        sThread = std::thread(ThreadMain);
    }

    void Stop()
    {
        if (!sRunning.exchange(false))
        {
            return;
        }
        if (sThread.joinable())
        {
            sThread.join();
        }
        XrealNet::Cleanup();
        std::lock_guard<std::mutex> lock(sMutex);
        sStatus = "Not started";
    }

    bool IsStarted()
    {
        return sRunning.load();
    }

    uint64_t GetFrame(uint64_t lastIndex, std::vector<uint8_t>& outRgba, uint32_t& outWidth, uint32_t& outHeight)
    {
        std::lock_guard<std::mutex> lock(sMutex);
        if (sFrameIndex == 0 || sFrameIndex == lastIndex)
        {
            return lastIndex;
        }

        outWidth = sFrame.mWidth;
        outHeight = sFrame.mHeight;
        const size_t pixels = sFrame.mGrey.size();
        outRgba.resize(pixels * 4);
        for (size_t i = 0; i < pixels; ++i)
        {
            const uint8_t grey = sFrame.mGrey[i];
            outRgba[i * 4 + 0] = grey;
            outRgba[i * 4 + 1] = grey;
            outRgba[i * 4 + 2] = grey;
            outRgba[i * 4 + 3] = 255;
        }
        return sFrameIndex;
    }

    int GetFrameRate()
    {
        return sFrameRate.load();
    }

    std::string GetStatus()
    {
        std::lock_guard<std::mutex> lock(sMutex);
        return sStatus;
    }
}

#else  // !XREAL_HAS_SOCKETS

namespace XrealCamera
{
    void Start() {}
    void Stop() {}
    bool IsStarted() { return false; }
    uint64_t GetFrame(uint64_t lastIndex, std::vector<uint8_t>&, uint32_t&, uint32_t&) { return lastIndex; }
    int GetFrameRate() { return 0; }
    std::string GetStatus() { return "XREAL glasses are not supported on this platform"; }
}

#endif
