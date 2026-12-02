#include "Tracking/XrealLink.h"
#include "Tracking/XrealNet.h"

#if XREAL_HAS_SOCKETS

#include "Log.h"

#include <atomic>
#include <chrono>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

namespace
{
    // The glasses offer two kinds of USB network adapter and the host picks one; each has its
    // own fixed address for the glasses.
    const char* const kHosts[] = { "169.254.2.1", "169.254.1.1" };
    const int kHostCount = 2;
    const unsigned short kMotionPort = 52998;

    const int kConnectTimeoutMs = 1500;
    const int kReadTimeoutMs = 1000;
    // Connected but silent for this long means the glasses are not streaming; reconnect.
    const int kSilenceLimitMs = 3500;
    const int kRetryDelayMs = 500;

    std::mutex sMutex;              // guards sFusion, sStatus, sAxisSigns, sHostOverride, sConnectedHost
    Xreal::Fusion sFusion;
    std::string sStatus = "Not started";
    float sAxisSigns[3] = { 1.0f, -1.0f, -1.0f };
    std::string sHostOverride;
    std::string sConnectedHost;     // where the motion stream is coming from right now

    std::thread sThread;
    std::atomic<bool> sRunning(false);
    std::atomic<bool> sTracking(false);
    std::atomic<int> sSampleRate(0);

    void SetStatus(const std::string& status)
    {
        std::lock_guard<std::mutex> lock(sMutex);
        if (sStatus != status)
        {
            sStatus = status;
            LogDebug("[XREAL] %s", status.c_str());
        }
    }

    // Sleeps in short steps so Stop() never waits long.
    void SleepWhileRunning(int ms)
    {
        for (int waited = 0; waited < ms && sRunning.load(); waited += 50)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }

    // Reads until the connection drops, goes silent, or Stop() is called.
    void ReadStream(XrealNet::Socket s)
    {
        using Clock = std::chrono::steady_clock;

        Xreal::StreamParser parser;
        std::vector<Xreal::ImuSample> samples;
        std::vector<uint8_t> buffer(4096);

        Clock::time_point lastSample = Clock::now();
        Clock::time_point rateWindow = lastSample;
        int samplesThisWindow = 0;
        bool announced = false;

        {
            std::lock_guard<std::mutex> lock(sMutex);
            sFusion.Reset();
            sFusion.SetAxisSigns(sAxisSigns[0], sAxisSigns[1], sAxisSigns[2]);
        }

        while (sRunning.load())
        {
            const int received = XrealNet::Receive(s, buffer.data(), int(buffer.size()));
            const Clock::time_point now = Clock::now();

            if (received == 0)
            {
                SetStatus("The glasses closed the connection");
                break;
            }

            if (received > 0)
            {
                samples.clear();
                parser.Feed(buffer.data(), size_t(received), samples);
                if (!samples.empty())
                {
                    std::lock_guard<std::mutex> lock(sMutex);
                    for (size_t i = 0; i < samples.size(); ++i)
                    {
                        sFusion.Update(samples[i]);
                    }
                    if (sFusion.HasPose())
                    {
                        sTracking.store(true);
                    }
                    lastSample = now;
                    samplesThisWindow += int(samples.size());
                }
            }
            // A negative result is a read timeout or an error; either way the silence check
            // below decides whether to give up.

            if (sTracking.load() && !announced)
            {
                announced = true;
                SetStatus("Tracking");
            }

            if (now - rateWindow >= std::chrono::seconds(1))
            {
                sSampleRate.store(samplesThisWindow);
                samplesThisWindow = 0;
                rateWindow = now;
            }

            if (now - lastSample > std::chrono::milliseconds(kSilenceLimitMs))
            {
                SetStatus(parser.GetSkippedBytes() > 0
                    ? "Connected, but the glasses are sending data this addon does not understand"
                    : "Connected, but the glasses are not sending motion data");
                break;
            }
        }

        sTracking.store(false);
        sSampleRate.store(0);
    }

