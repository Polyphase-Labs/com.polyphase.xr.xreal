// Standalone checks for the stream parser and the orientation maths. No engine needed.
// Build and run with Tests/run-tests.bat (Visual Studio) or:
//   g++ -std=c++17 -I Source Tests/TrackingTest.cpp Source/Tracking/XrealProtocol.cpp Source/Tracking/XrealFusion.cpp Source/Control/XrealControlProtocol.cpp Source/Camera/XrealCameraProtocol.cpp -o TrackingTest

#include "Camera/XrealCameraProtocol.h"
#include "Control/XrealControlProtocol.h"
#include "Tracking/XrealFusion.h"
#include "Tracking/XrealProtocol.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace Xreal;

static int sFailures = 0;

#define CHECK(cond) \
    do { if (!(cond)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++sFailures; } } while (0)

#define CHECK_NEAR(a, b, tol) \
    do { const double va = (a); const double vb = (b); \
         if (fabs(va - vb) > (tol)) { printf("FAIL %s:%d  %s = %f, wanted %f\n", __FILE__, __LINE__, #a, va, vb); ++sFailures; } } while (0)

static const float kG = 9.80665f;
static const float kDeg = 3.14159265f / 180.0f;

static void PutU32(std::vector<uint8_t>& r, size_t at, uint32_t v)
{
    for (int i = 0; i < 4; ++i) r[at + i] = uint8_t(v >> (8 * i));
}

static void PutF32(std::vector<uint8_t>& r, size_t at, float f)
{
    uint32_t bits;
    memcpy(&bits, &f, 4);
    PutU32(r, at, bits);
}

static std::vector<uint8_t> MakeRecord(uint64_t ns, uint32_t type, const float gyro[3], const float accel[3], uint8_t magic0 = 0x28)
{
    std::vector<uint8_t> r(StreamParser::kRecordSize, 0);
    r[0] = magic0;
    r[1] = 0x36;
    r[5] = 0x80;
    PutU32(r, 14, uint32_t(ns));
    PutU32(r, 18, uint32_t(ns >> 32));
    PutU32(r, 30, type);
    for (int i = 0; i < 3; ++i)
    {
        PutF32(r, 34 + i * 4, gyro[i]);
        PutF32(r, 46 + i * 4, accel[i]);
    }
    PutF32(r, 70, 31.5f);
    return r;
}

static ImuSample MakeSample(uint64_t ns, float gx, float gy, float gz, float ax, float ay, float az)
{
    ImuSample s;
    s.mTimestampNs = ns;
    s.mGyro[0] = gx; s.mGyro[1] = gy; s.mGyro[2] = gz;
    s.mAccel[0] = ax; s.mAccel[1] = ay; s.mAccel[2] = az;
    return s;
}

// Level and at rest, a 1S reads gravity on -y of its sensor (see Fusion::SetAxisSigns).
static const float kRestAccel[3] = { 0.0f, -kG, 0.0f };
static const float kNoGyro[3] = { 0.0f, 0.0f, 0.0f };

static void TestParserReadsARecord()
{
    const float gyro[3] = { 0.1f, -0.2f, 0.3f };
    StreamParser parser;
    std::vector<ImuSample> out;
    const std::vector<uint8_t> rec = MakeRecord(123456789012ull, 0x0B, gyro, kRestAccel);
    parser.Feed(rec.data(), rec.size(), out);
    CHECK(out.size() == 1);
    if (out.size() == 1)
    {
        CHECK(out[0].mTimestampNs == 123456789012ull);
        CHECK_NEAR(out[0].mGyro[1], -0.2, 1e-6);
        CHECK_NEAR(out[0].mAccel[1], -kG, 1e-5);
        CHECK_NEAR(out[0].mTemperature, 31.5, 1e-6);
    }
}

static void TestParserSurvivesSplitsAndJunk()
{
    StreamParser parser;
    std::vector<ImuSample> out;
    std::vector<uint8_t> stream = { 0x00, 0x28, 0x36, 0x99, 0x11 };  // junk, including a false start
    for (int i = 0; i < 5; ++i)
    {
        // The older header some firmware sends must be accepted too.
        const std::vector<uint8_t> rec = MakeRecord(1000000ull * (i + 1), 0x0B, kNoGyro, kRestAccel, (i == 2) ? 0x27 : 0x28);
        stream.insert(stream.end(), rec.begin(), rec.end());
    }
    // Delivered in awkward pieces, as a socket does.
    size_t at = 0;
    const size_t pieces[] = { 3, 1, 130, 7, 200, 64, 1000 };
    for (size_t piece : pieces)
    {
        const size_t n = (at + piece > stream.size()) ? stream.size() - at : piece;
        parser.Feed(stream.data() + at, n, out);
        at += n;
    }
    CHECK(at == stream.size());
    CHECK(out.size() == 5);
    CHECK(parser.GetSkippedBytes() == 5);
}

static void TestParserIgnoresOtherRecords()
{
    StreamParser parser;
    std::vector<ImuSample> out;
    const float nan = std::nanf("");
    const float bad[3] = { nan, nan, nan };
    const std::vector<uint8_t> mag = MakeRecord(1, 0x04, bad, bad);
    const std::vector<uint8_t> broken = MakeRecord(2, 0x0B, bad, kRestAccel);
    const std::vector<uint8_t> good = MakeRecord(3, 0x0B, kNoGyro, kRestAccel);
    parser.Feed(mag.data(), mag.size(), out);
    parser.Feed(broken.data(), broken.size(), out);
    parser.Feed(good.data(), good.size(), out);
    CHECK(out.size() == 1);
    CHECK(parser.GetSkippedBytes() == 0);
}

static void TestLevelHeadLooksStraightAhead()
{
    Fusion fusion;
    CHECK(!fusion.HasPose());
    for (int i = 0; i < 100; ++i)
    {
        fusion.Update(MakeSample(1000000ull * i, 0, 0, 0, kRestAccel[0], kRestAccel[1], kRestAccel[2]));
    }
    CHECK(fusion.HasPose());
    const HeadAngles a = ToAngles(fusion.GetView());
    CHECK_NEAR(a.mYaw, 0.0, 1e-3);
    CHECK_NEAR(a.mPitch, 0.0, 1e-3);
    CHECK_NEAR(a.mRoll, 0.0, 1e-3);
}

static void TestTiltIsReadFromGravity()
{
    // Head held looking 20 degrees up: gravity moves toward the back of the head.
    Fusion fusion;
    fusion.SetAxisSigns(1, 1, 1);  // plain axes, so the numbers below are in Polyphase's space
    const float pitch = 20.0f * kDeg;
    for (int i = 0; i < 200; ++i)
    {
        fusion.Update(MakeSample(1000000ull * i, 0, 0, 0, 0.0f, kG * cosf(pitch), -kG * sinf(pitch)));
    }
    const HeadAngles a = ToAngles(fusion.GetView());
    CHECK_NEAR(a.mPitch / kDeg, 20.0, 0.1);
    CHECK_NEAR(a.mRoll / kDeg, 0.0, 0.1);
    CHECK_NEAR(a.mYaw / kDeg, 0.0, 0.1);
}

static void TestTurningRightOnA1S()
{
    // A 1S reports turning right as positive on its y axis; in Polyphase that is negative yaw.
    Fusion fusion;
    uint64_t ns = 0;
    for (int i = 0; i < 50; ++i, ns += 1000000ull)
    {
        fusion.Update(MakeSample(ns, 0, 0, 0, kRestAccel[0], kRestAccel[1], kRestAccel[2]));
    }
    for (int i = 0; i < 1000; ++i, ns += 1000000ull)
    {
        fusion.Update(MakeSample(ns, 0, 0.5f, 0, kRestAccel[0], kRestAccel[1], kRestAccel[2]));
    }
    const HeadAngles a = ToAngles(fusion.GetView());
    CHECK_NEAR(a.mYaw, -0.5, 0.01);
    CHECK_NEAR(a.mPitch, 0.0, 0.01);
    CHECK_NEAR(a.mRoll, 0.0, 0.01);

    fusion.Recenter();
    CHECK_NEAR(ToAngles(fusion.GetView()).mYaw, 0.0, 1e-3);
}

static void TestLookingUpOnA1S()
{
    // A 1S reports looking up as positive on its x axis. Gravity has to move with the head or
    // the filter would pull the view back down.
    Fusion fusion;
    uint64_t ns = 0;
    float pitch = 0.0f;
    for (int i = 0; i < 1050; ++i, ns += 1000000ull)
    {
        const float rate = (i >= 50) ? 0.4f : 0.0f;
        pitch += rate * 0.001f;
        // In Polyphase's space gravity is felt at (0, cos, -sin); the 1S flips y and z.
        fusion.Update(MakeSample(ns, rate, 0, 0, 0.0f, -kG * cosf(pitch), kG * sinf(pitch)));
    }
    const HeadAngles a = ToAngles(fusion.GetView());
    CHECK_NEAR(a.mPitch, 0.4, 0.01);
    CHECK_NEAR(a.mYaw, 0.0, 0.01);
}

static void TestRestingErrorIsLearned()
{
    // A gyroscope that reads a little while perfectly still must not turn the view for long.
    Fusion fusion;
    uint64_t ns = 0;
    for (int i = 0; i < 6000; ++i, ns += 1000000ull)
    {
        fusion.Update(MakeSample(ns, -0.008f, 0.01f, 0.0f, kRestAccel[0], kRestAccel[1], kRestAccel[2]));
    }
    CHECK_NEAR(fusion.GetGyroBias().y, 0.01, 0.001);
    CHECK_NEAR(fusion.GetGyroBias().x, -0.008, 0.001);

    const float before = ToAngles(fusion.GetView()).mYaw;
    for (int i = 0; i < 5000; ++i, ns += 1000000ull)
    {
        fusion.Update(MakeSample(ns, -0.008f, 0.01f, 0.0f, kRestAccel[0], kRestAccel[1], kRestAccel[2]));
    }
    CHECK_NEAR(ToAngles(fusion.GetView()).mYaw, before, 0.002);
}

static void TestAShakeDoesNotTiltTheHorizon()
{
    // Hard sideways acceleration is not gravity and must be ignored.
    Fusion fusion;
    uint64_t ns = 0;
    for (int i = 0; i < 100; ++i, ns += 1000000ull)
    {
        fusion.Update(MakeSample(ns, 0, 0, 0, kRestAccel[0], kRestAccel[1], kRestAccel[2]));
    }
    for (int i = 0; i < 300; ++i, ns += 1000000ull)
    {
        fusion.Update(MakeSample(ns, 0, 0, 0, 12.0f, kRestAccel[1], 0.0f));
    }
    CHECK_NEAR(ToAngles(fusion.GetView()).mRoll, 0.0, 1e-3);
}

static void TestAStallDoesNotSwingTheView()
{
    Fusion fusion;
    fusion.Update(MakeSample(0, 0, 0, 0, kRestAccel[0], kRestAccel[1], kRestAccel[2]));
    fusion.Update(MakeSample(1000000ull, 0, 0, 0, kRestAccel[0], kRestAccel[1], kRestAccel[2]));
    // Ten seconds of nothing, then a reading mid-turn: only a short step may be taken.
    fusion.Update(MakeSample(10001000000ull, 0, 1.0f, 0, kRestAccel[0], kRestAccel[1], kRestAccel[2]));
    CHECK(fabsf(ToAngles(fusion.GetView()).mYaw) < 0.06f);
    // And a clock that jumps backwards is survived.
    fusion.Update(MakeSample(5, 0, 1.0f, 0, kRestAccel[0], kRestAccel[1], kRestAccel[2]));
    CHECK(fabsf(ToAngles(fusion.GetView()).mYaw) < 0.06f);
}

static void TestAnglesRoundTrip()
{
    HeadAngles in;
    in.mYaw = 0.7f;
    in.mPitch = -0.3f;
    in.mRoll = 0.2f;
    const HeadAngles out = ToAngles(FromAngles(in));
    CHECK_NEAR(out.mYaw, in.mYaw, 1e-4);
    CHECK_NEAR(out.mPitch, in.mPitch, 1e-4);
    CHECK_NEAR(out.mRoll, in.mRoll, 1e-4);
}

static void TestControlRequestsMatchTheGlasses()
{
    // This exact sequence switched a real 1S to Full SBS.
    const uint8_t setSbs[] = { 0x28, 0x22, 0x00, 0x00, 0x00, 0x08, 0x80, 0x00, 0x00, 0x02, 0x1a, 0x02, 0x08, 0x01 };
    const std::vector<uint8_t> built = BuildRequest(kSetInputMode, 2, true, 1);
    CHECK(built.size() == sizeof(setSbs));
    CHECK(built.size() == sizeof(setSbs) && memcmp(built.data(), setSbs, sizeof(setSbs)) == 0);

    // The colour camera's start, as sent by a client known to work on a 1S.
    const uint8_t colourStart[] = { 0x27, 0x81, 0x00, 0x00, 0x00, 0x06, 0x80, 0x00, 0x00, 0x02, 0x1a, 0x00 };
    const std::vector<uint8_t> colour = BuildRequest(kColorCameraStart, 2, false, 0);
    CHECK(colour.size() == sizeof(colourStart) && memcmp(colour.data(), colourStart, sizeof(colourStart)) == 0);
    CHECK(IsAllowed(kColorCameraStart, false, 0) && IsAllowed(kColorCameraStop, false, 0));

    const uint8_t getMode[] = { 0x28, 0x21, 0x00, 0x00, 0x00, 0x06, 0x80, 0x00, 0x00, 0x01, 0x18, 0x00 };
    const std::vector<uint8_t> getter = BuildRequest(kGetInputMode, 1, false, 0);
    CHECK(getter.size() == sizeof(getMode) && memcmp(getter.data(), getMode, sizeof(getMode)) == 0);
}

static void TestControlRepliesAreRead()
{
    // A temperature report nobody asked for, then the reply "value 1", then half of another frame.
    const uint8_t stream[] = {
        0x27, 0x8a, 0x00, 0x00, 0x00, 0x07, 0x1a, 0x05, 0x0d, 0x00, 0x00, 0x30, 0x42,
        0x28, 0x21, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x07, 0x22, 0x02, 0x10, 0x01,
        0x27, 0x2e, 0x00, 0x00, 0x00, 0x40, 0x01 };
    size_t used = 0;
    ControlReply reply = FindReply(stream, sizeof(stream), kGetInputMode, 7, used);
    CHECK(reply.mFound);
    CHECK(!reply.mRefused);
    CHECK(reply.mValue == 1);
    CHECK(used == 13 + 14);

    // The same bytes are not a reply to a different request.
    reply = FindReply(stream, sizeof(stream), kGetInputMode, 8, used);
    CHECK(!reply.mFound);

    // "22 00" is success, and also how the value 0 is sent.
    const uint8_t done[] = { 0x28, 0x22, 0x00, 0x00, 0x00, 0x06, 0x00, 0x00, 0x00, 0x02, 0x22, 0x00 };
    reply = FindReply(done, sizeof(done), kSetInputMode, 2, used);
    CHECK(reply.mFound && !reply.mRefused && reply.mValue == 0);

    // Status 10001: the glasses said no.
    const uint8_t refused[] = { 0x28, 0x22, 0x00, 0x00, 0x00, 0x09, 0x00, 0x00, 0x00, 0x02, 0x22, 0x03, 0x08, 0x91, 0x4e };
    reply = FindReply(refused, sizeof(refused), kSetInputMode, 2, used);
    CHECK(reply.mFound && reply.mRefused && reply.mValue == 10001);

    // Half a frame is left alone until the rest arrives.
    reply = FindReply(done, 9, kSetInputMode, 2, used);
    CHECK(!reply.mFound && used == 0);
}

static void TestOnlyKnownRequestsAreAllowed()
{
    CHECK(IsAllowed(kSetInputMode, true, 0));
    CHECK(IsAllowed(kSetInputMode, true, 1));
    CHECK(!IsAllowed(kSetInputMode, true, 2));     // no one knows what 2 does
    CHECK(!IsAllowed(kSetInputMode, false, 0));
    CHECK(IsAllowed(kSetBrightness, true, 9));
    CHECK(!IsAllowed(kSetBrightness, true, 10));
    CHECK(IsAllowed(kGetInputMode, false, 0));
    CHECK(IsAllowed(kGetEdidIndex, false, 0));
    CHECK(IsAllowed(kCameraCreate, false, 0));
    CHECK(IsAllowed(kCameraStart, false, 0));
    CHECK(!IsAllowed(kCameraStart, true, 1));
    CHECK(!IsAllowed(0x2746, false, 0));           // camera stop: only answered in a form this addon does not send
    CHECK(!IsAllowed(0x275F, true, 5));            // picture format setter: a wrong value restarts some models
    CHECK(!IsAllowed(0x2732, false, 0));           // restart the glasses
    CHECK(!IsAllowed(0x2733, false, 0));           // shut the glasses down
    CHECK(!IsAllowed(0x2829, true, 1));            // scene mode: blanks the picture
}

static std::vector<uint8_t> MakeCameraPacket(uint32_t width, uint32_t height, uint32_t stride, uint8_t firstPixel)
{
    const uint32_t length = 320 - 6 + stride * height;
    std::vector<uint8_t> p(6 + length, 0);
    p[0] = 0x27; p[1] = 0x48;
    p[2] = uint8_t(length >> 24); p[3] = uint8_t(length >> 16); p[4] = uint8_t(length >> 8); p[5] = uint8_t(length);
    PutU32(p, 11, width);
    PutU32(p, 15, height);
    p[19] = uint8_t(stride); p[20] = uint8_t(stride >> 8);
    PutU32(p, 23, 0x11223344);
    for (uint32_t row = 0; row < height; ++row)
    {
        for (uint32_t x = 0; x < stride; ++x)
        {
            // Padding past the picture's width is 0xEE, which must never show up in a frame.
            p[320 + row * stride + x] = (x < width) ? uint8_t(firstPixel + row + x) : 0xEE;
        }
    }
    return p;
}

static void TestCameraFramesAreRead()
{
    CameraParser parser;
    CameraFrame frame;
    const std::vector<uint8_t> first = MakeCameraPacket(8, 4, 16, 10);
    const std::vector<uint8_t> second = MakeCameraPacket(8, 4, 16, 100);

    // Junk, a frame in two pieces, then another frame straight after it.
    const uint8_t junk[] = { 0x00, 0x27, 0x48, 0xFF, 0xFF };
    CHECK(!parser.Feed(junk, sizeof(junk), frame));
    CHECK(!parser.Feed(first.data(), 100, frame));
    CHECK(parser.Feed(first.data() + 100, first.size() - 100, frame));
    CHECK(frame.mWidth == 8 && frame.mHeight == 4);
    CHECK(frame.mGrey.size() == 32);
    CHECK(frame.mGrey[0] == 10);
    CHECK(frame.mGrey[8] == 11);            // the second row starts after 8 pixels, not 16
    CHECK(frame.mGrey[31] == 10 + 3 + 7);
    CHECK(frame.mTimestampNs == 0x11223344);
    for (uint8_t value : frame.mGrey) CHECK(value != 0xEE);

    // Two frames at once: the newest one wins.
    std::vector<uint8_t> both = first;
    both.insert(both.end(), second.begin(), second.end());
    CHECK(parser.Feed(both.data(), both.size(), frame));
    CHECK(frame.mGrey[0] == 100);
}

static void TestCameraRejectsNonsense()
{
    // A header that claims more rows than the packet holds must not be believed.
    CameraParser parser;
    CameraFrame frame;
    std::vector<uint8_t> bad = MakeCameraPacket(8, 4, 16, 0);
    PutU32(bad, 15, 4000);
    CHECK(!parser.Feed(bad.data(), bad.size(), frame));

    // And the parser carries on with the next good frame.
    const std::vector<uint8_t> good = MakeCameraPacket(8, 4, 16, 50);
    CHECK(parser.Feed(good.data(), good.size(), frame));
    CHECK(frame.mGrey[0] == 50);
}

int main()
{
    TestCameraFramesAreRead();
    TestCameraRejectsNonsense();
    TestControlRequestsMatchTheGlasses();
    TestControlRepliesAreRead();
    TestOnlyKnownRequestsAreAllowed();
    TestParserReadsARecord();
    TestParserSurvivesSplitsAndJunk();
    TestParserIgnoresOtherRecords();
    TestLevelHeadLooksStraightAhead();
    TestTiltIsReadFromGravity();
    TestTurningRightOnA1S();
    TestLookingUpOnA1S();
    TestRestingErrorIsLearned();
    TestAShakeDoesNotTiltTheHorizon();
    TestAStallDoesNotSwingTheView();
    TestAnglesRoundTrip();

    if (sFailures == 0)
    {
        printf("All tracking tests passed\n");
        return 0;
    }
    printf("%d check(s) failed\n", sFailures);
    return 1;
}
