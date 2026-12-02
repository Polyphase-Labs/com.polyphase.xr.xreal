#include "Camera/XrealColorCamera.h"

#include "Control/XrealControl.h"
#include "Tracking/XrealLink.h"
#include "Tracking/XrealNet.h"

#if PLATFORM_ANDROID

#include "Log.h"

#include <media/NdkMediaCodec.h>
#include <media/NdkMediaFormat.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <thread>

namespace
{
    const unsigned short kVideoPort = 52995;
    const uint16_t kVideoMessage = 0x2785;
    const int kConnectTimeoutMs = 1500;
    const int kReadTimeoutMs = 200;
    const int kRetryDelayMs = 1500;
    // Longer than this with no video after asking means the glasses are not going to send any.
    const int kStartupSilenceMs = 6000;
    const uint32_t kMaxMessage = 8 * 1024 * 1024;

    std::mutex sMutex;              // guards sRgba, sWidth, sHeight, sFrameIndex, sStatus
    std::vector<uint8_t> sRgba;
    uint32_t sWidth = 0;
    uint32_t sHeight = 0;
    uint64_t sFrameIndex = 0;
    std::string sStatus = "Not started";

    std::thread sThread;
    std::atomic<bool> sRunning(false);
    std::atomic<int> sFrameRate(0);
    std::atomic<int> sShrink(2);
    // Set when the glasses did not deliver. Asking again without a replug does not help and
    // can leave them not answering at all, so one failure ends it until Start() is called anew.
    std::atomic<bool> sGaveUp(false);

    void SetStatus(const std::string& status)
    {
        {
            std::lock_guard<std::mutex> lock(sMutex);
            if (sStatus == status)
            {
                return;
            }
            sStatus = status;
        }
        LogDebug("[XREAL] Colour camera: %s", status.c_str());
    }

    void SleepWhileRunning(int ms)
    {
        for (int waited = 0; waited < ms && sRunning.load(); waited += 50)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }

    // What the decoder says its output looks like. It can change after the first frames.
    struct OutputLayout
    {
        int32_t mWidth = 0;
        int32_t mHeight = 0;
        int32_t mStride = 0;
        int32_t mSliceHeight = 0;
        int32_t mColorFormat = 0;
    };

    void ReadLayout(AMediaCodec* codec, OutputLayout& layout)
    {
        AMediaFormat* format = AMediaCodec_getOutputFormat(codec);
        if (format == nullptr)
        {
            return;
        }
        AMediaFormat_getInt32(format, AMEDIAFORMAT_KEY_WIDTH, &layout.mWidth);
        AMediaFormat_getInt32(format, AMEDIAFORMAT_KEY_HEIGHT, &layout.mHeight);
        AMediaFormat_getInt32(format, AMEDIAFORMAT_KEY_COLOR_FORMAT, &layout.mColorFormat);
        layout.mStride = layout.mWidth;
        layout.mSliceHeight = layout.mHeight;
        AMediaFormat_getInt32(format, "stride", &layout.mStride);
        AMediaFormat_getInt32(format, "slice-height", &layout.mSliceHeight);
        if (layout.mStride < layout.mWidth) layout.mStride = layout.mWidth;
        if (layout.mSliceHeight < layout.mHeight) layout.mSliceHeight = layout.mHeight;
        AMediaFormat_delete(format);
        LogDebug("[XREAL] Colour camera: decoder output %dx%d, stride %d, rows %d, format %d",
            layout.mWidth, layout.mHeight, layout.mStride, layout.mSliceHeight, layout.mColorFormat);
    }

    uint8_t Clamp8(int value)
    {
        return uint8_t(value < 0 ? 0 : (value > 255 ? 255 : value));
    }

