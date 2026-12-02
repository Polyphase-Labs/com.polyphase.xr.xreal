#include "Control/XrealControlProtocol.h"

namespace Xreal
{
    namespace
    {
        const size_t kHeaderSize = 6;
        const uint32_t kMaxFrame = 4 * 1024 * 1024;

        uint16_t ReadU16BE(const uint8_t* p)
        {
            return uint16_t((uint16_t(p[0]) << 8) | uint16_t(p[1]));
        }

        uint32_t ReadU32BE(const uint8_t* p)
        {
            return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]);
        }

        void PutVarint(std::vector<uint8_t>& out, uint32_t value)
        {
            while (value >= 0x80)
            {
                out.push_back(uint8_t(value) | 0x80);
                value >>= 7;
            }
            out.push_back(uint8_t(value));
        }

        // Reads a varint at pos, moving pos past it. False if the data runs out.
        bool ReadVarint(const uint8_t* data, size_t size, size_t& pos, uint32_t& outValue)
        {
            uint32_t value = 0;
            for (int shift = 0; shift < 35 && pos < size; shift += 7)
            {
                const uint8_t byte = data[pos++];
                value |= uint32_t(byte & 0x7F) << shift;
                if ((byte & 0x80) == 0)
                {
                    outValue = value;
                    return true;
                }
            }
            return false;
        }

        // The body of a reply, after its transaction id.
        void ParseReplyBody(const uint8_t* body, size_t size, ControlReply& reply)
        {
            if (size < 2 || body[0] != 0x22)
            {
                return;
            }
            size_t pos = 1;
            uint32_t nestedSize = 0;
            if (!ReadVarint(body, size, pos, nestedSize) || nestedSize == 0 || pos + nestedSize > size)
            {
                return;  // "22 00": done, or the value 0
            }
            const uint8_t tag = body[pos++];
            uint32_t value = 0;
            if (!ReadVarint(body, size, pos, value))
            {
                return;
            }
            if (tag == 0x10)
            {
                reply.mValue = value;
            }
            else if (tag == 0x08)
            {
                reply.mRefused = true;
                reply.mValue = value;
            }
        }
    }

    bool IsAllowed(uint16_t message, bool hasValue, uint32_t value)
    {
        switch (message)
        {
        case kGetEdidIndex:
        case kGetInputMode:
        case kCameraCreate:
        case kCameraStart:
        case kColorCameraStart:
        case kColorCameraStop:
            return !hasValue;
        case kSetBrightness:
            return hasValue && value <= 9;
        case kSetInputMode:
            return hasValue && value <= 1;
        default:
            return false;
        }
    }

    std::vector<uint8_t> BuildRequest(uint16_t message, uint32_t transactionId, bool hasValue, uint32_t value)
    {
        std::vector<uint8_t> body;
        if (hasValue)
        {
            std::vector<uint8_t> number;
            number.push_back(0x08);
            PutVarint(number, value);
            body.push_back(0x1A);
            body.push_back(uint8_t(number.size()));
            body.insert(body.end(), number.begin(), number.end());
        }
        else if (message == kColorCameraStart || message == kColorCameraStop)
        {
            // These two are only answered in the "do it, no value" form.
            body.push_back(0x1A);
            body.push_back(0x00);
        }
        else
        {
            body.push_back(0x18);
            body.push_back(0x00);
        }

        const uint32_t length = uint32_t(body.size()) + 4;
        const uint32_t id = transactionId | 0x80000000u;

        std::vector<uint8_t> frame;
        frame.push_back(uint8_t(message >> 8));
        frame.push_back(uint8_t(message));
        for (int shift = 24; shift >= 0; shift -= 8) frame.push_back(uint8_t(length >> shift));
        for (int shift = 24; shift >= 0; shift -= 8) frame.push_back(uint8_t(id >> shift));
        frame.insert(frame.end(), body.begin(), body.end());
        return frame;
    }

    ControlReply FindReply(const uint8_t* data, size_t size, uint16_t message, uint32_t transactionId, size_t& outUsed)
    {
        ControlReply reply;
        size_t pos = 0;

        while (size - pos >= kHeaderSize)
        {
            const uint16_t id = ReadU16BE(data + pos);
            const uint32_t length = ReadU32BE(data + pos + 2);
            if (length > kMaxFrame)
            {
                // Not a frame boundary. Nothing sensible can follow, so drop what there is.
                pos = size;
                break;
            }
            if (size - pos - kHeaderSize < length)
            {
                break;  // the rest of this frame has not arrived yet
            }

            const uint8_t* body = data + pos + kHeaderSize;
            if (!reply.mFound && id == message && length >= 4 &&
                ReadU32BE(body) == (transactionId & 0x7FFFFFFFu))
            {
                reply.mFound = true;
                ParseReplyBody(body + 4, length - 4, reply);
            }

            pos += kHeaderSize + length;
        }

        outUsed = pos;
        return reply;
    }
}
