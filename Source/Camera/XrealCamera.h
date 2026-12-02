#pragma once

// Receives the glasses' tracking-camera picture on a background thread. See
// XrealCameraProtocol.h for what that picture is and when the glasses send it.
//
// This only listens. It does not ask the glasses to start the camera: the requests for that
// are not understood well enough (when someone tried, a few frames came and then nothing, and
// once the glasses stopped answering until they were replugged). So frames arrive when the
// glasses are in their own Anchor mode, and not otherwise.

#include <cstdint>
#include <string>
#include <vector>

namespace XrealCamera
{
    // Starts listening. It waits for the motion stream to be connected, since that is how the
    // glasses' address is known, and keeps retrying until Stop().
    void Start();
    void Stop();
    bool IsStarted();

    // Copies out the newest frame as RGBA if it is newer than the one with index lastIndex.
    // Returns the new frame's index, or lastIndex when there is nothing new. Indexes start at 1.
    uint64_t GetFrame(uint64_t lastIndex, std::vector<uint8_t>& outRgba, uint32_t& outWidth, uint32_t& outHeight);

    // The camera sits sideways in the glasses, so its picture has to be turned to be upright.
    // Quarter turns clockwise, 0 to 3. The default, 1, suits a 1S with the XREAL Eye.
    void SetQuarterTurns(int turns);
    int GetQuarterTurns();

    // Frames received in the last full second.
    int GetFrameRate();

    std::string GetStatus();
}
