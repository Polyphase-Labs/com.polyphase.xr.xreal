#include "Tracking/XrealNet.h"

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
#endif

#include <cstring>
#include <mutex>

namespace
{
#if PLATFORM_WINDOWS
    typedef SOCKET NativeSocket;
    std::mutex sStartupMutex;
    int sStartupCount = 0;
#else
    typedef int NativeSocket;
#endif

    NativeSocket ToNative(XrealNet::Socket socket)
    {
        return NativeSocket(socket);
    }

    void SetBlocking(NativeSocket s, bool blocking)
    {
#if PLATFORM_WINDOWS
        u_long mode = blocking ? 0 : 1;
        ioctlsocket(s, FIONBIO, &mode);
#else
        const int flags = fcntl(s, F_GETFL, 0);
        fcntl(s, F_SETFL, blocking ? (flags & ~O_NONBLOCK) : (flags | O_NONBLOCK));
#endif
    }
}

namespace XrealNet
{
    bool Startup()
    {
#if PLATFORM_WINDOWS
        std::lock_guard<std::mutex> lock(sStartupMutex);
        if (sStartupCount == 0)
        {
            WSADATA data;
            if (WSAStartup(MAKEWORD(2, 2), &data) != 0)
            {
                return false;
            }
        }
        ++sStartupCount;
#endif
        return true;
    }

    void Cleanup()
    {
#if PLATFORM_WINDOWS
        std::lock_guard<std::mutex> lock(sStartupMutex);
        if (sStartupCount > 0 && --sStartupCount == 0)
        {
            WSACleanup();
        }
#endif
    }

    void Close(Socket socket)
    {
        if (socket == kNoSocket)
        {
            return;
        }
#if PLATFORM_WINDOWS
        closesocket(ToNative(socket));
#else
        close(ToNative(socket));
#endif
    }

    Socket Connect(const char* host, unsigned short port, int connectTimeoutMs, int readTimeoutMs, std::string& outReason)
    {
        const NativeSocket s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
#if PLATFORM_WINDOWS
        if (s == INVALID_SOCKET)
#else
        if (s < 0)
#endif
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
                Close(Socket(s));
                return kNoSocket;
            }
        }
#endif

        sockaddr_in address;
        memset(&address, 0, sizeof(address));
        address.sin_family = AF_INET;
        address.sin_port = htons(port);
        if (inet_pton(AF_INET, host, &address.sin_addr) != 1)
        {
            outReason = std::string("Not a usable address: ") + host;
            Close(Socket(s));
            return kNoSocket;
        }

        SetBlocking(s, false);
        connect(s, reinterpret_cast<sockaddr*>(&address), sizeof(address));

        fd_set writable;
        FD_ZERO(&writable);
        FD_SET(s, &writable);
        timeval timeout;
        timeout.tv_sec = connectTimeoutMs / 1000;
        timeout.tv_usec = (connectTimeoutMs % 1000) * 1000;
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
            Close(Socket(s));
            return kNoSocket;
        }

        SetBlocking(s, true);
#if PLATFORM_WINDOWS
        DWORD readTimeout = DWORD(readTimeoutMs);
        setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&readTimeout), sizeof(readTimeout));
#else
        timeval readTimeout;
        readTimeout.tv_sec = readTimeoutMs / 1000;
        readTimeout.tv_usec = (readTimeoutMs % 1000) * 1000;
        setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &readTimeout, sizeof(readTimeout));
#endif
        return Socket(s);
    }

    int Receive(Socket socket, uint8_t* buffer, int size)
    {
        return int(recv(ToNative(socket), reinterpret_cast<char*>(buffer), size, 0));
    }

    bool SendAll(Socket socket, const uint8_t* data, int size)
    {
        int sent = 0;
        while (sent < size)
        {
            const int n = int(send(ToNative(socket), reinterpret_cast<const char*>(data + sent), size - sent, 0));
            if (n <= 0)
            {
                return false;
            }
            sent += n;
        }
        return true;
    }
}

#endif
