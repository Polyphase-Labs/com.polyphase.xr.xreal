#pragma once

// The glasses' control connection, TCP port 52999. Like the motion stream this is not a
// published format; it was worked out by others and the parts used here were confirmed on a 1S.
//
// A request and its reply look like this. The header numbers are big-endian.
//
//   0   2   message id
//   2   4   length of everything after this field
//   6   4   transaction id. A request sets the top bit; the reply repeats it with the bit clear.
//   10  n   body
//
// Request bodies:   18 00              read a value
//                   1a 00              do something that takes no value
//                   1a 02 08 <value>   set a number
// Reply bodies:     22 00              done, or the value 0
//                   22 02 10 <value>   a number
//                   22 03 08 <code>    refused, with a status code
//
// The glasses also send frames nobody asked for (button presses, temperatures). Those have no
// transaction id and are skipped by matching on the id.
//
// No engine dependencies, so it can be tested on its own.

#include <cstddef>
#include <cstdint>
#include <vector>

namespace Xreal
{
    // Only the messages in this list are ever sent. The glasses accept many more, and some of
    // those restart them, wipe their storage or start a firmware update.
    enum ControlMessage : uint16_t
    {
        kSetBrightness = 0x271C,   // 10012, 0 to 9
        kCameraCreate = 0x273F,    // 10047, sent before kCameraStart
        kCameraStart = 0x2745,     // 10053, asks for the tracking camera's picture
        kColorCameraStop = 0x2782,  // 10114
        kColorCameraStart = 0x2781, // 10113, starts HEVC video on port 52995
        kGetEdidIndex = 0x275E,    // 10078, which picture format the glasses are offering
        kGetInputMode = 0x2821,    // 10273
        kSetInputMode = 0x2822,    // 10274, 0 = 2D, 1 = Full SBS
    };

    // True for a message and value that is known to be safe to send.
    bool IsAllowed(uint16_t message, bool hasValue, uint32_t value);

    std::vector<uint8_t> BuildRequest(uint16_t message, uint32_t transactionId, bool hasValue, uint32_t value);

    struct ControlReply
    {
        bool mFound = false;      // a reply to this request was in the data
        bool mRefused = false;    // the glasses said no; mValue is their status code
        uint32_t mValue = 0;
    };

    // Looks through bytes received so far for the reply to (message, transactionId). outUsed is
    // how many bytes belong to complete frames and can be dropped.
    ControlReply FindReply(const uint8_t* data, size_t size, uint16_t message, uint32_t transactionId, size_t& outUsed);
}