    // Turns one decoded picture (YUV 4:2:0) into RGBA, shrinking as it goes.
    void Publish(const uint8_t* data, size_t size, const OutputLayout& layout)
    {
        const int shrink = sShrink.load() < 1 ? 1 : sShrink.load();
        const int width = layout.mWidth / shrink;
        const int height = layout.mHeight / shrink;
        if (width <= 0 || height <= 0)
        {
            return;
        }

        // 19 is planar (all U, then all V). Everything else seen on phones is semi-planar,
        // with U and V interleaved after the brightness plane.
        const bool planar = (layout.mColorFormat == 19);
        const size_t lumaSize = size_t(layout.mStride) * layout.mSliceHeight;
        const size_t needed = planar
            ? lumaSize + 2 * (size_t(layout.mStride / 2) * (layout.mSliceHeight / 2))
            : lumaSize + size_t(layout.mStride) * (layout.mHeight / 2);
        if (size < needed)
        {
            return;
        }

        const uint8_t* luma = data;
        const uint8_t* chroma = data + lumaSize;
        const uint8_t* chromaV = chroma + size_t(layout.mStride / 2) * (layout.mSliceHeight / 2);

        std::vector<uint8_t> rgba(size_t(width) * height * 4);
        for (int y = 0; y < height; ++y)
        {
            const int sy = y * shrink;
            uint8_t* out = rgba.data() + size_t(y) * width * 4;
            for (int x = 0; x < width; ++x)
            {
                const int sx = x * shrink;
                const int brightness = luma[size_t(sy) * layout.mStride + sx];
                int u;
                int v;
                if (planar)
                {
                    const size_t at = size_t(sy / 2) * (layout.mStride / 2) + (sx / 2);
                    u = chroma[at];
                    v = chromaV[at];
                }
                else
                {
                    const size_t at = size_t(sy / 2) * layout.mStride + (sx / 2) * 2;
                    u = chroma[at];
                    v = chroma[at + 1];
                }

                // Standard video-range conversion.
                const int c = (brightness - 16) * 298;
                const int d = u - 128;
                const int e = v - 128;
                out[0] = Clamp8((c + 409 * e + 128) >> 8);
                out[1] = Clamp8((c - 100 * d - 208 * e + 128) >> 8);
                out[2] = Clamp8((c + 516 * d + 128) >> 8);
                out[3] = 255;
                out += 4;
            }
        }

        std::lock_guard<std::mutex> lock(sMutex);
        sRgba.swap(rgba);
        sWidth = uint32_t(width);
        sHeight = uint32_t(height);
        ++sFrameIndex;
    }

    // Where the video starts inside a message: the first Annex-B start code after the header.
    size_t FindVideo(const uint8_t* body, size_t size)
    {
        // Byte 97 on a 1S. Looked for there first, because the header before it holds numbers
        // that can look like a start code by accident.
        const size_t kUsual = 97;
        if (size > kUsual + 4 && body[kUsual] == 0 && body[kUsual + 1] == 0 && body[kUsual + 2] == 0 && body[kUsual + 3] == 1)
        {
            return kUsual;
        }
        for (size_t i = 64; i + 4 <= size && i < 512; ++i)
        {
            if (body[i] == 0 && body[i + 1] == 0 && body[i + 2] == 0 && body[i + 3] == 1)
            {
                return i;
            }
        }
        return size;
    }

    // Collects whatever pictures the decoder has finished. Returns how many.
    int Drain(AMediaCodec* codec, OutputLayout& layout)
    {
        int produced = 0;
        for (;;)
        {
            AMediaCodecBufferInfo info;
            const ssize_t index = AMediaCodec_dequeueOutputBuffer(codec, &info, 0);
            if (index >= 0)
            {
                size_t capacity = 0;
                const uint8_t* data = AMediaCodec_getOutputBuffer(codec, size_t(index), &capacity);
                if (data != nullptr && info.size > 0)
                {
                    if (layout.mWidth == 0)
                    {
                        ReadLayout(codec, layout);
                    }
                    Publish(data + info.offset, size_t(info.size), layout);
                    ++produced;
                }
                AMediaCodec_releaseOutputBuffer(codec, size_t(index), false);
            }
            else if (index == AMEDIACODEC_INFO_OUTPUT_FORMAT_CHANGED)
            {
                ReadLayout(codec, layout);
            }
            else if (index == AMEDIACODEC_INFO_OUTPUT_BUFFERS_CHANGED)
            {
                continue;
            }
            else
            {
                break;  // nothing ready
            }
        }
        return produced;
    }