    void ThreadMain()
    {
        int hostIndex = 0;
        while (sRunning.load())
        {
            std::string reason;
            std::string host;
            {
                std::lock_guard<std::mutex> lock(sMutex);
                host = sHostOverride;
            }
            if (host.empty())
            {
                host = kHosts[hostIndex];
                hostIndex = (hostIndex + 1) % kHostCount;
            }
            else
            {
                hostIndex = 0;
            }
            const XrealNet::Socket s = XrealNet::Connect(host.c_str(), kMotionPort, kConnectTimeoutMs, kReadTimeoutMs, reason);

            if (s == XrealNet::kNoSocket)
            {
                // Only report after both addresses have been tried.
                if (hostIndex == 0)
                {
                    SetStatus(reason);
                    SleepWhileRunning(kRetryDelayMs);
                }
                continue;
            }

            SetStatus("Connected, waiting for motion data");
            {
                std::lock_guard<std::mutex> lock(sMutex);
                sConnectedHost = host;
            }
            ReadStream(s);
            {
                std::lock_guard<std::mutex> lock(sMutex);
                sConnectedHost.clear();
            }
            XrealNet::Close(s);
            SleepWhileRunning(kRetryDelayMs);
        }
    }
}

namespace XrealLink
{
    bool IsSupported()
    {
        return true;
    }

    void Start()
    {
        if (sRunning.load())
        {
            return;
        }
        // A thread that ended by itself must still be joined before it can be replaced.
        if (sThread.joinable())
        {
            sThread.join();
        }
        if (!XrealNet::Startup())
        {
            SetStatus("Networking could not be started");
            return;
        }
        sRunning.store(true);
        SetStatus("Looking for the glasses");
        sThread = std::thread(ThreadMain);
    }

    void Stop()
    {
        const bool wasRunning = sRunning.exchange(false);
        if (sThread.joinable())
        {
            sThread.join();
        }
        if (wasRunning)
        {
            XrealNet::Cleanup();
        }
        sTracking.store(false);
        std::lock_guard<std::mutex> lock(sMutex);
        sStatus = "Not started";
    }

    bool IsStarted()
    {
        return sRunning.load();
    }

    bool IsTracking()
    {
        return sTracking.load();
    }

    Xreal::Quat GetView()
    {
        std::lock_guard<std::mutex> lock(sMutex);
        return sFusion.GetView();
    }

    void Recenter()
    {
        std::lock_guard<std::mutex> lock(sMutex);
        sFusion.Recenter();
    }

    void SetAxisSigns(float x, float y, float z)
    {
        std::lock_guard<std::mutex> lock(sMutex);
        sAxisSigns[0] = x;
        sAxisSigns[1] = y;
        sAxisSigns[2] = z;
        sFusion.SetAxisSigns(x, y, z);
    }

    void SetHost(const std::string& host)
    {
        std::lock_guard<std::mutex> lock(sMutex);
        sHostOverride = host;
    }

    std::string GetHost()
    {
        std::lock_guard<std::mutex> lock(sMutex);
        return sConnectedHost;
    }

    int GetSampleRate()
    {
        return sSampleRate.load();
    }

    std::string GetStatus()
    {
        std::lock_guard<std::mutex> lock(sMutex);
        return sStatus;
    }
}

#else  // !XREAL_HAS_SOCKETS

namespace XrealLink
{
    bool IsSupported() { return false; }
    void Start() {}
    void Stop() {}
    bool IsStarted() { return false; }
    bool IsTracking() { return false; }
    Xreal::Quat GetView() { return Xreal::Quat(); }
    void Recenter() {}
    void SetAxisSigns(float, float, float) {}
    void SetHost(const std::string&) {}
    std::string GetHost() { return std::string(); }
    int GetSampleRate() { return 0; }
    std::string GetStatus() { return "XREAL glasses are not supported on this platform"; }
}

#endif
