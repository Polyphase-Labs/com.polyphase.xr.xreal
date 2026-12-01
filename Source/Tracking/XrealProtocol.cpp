#include "Tracking/XrealProtocol.h"

#include <cmath>
#include <cstring>

namespace Xreal
{
    namespace
    {
        const size_t kHeaderSize = 6;
        const uint32_t kBodySize = 128;
        const uint32_t kTypeMotion = 0x0B;

        // Read byte by byte so the result is the same on big-endian consoles.
        uint32_t ReadU32LE(const uint8_t* p)
        {
            return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
        }

        uint64_t ReadU64LE(const uint8_t* p)
        {
            return uint64_t(ReadU32LE(p)) | (uint64_t(ReadU32LE(p + 4)) << 32);
        }

        float ReadF32LE(const uint8_t* p)
        {
            uint32_t bits = ReadU32LE(p);
            float value;
            memcpy(&value, &bits, sizeof(value));
            return value;
        }

        bool IsMagic(const uint8_t* p)
        {
            return (p[0] == 0x28 || p[0] == 0x27) && p[1] == 0x36;
        }

        bool HasValidLength(const uint8_t* p)
        {
            const uint32_t length = (uint32_t(p[2]) << 24) | (uint32_t(p[3]) << 16) | (uint32_t(p[4]) << 8) | uint32_t(p[5]);
            return length == kBodySize;
        }
    }

    void StreamParser::Reset()
    {
        mPending.clear();
        mSkippedBytes = 0;
    }

    void StreamParser::Feed(const uint8_t* data, size_t size, std::vector<ImuSample>& outSamples)
    {
        if (data == nullptr || size == 0)
        {
            return;
        }

        mPending.insert(mPending.end(), data, data + size);

        size_t pos = 0;
        const size_t count = mPending.size();

        while (count - pos >= kHeaderSize)
        {
            const uint8_t* p = mPending.data() + pos;

            if (!IsMagic(p) || !HasValidLength(p))
            {
                ++pos;
                ++mSkippedBytes;
                continue;
            }

            if (count - pos < kRecordSize)
            {
                break;
            }

            if (ReadU32LE(p + 30) == kTypeMotion)
            {
                ImuSample sample;
                sample.mTimestampNs = ReadU64LE(p + 14);
                bool finite = true;
                for (int i = 0; i < 3; ++i)
                {
                    sample.mGyro[i] = ReadF32LE(p + 34 + i * 4);
                    sample.mAccel[i] = ReadF32LE(p + 46 + i * 4);
                    finite = finite && std::isfinite(sample.mGyro[i]) && std::isfinite(sample.mAccel[i]);
                }
                sample.mTemperature = ReadF32LE(p + 70);

                // Magnetometer records carry not-a-number in these fields; a motion record
                // never should, but one bad value would poison the orientation for good.
                if (finite)
                {
                    outSamples.push_back(sample);
                }
            }

            pos += kRecordSize;
        }

        mPending.erase(mPending.begin(), mPending.begin() + pos);
    }
}
