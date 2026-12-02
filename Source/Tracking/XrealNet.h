#pragma once

// The few socket calls the addon needs, the same on Windows, Linux and Android. On Android a
// connection to the glasses' own address is tied to their network first; see
// XrealNetwork_Android.cpp.

#include <cstdint>
#include <string>

#if PLATFORM_WINDOWS || PLATFORM_LINUX || PLATFORM_ANDROID
#define XREAL_HAS_SOCKETS 1
#else
#define XREAL_HAS_SOCKETS 0
#endif

#if XREAL_HAS_SOCKETS

namespace XrealNet
{
    typedef intptr_t Socket;
    const Socket kNoSocket = -1;

    // Windows needs its socket library started once per user. Calls are counted.
    bool Startup();
    void Cleanup();

    // Connects without ever blocking for longer than connectTimeoutMs, so an unplugged cable
    // costs a moment and not the system's own minute-long timeout. Reads on the returned socket
    // give up after readTimeoutMs.
    Socket Connect(const char* host, unsigned short port, int connectTimeoutMs, int readTimeoutMs, std::string& outReason);

    // Bytes read; 0 when the other side closed; negative on a timeout or an error.
    int Receive(Socket socket, uint8_t* buffer, int size);

    bool SendAll(Socket socket, const uint8_t* data, int size);

    void Close(Socket socket);
}

#endif

#if PLATFORM_ANDROID
namespace XrealAndroid
{
    // Android keeps each network's traffic apart, so a socket has to be tied to the glasses'
    // USB network before it can reach them. Returns false with a reason when no such network
    // is present. hostPrefix is the first three parts of the address being dialled, e.g.
    // "169.254.2.".
    bool BindSocketToGlasses(int socketFd, const char* hostPrefix, std::string& outReason);
}
#endif
