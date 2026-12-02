#pragma once

// The XREAL Eye's colour camera. The glasses send it as HEVC video, 1280x720 at about 30
// frames a second, on TCP port 52995, once asked to start on the control connection. Unlike
// the greyscale tracking camera it keeps running until told to stop.
//
//   on 52995:   0   2   message id, 27 85
//               2   4   length of the rest, big-endian
//               ...     a header, then the video for one frame as Annex-B HEVC. The video
//                       starts at byte 97 of the body on a 1S; this code looks for the start
//                       code and does not rely on the number.
//
// Decoding uses the phone's own video decoder, so this is Android only for now. Elsewhere
// IsSupported() is false and nothing happens.
//
// Confirmed by others on a 1S. Not a published format.

#include <cstdint>
#include <string>
#include <vector>

namespace XrealColorCamera
{
    bool IsSupported();

    void Start();
    void Stop();
    bool IsStarted();

    // Copies out the newest decoded frame as RGBA if it is newer than the one with index
    // lastIndex. Returns the new frame's index, or lastIndex when there is nothing new.
    uint64_t GetFrame(uint64_t lastIndex, std::vector<uint8_t>& outRgba, uint32_t& outWidth, uint32_t& outHeight);

    // Decoded frames are shrunk by this factor in each direction before they are handed out,
    // to keep the cost of turning them into a texture down. 1 is full size, 2 the default.
    void SetShrink(int factor);

    int GetFrameRate();
    std::string GetStatus();
}
