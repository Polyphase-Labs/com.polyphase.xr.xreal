#include "Camera/XrealCameraProtocol.h"

#include <cstring>

namespace Xreal
{
    namespace
    {
        const size_t kHeaderSize = 6;
        const size_t kPixelOffset = 320;
        // Far more than any frame seen, and small enough that a misread length cannot make
        // the parser wait for megabytes that will never come.
        const uint32_t kMaxLength = 2 * 1024 * 1024;
        const uint32_t kMaxSide = 4096;

        uint32_t ReadU32BE(const uint8_t* p)
        {
            return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]);
        }

        uint32_t ReadU32LE(const uint8_t* p)
        {
            return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
        }

        bool IsFrameStart(const uint8_t* p)
        {
            if (p[0] != 0x27 || p[1] != 0x48)
            {
                return false;
            }
            const uint32_t length = ReadU32BE(p + 2);
            return length > kPixelOffset && length <= kMaxLength;
        }
    }

    void CameraParser::Reset()
    {
        mPending.clear();
    }

    bool CameraParser::Feed(const uint8_t* data, size_t size, CameraFrame& outFrame)
    {
        if (data == nullptr || size == 0)
        {
            return false;
        }
        mPending.insert(mPending.end(), data, data + size);

        bool found = false;
        size_t pos = 0;
        const size_t count = mPending.size();

        while (count - pos >= kHeaderSize)
        {
            const uint8_t* p = mPending.data() + pos;
            if (!IsFrameStart(p))
            {
                ++pos;
                continue;
            }

            const size_t total = kHeaderSize + ReadU32BE(p + 2);
            if (count - pos < total)
            {
                break;  // the rest of this frame has not arrived yet
            }

            const uint32_t width = ReadU32LE(p + 11);
            const uint32_t height = ReadU32LE(p + 15);
            const uint32_t stride = uint32_t(p[19]) | (uint32_t(p[20]) << 8);

            const bool sane = width > 0 && height > 0 && width <= kMaxSide && height <= kMaxSide &&
                stride >= width && kPixelOffset + size_t(stride) * height <= total;
            if (sane)
            {
                outFrame.mWidth = width;
                outFrame.mHeight = height;
                outFrame.mTimestampNs = uint64_t(ReadU32LE(p + 23)) | (uint64_t(ReadU32LE(p + 27)) << 32);
                outFrame.mGrey.resize(size_t(width) * height);
                for (uint32_t row = 0; row < height; ++row)
                {
                    memcpy(outFrame.mGrey.data() + size_t(row) * width, p + kPixelOffset + size_t(row) * stride, width);
                }
                found = true;
            }

            pos += total;
        }

        mPending.erase(mPending.begin(), mPending.begin() + pos);
        return found;
    }
}
