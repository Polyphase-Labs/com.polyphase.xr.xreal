#pragma once

// The live connection to the glasses: a background thread that reads their motion stream and
// keeps the latest head orientation ready for the game thread. There is one link for the whole
// process, shared by every XrealHead3D node and the Lua functions.
//
// The glasses appear to the computer or phone as a USB network adapter and are reached at a
// fixed link-local address. Nothing is ever sent to them; this only listens.
//
// On platforms without sockets (the consoles) every function is a harmless no-op and
// IsSupported() is false.

#include "Tracking/XrealFusion.h"

#include <string>

namespace XrealLink
{
    bool IsSupported();

    // Starts the background thread. Safe to call repeatedly. It keeps trying to reach the
    // glasses until Stop(), so they can be plugged in at any time.
    void Start();
    void Stop();
    bool IsStarted();

    // True while motion data is arriving.
    bool IsTracking();

    // The head orientation, identity until IsTracking() has been true once.
    Xreal::Quat GetView();

    // Makes the direction the head points now "straight ahead".
    void Recenter();

    // See Xreal::Fusion::SetAxisSigns. Takes effect at once.
    void SetAxisSigns(float x, float y, float z);

    // Dials this address instead of the glasses' own. For the simulator in Tools/, which lets a
    // scene be developed with no glasses attached: SetHost("127.0.0.1"). An empty string goes
    // back to the glasses. Takes effect at the next connection attempt.
    void SetHost(const std::string& host);

    // Motion readings received in the last full second, about 1000 when healthy.
    int GetSampleRate();

    // One line for people: what the link is doing or what went wrong.
    std::string GetStatus();
}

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
