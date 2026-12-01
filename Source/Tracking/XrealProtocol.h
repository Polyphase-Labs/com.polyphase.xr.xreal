#pragma once

// The motion stream XREAL One-series glasses (One, One Pro, 1S) send over their USB network
// link, TCP port 52998. This is not a published format: the layout below was worked out by the
// community from the glasses themselves, and measured on a 1S.
//
// The glasses send fixed 134-byte records with no request needed:
//
//   0   2   magic, 28 36 (some firmware: 27 36)
//   2   4   body length, big-endian, always 128
//   14  8   timestamp in nanoseconds, the glasses' own clock
//   30  4   record type: 0x0B motion (about 1000 a second), 0x04 magnetometer (400 a second)
//   34  12  gyroscope x, y, z in radians per second
//   46  12  accelerometer x, y, z in metres per second squared
//   70  4   temperature in degrees C
//
// Everything after the header is little-endian. This file has no engine dependencies so it can
// be tested on its own.

#include <cstddef>
#include <cstdint>
#include <vector>

namespace Xreal
{
    struct ImuSample
    {
        uint64_t mTimestampNs = 0;
        float mGyro[3] = { 0.0f, 0.0f, 0.0f };   // as sent, radians per second
        float mAccel[3] = { 0.0f, 0.0f, 0.0f };  // as sent, metres per second squared
        float mTemperature = 0.0f;
    };

    class StreamParser
    {
    public:
        static const size_t kRecordSize = 134;

        // Adds bytes from the socket and appends every complete motion record to outSamples.
        // Bytes that are not part of a record are skipped, so a stream joined mid-record or
        // corrupted in transit recovers by itself.
        void Feed(const uint8_t* data, size_t size, std::vector<ImuSample>& outSamples);

        void Reset();

        // Bytes thrown away while looking for the start of a record. A steadily rising number
        // means the glasses are sending something this parser does not understand.
        uint64_t GetSkippedBytes() const { return mSkippedBytes; }

    private:
        std::vector<uint8_t> mPending;
        uint64_t mSkippedBytes = 0;
    };
}
