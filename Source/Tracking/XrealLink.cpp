#include "Tracking/XrealLink.h"

#if PLATFORM_WINDOWS || PLATFORM_LINUX || PLATFORM_ANDROID
#define XREAL_HAS_SOCKETS 1
#else
#define XREAL_HAS_SOCKETS 0
#endif

#if XREAL_HAS_SOCKETS

// Winsock has to come before anything that pulls in windows.h, or the old winsock.h it
// includes by default clashes with this one.
#if PLATFORM_WINDOWS
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#endif

#include "Log.h"

#include <atomic>
#include <chrono>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

#if PLATFORM_WINDOWS
typedef SOCKET SocketHandle;
static const SocketHandle kNoSocket = INVALID_SOCKET;
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
typedef int SocketHandle;
static const SocketHandle kNoSocket = -1;
#endif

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

    std::mutex sMutex;              // guards sFusion, sStatus, sAxisSigns, sHostOverride
    Xreal::Fusion sFusion;
    std::string sStatus = "Not started";
    float sAxisSigns[3] = { 1.0f, -1.0f, -1.0f };
    std::string sHostOverride;

    std::thread sThread;
    std::atomic<bool> sRunning(false);
    std::atomic<bool> sTracking(false);
    std::atomic<int> sSampleRate(0);
#if PLATFORM_WINDOWS
    bool sWinsockStarted = false;
#endif

    void SetStatus(const std::string& status)
    {
        std::lock_guard<std::mutex> lock(sMutex);
        if (sStatus != status)
        {
            sStatus = status;
            LogDebug("[XREAL] %s", status.c_str());
        }
    }

    void CloseSocket(SocketHandle s)
    {
        if (s == kNoSocket)
        {
            return;
        }
#if PLATFORM_WINDOWS
        closesocket(s);
#else
        close(s);
#endif
    }

    void SetBlocking(SocketHandle s, bool blocking)
    {
#if PLATFORM_WINDOWS
        u_long mode = blocking ? 0 : 1;
        ioctlsocket(s, FIONBIO, &mode);
#else
        const int flags = fcntl(s, F_GETFL, 0);
        fcntl(s, F_SETFL, blocking ? (flags & ~O_NONBLOCK) : (flags | O_NONBLOCK));
#endif
    }

    // Sleeps in short steps so Stop() never waits long.
    void SleepWhileRunning(int ms)
    {
        for (int waited = 0; waited < ms && sRunning.load(); waited += 50)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }

    SocketHandle Connect(const char* host, std::string& outReason)
    {
        SocketHandle s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (s == kNoSocket)
        {
            outReason = "Could not create a socket";
            return kNoSocket;
        }

#if PLATFORM_ANDROID
        // Only the glasses' own link-local addresses need tying to their network; a simulator
        // on Wi-Fi or on the phone itself is reached the ordinary way.
        if (strncmp(host, "169.254.", 8) == 0)
        {
            std::string prefix(host);
            prefix.erase(prefix.find_last_of('.') + 1);
            if (!XrealAndroid::BindSocketToGlasses(int(s), prefix.c_str(), outReason))
            {
                CloseSocket(s);
                return kNoSocket;
            }
        }
#endif

        sockaddr_in address;
        memset(&address, 0, sizeof(address));
        address.sin_family = AF_INET;
        address.sin_port = htons(kMotionPort);
        if (inet_pton(AF_INET, host, &address.sin_addr) != 1)
        {
            outReason = std::string("Not a usable address: ") + host;
            CloseSocket(s);
            return kNoSocket;
        }

        // Connect without blocking so an unplugged cable costs a second and a half, not the
        // system's own timeout of a minute or more.
        SetBlocking(s, false);
        connect(s, reinterpret_cast<sockaddr*>(&address), sizeof(address));

        fd_set writable;
        FD_ZERO(&writable);
        FD_SET(s, &writable);
        timeval timeout;
        timeout.tv_sec = kConnectTimeoutMs / 1000;
        timeout.tv_usec = (kConnectTimeoutMs % 1000) * 1000;
        const int ready = select(int(s) + 1, nullptr, &writable, nullptr, &timeout);

        int socketError = 0;
#if PLATFORM_WINDOWS
        int errorSize = sizeof(socketError);
        getsockopt(s, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&socketError), &errorSize);
#else
        socklen_t errorSize = sizeof(socketError);
        getsockopt(s, SOL_SOCKET, SO_ERROR, &socketError, &errorSize);
#endif
        if (ready <= 0 || socketError != 0)
        {
            outReason = "Glasses not found. Plug them in over USB-C";
            CloseSocket(s);
            return kNoSocket;
        }

        SetBlocking(s, true);
#if PLATFORM_WINDOWS
        DWORD readTimeout = kReadTimeoutMs;
        setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&readTimeout), sizeof(readTimeout));
#else
        timeval readTimeout;
        readTimeout.tv_sec = kReadTimeoutMs / 1000;
        readTimeout.tv_usec = (kReadTimeoutMs % 1000) * 1000;
        setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &readTimeout, sizeof(readTimeout));
#endif
        return s;
    }

    // Reads until the connection drops, goes silent, or Stop() is called.
    void ReadStream(SocketHandle s)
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
            const int received = int(recv(s, reinterpret_cast<char*>(buffer.data()), int(buffer.size()), 0));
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
            SocketHandle s = Connect(host.c_str(), reason);

            if (s == kNoSocket)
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
            ReadStream(s);
            CloseSocket(s);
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
#if PLATFORM_WINDOWS
        if (!sWinsockStarted)
        {
            WSADATA data;
            sWinsockStarted = (WSAStartup(MAKEWORD(2, 2), &data) == 0);
            if (!sWinsockStarted)
            {
                SetStatus("Windows networking could not be started");
                return;
            }
        }
#endif
        sRunning.store(true);
        SetStatus("Looking for the glasses");
        sThread = std::thread(ThreadMain);
    }

    void Stop()
    {
        sRunning.store(false);
        if (sThread.joinable())
        {
            sThread.join();
        }
#if PLATFORM_WINDOWS
        if (sWinsockStarted)
        {
            WSACleanup();
            sWinsockStarted = false;
        }
#endif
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
    int GetSampleRate() { return 0; }
    std::string GetStatus() { return "XREAL glasses are not supported on this platform"; }
}

#endif
