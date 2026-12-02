#pragma once

// The picture stream from the glasses' tracking camera, TCP port 52997. This is the small
// greyscale camera the glasses use to anchor their screen in space, which is there when the
// XREAL Eye is attached. It is not the Eye's colour photo camera.
//
// As with the other ports the format is not published. What is known:
//
//   0    2   message id, 27 48
//   2    4   length of the rest, big-endian (0x0002F540 on a 1S)
//   11   4   width in pixels, little-endian (504)
//   15   4   height (378)
//   19   2   bytes per row, at least the width (512)
//   23   8   timestamp in nanoseconds, the same clock as the motion stream
//   320      the picture, one byte per pixel, row after row
//
// The glasses only send frames while they are in their own Anchor mode, about 15 a second.
//
// No engine dependencies, so it can be tested on its own.

#include <cstddef>
#include <cstdint>
#include <vector>

namespace Xreal
{
    struct CameraFrame
    {
        uint32_t mWidth = 0;
        uint32_t mHeight = 0;
        uint64_t mTimestampNs = 0;
        std::vector<uint8_t> mGrey;  // mWidth * mHeight, top row first
    };

    class CameraParser
    {
    public:
        // Adds bytes from the socket. Returns true when at least one complete frame arrived;
        // outFrame is then the newest of them.
        bool Feed(const uint8_t* data, size_t size, CameraFrame& outFrame);

        void Reset();

    private:
        std::vector<uint8_t> mPending;
    };
}