    void ReadVideo(XrealNet::Socket socket)
    {
        using Clock = std::chrono::steady_clock;

        AMediaCodec* codec = AMediaCodec_createDecoderByType("video/hevc");
        if (codec == nullptr)
        {
            SetStatus("This phone has no HEVC video decoder");
            SleepWhileRunning(5000);
            return;
        }
        AMediaFormat* format = AMediaFormat_new();
        AMediaFormat_setString(format, AMEDIAFORMAT_KEY_MIME, "video/hevc");
        AMediaFormat_setInt32(format, AMEDIAFORMAT_KEY_WIDTH, 1280);
        AMediaFormat_setInt32(format, AMEDIAFORMAT_KEY_HEIGHT, 720);
        const media_status_t configured = AMediaCodec_configure(codec, format, nullptr, nullptr, 0);
        AMediaFormat_delete(format);
        if (configured != AMEDIA_OK || AMediaCodec_start(codec) != AMEDIA_OK)
        {
            SetStatus("The video decoder would not start");
            AMediaCodec_delete(codec);
            SleepWhileRunning(5000);
            return;
        }

        std::vector<uint8_t> pending;
        std::vector<uint8_t> buffer(64 * 1024);
        OutputLayout layout;

        const Clock::time_point started = Clock::now();
        Clock::time_point rateWindow = started;
        int framesThisWindow = 0;
        int messages = 0;
        int otherMessages = 0;
        int fed = 0;
        int noRoom = 0;
        int noVideo = 0;
        int reports = 0;
        size_t totalBytes = 0;
        bool announced = false;
        bool dumped = false;
        int64_t presentationUs = 0;

        while (sRunning.load())
        {
            const int received = XrealNet::Receive(socket, buffer.data(), int(buffer.size()));
            if (received == 0)
            {
                SetStatus("The glasses closed the video connection");
                break;
            }
            if (received > 0)
            {
                if (totalBytes == 0)
                {
                    // Once per connection: the first bytes of whatever the glasses send here.
                    char hex[3 * 48 + 1] = {};
                    const int shown = (received < 48) ? received : 48;
                    for (int i = 0; i < shown; ++i)
                    {
                        snprintf(hex + i * 3, 4, "%02x ", buffer[size_t(i)]);
                    }
                    LogDebug("[XREAL] Colour camera: first bytes on the video port: %s", hex);
                }
                totalBytes += size_t(received);
                pending.insert(pending.end(), buffer.begin(), buffer.begin() + received);
            }

            // Whole messages out of what has arrived so far.
            size_t pos = 0;
            while (pending.size() - pos >= 6)
            {
                const uint8_t* p = pending.data() + pos;
                const uint16_t id = uint16_t((uint16_t(p[0]) << 8) | p[1]);
                const uint32_t length = (uint32_t(p[2]) << 24) | (uint32_t(p[3]) << 16) | (uint32_t(p[4]) << 8) | uint32_t(p[5]);
                if (length > kMaxMessage)
                {
                    // Lost the message boundaries. Start again from the next byte.
                    ++pos;
                    continue;
                }
                if (pending.size() - pos - 6 < length)
                {
                    break;
                }

                const uint8_t* body = p + 6;
                if (id == kVideoMessage)
                {
                    ++messages;
                    if (!dumped)
                    {
                        dumped = true;
                        char hex[3 * 48 + 1] = {};
                        const uint32_t shown = (length < 48) ? length : 48;
                        for (uint32_t i = 0; i < shown; ++i)
                        {
                            snprintf(hex + i * 3, 4, "%02x ", body[i]);
                        }
                        LogDebug("[XREAL] Colour camera: first message, %u bytes: %s", length, hex);
                    }

                    const size_t video = FindVideo(body, length);
                    if (video < length)
                    {
                        const ssize_t in = AMediaCodec_dequeueInputBuffer(codec, 20000);
                        if (in >= 0)
                        {
                            size_t capacity = 0;
                            uint8_t* input = AMediaCodec_getInputBuffer(codec, size_t(in), &capacity);
                            const size_t size = length - video;
                            if (input != nullptr && size <= capacity)
                            {
                                memcpy(input, body + video, size);
                                AMediaCodec_queueInputBuffer(codec, size_t(in), 0, size, uint64_t(presentationUs), 0);
                                presentationUs += 33333;
                                if (fed == 0)
                                {
                                    LogDebug("[XREAL] Colour camera: video starts at byte %u of the message: %02x %02x %02x %02x %02x %02x",
                                        unsigned(video), body[video], body[video + 1], body[video + 2], body[video + 3], body[video + 4], body[video + 5]);
                                }
                                ++fed;
                            }
                            else
                            {
                                AMediaCodec_queueInputBuffer(codec, size_t(in), 0, 0, uint64_t(presentationUs), 0);
                            }
                        }
                        else
                        {
                            // No input buffer free means the decoder is behind; this frame is
                            // dropped and the next key frame puts things right.
                            ++noRoom;
                        }
                    }
                    else
                    {
                        ++noVideo;
                    }
                }
                else
                {
                    if (otherMessages < 4)
                    {
                        LogDebug("[XREAL] Colour camera: message %04x, %u bytes, is not video", id, length);
                    }
                    ++otherMessages;
                }
                pos += 6 + size_t(length);
            }
            pending.erase(pending.begin(), pending.begin() + pos);

            framesThisWindow += Drain(codec, layout);
            if (framesThisWindow > 0 && !announced)
            {
                announced = true;
                SetStatus("Receiving " + std::to_string(layout.mWidth) + "x" + std::to_string(layout.mHeight));
            }

            const Clock::time_point now = Clock::now();
            if (now - rateWindow >= std::chrono::seconds(1))
            {
                sFrameRate.store(framesThisWindow);
                if (reports < 8)
                {
                    ++reports;
                    LogDebug("[XREAL] Colour camera: %d messages, %d given to the decoder, %d dropped, %d without video, %d pictures this second",
                        messages, fed, noRoom, noVideo, framesThisWindow);
                }
                if (framesThisWindow == 0 && announced)
                {
                    announced = false;
                    SetStatus("The video stopped");
                }
                framesThisWindow = 0;
                rateWindow = now;
            }

            if (!announced && messages == 0 && now - started > std::chrono::milliseconds(kStartupSilenceMs))
            {
                LogDebug("[XREAL] Colour camera: gave up after %u bytes and %d other messages",
                    unsigned(totalBytes), otherMessages);
                SetStatus("No video came. Replug the glasses and start again");
                sGaveUp.store(true);
                break;
            }
            if (XrealLink::GetHost().empty())
            {
                break;
            }
        }

        sFrameRate.store(0);
        AMediaCodec_stop(codec);
        AMediaCodec_delete(codec);
    }

