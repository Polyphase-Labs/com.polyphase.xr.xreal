#include "Camera/XrealCamera.h"

#include "Camera/XrealCameraProtocol.h"
#include "Tracking/XrealLink.h"
#include "Tracking/XrealNet.h"

#if XREAL_HAS_SOCKETS

#include "Log.h"

#include <atomic>
#include <chrono>
#include <cstdio>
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
    std::atomic<int> sQuarterTurns(1);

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
        int bytesThisWindow = 0;
        bool announced = false;
        bool dumped = false;

        while (sRunning.load())
        {
            const int received = XrealNet::Receive(socket, buffer.data(), int(buffer.size()));
            if (received == 0)
            {
                break;
            }

            if (received > 0)
            {
                bytesThisWindow += received;
                if (!dumped)
                {
                    // Written once per connection. If the glasses send a layout this addon does
                    // not know, these bytes are what is needed to work it out.
                    dumped = true;
                    char hex[3 * 64 + 1] = {};
                    const int shown = (received < 64) ? received : 64;
                    for (int i = 0; i < shown; ++i)
                    {
                        snprintf(hex + i * 3, 4, "%02x ", buffer[size_t(i)]);
                    }
                    LogDebug("[XREAL] Camera: first bytes: %s", hex);
                }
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
                if (framesThisWindow == 0)
                {
                    announced = false;
                    if (bytesThisWindow > 0)
                    {
                        // Something is coming, just not frames in the known layout.
                        SetStatus("Connected, receiving " + std::to_string(bytesThisWindow / 1024) +
                            " KB/s that is not a picture this addon understands");
                    }
                    else
                    {
                        SetStatus("Connected, nothing arriving");
                    }
                }
                framesThisWindow = 0;
                bytesThisWindow = 0;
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

            SetStatus("Connected, nothing arriving");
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

        const uint32_t srcWidth = sFrame.mWidth;
        const uint32_t srcHeight = sFrame.mHeight;
        const int turns = sQuarterTurns.load() & 3;
        const bool sideways = (turns & 1) != 0;
        outWidth = sideways ? srcHeight : srcWidth;
        outHeight = sideways ? srcWidth : srcHeight;
        outRgba.resize(size_t(outWidth) * outHeight * 4);

        for (uint32_t y = 0; y < outHeight; ++y)
        {
            for (uint32_t x = 0; x < outWidth; ++x)
            {
                // Where this output pixel comes from in the picture as the glasses sent it.
                uint32_t sx = x;
                uint32_t sy = y;
                switch (turns)
                {
                case 1: sx = y;                 sy = srcHeight - 1 - x; break;
                case 2: sx = srcWidth - 1 - x;  sy = srcHeight - 1 - y; break;
                case 3: sx = srcWidth - 1 - y;  sy = x;                 break;
                default: break;
                }
                const uint8_t grey = sFrame.mGrey[size_t(sy) * srcWidth + sx];
                uint8_t* out = outRgba.data() + (size_t(y) * outWidth + x) * 4;
                out[0] = grey;
                out[1] = grey;
                out[2] = grey;
                out[3] = 255;
            }
        }
        return sFrameIndex;
    }

    void SetQuarterTurns(int turns)
    {
        sQuarterTurns.store(turns & 3);
    }

    int GetQuarterTurns()
    {
        return sQuarterTurns.load();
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
    void SetQuarterTurns(int) {}
    int GetQuarterTurns() { return 0; }
    int GetFrameRate() { return 0; }
    std::string GetStatus() { return "XREAL glasses are not supported on this platform"; }
}

#endif