    void ThreadMain()
    {
        while (sRunning.load())
        {
            if (sGaveUp.load())
            {
                SleepWhileRunning(500);
                continue;
            }

            const std::string host = XrealLink::GetHost();
            if (host.empty())
            {
                SetStatus("Waiting for the glasses");
                SleepWhileRunning(500);
                continue;
            }

            // The video connection has to be open before the camera is asked to start.
            std::string reason;
            const XrealNet::Socket socket = XrealNet::Connect(host.c_str(), kVideoPort, kConnectTimeoutMs, kReadTimeoutMs, reason);
            if (socket == XrealNet::kNoSocket)
            {
                SetStatus("The glasses are not offering a colour camera. Is the XREAL Eye attached?");
                SleepWhileRunning(kRetryDelayMs);
                continue;
            }

            SetStatus("Asking the glasses to start the camera");
            XrealControl::RequestColorCamera(true);
            ReadVideo(socket);
            XrealControl::RequestColorCamera(false);
            XrealNet::Close(socket);
            SleepWhileRunning(kRetryDelayMs);
        }
    }
}

namespace XrealColorCamera
{
    bool IsSupported()
    {
        return true;
    }

    void Start()
    {
        if (sRunning.exchange(true))
        {
            return;
        }
        if (sThread.joinable())
        {
            sThread.join();
        }
        XrealNet::Startup();
        sGaveUp.store(false);
        sThread = std::thread(ThreadMain);
    }

    void Stop()
    {
        if (!sRunning.exchange(false))
        {
            return;
        }
        if (sThread.joinable())
        {
            sThread.join();
        }
        XrealNet::Cleanup();
        std::lock_guard<std::mutex> lock(sMutex);
        sStatus = "Not started";
        sFrameIndex = 0;
        sRgba.clear();
    }

    bool IsStarted()
    {
        return sRunning.load();
    }

    uint64_t GetFrame(uint64_t lastIndex, std::vector<uint8_t>& outRgba, uint32_t& outWidth, uint32_t& outHeight)
    {
        std::lock_guard<std::mutex> lock(sMutex);
        if (sFrameIndex == 0 || sFrameIndex == lastIndex)
        {
            return lastIndex;
        }
        outRgba = sRgba;
        outWidth = sWidth;
        outHeight = sHeight;
        return sFrameIndex;
    }

    void SetShrink(int factor)
    {
        sShrink.store(factor < 1 ? 1 : (factor > 8 ? 8 : factor));
    }

    int GetFrameRate()
    {
        return sFrameRate.load();
    }

    std::string GetStatus()
    {
        std::lock_guard<std::mutex> lock(sMutex);
        return sStatus;
    }
}

#else  // !PLATFORM_ANDROID

namespace XrealColorCamera
{
    bool IsSupported() { return false; }
    void Start() {}
    void Stop() {}
    bool IsStarted() { return false; }
    uint64_t GetFrame(uint64_t lastIndex, std::vector<uint8_t>&, uint32_t&, uint32_t&) { return lastIndex; }
    void SetShrink(int) {}
    int GetFrameRate() { return 0; }
    std::string GetStatus() { return "The colour camera is only supported on Android for now"; }
}

#endif
