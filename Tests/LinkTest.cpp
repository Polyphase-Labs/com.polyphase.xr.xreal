// Checks the real connection code against the simulator: start Tools/xreal-simulator.py, then
// run this. Tests/run-tests.bat does both. No engine needed.

#include "Camera/XrealCamera.h"
#include "Control/XrealControl.h"
#include "Tracking/XrealLink.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <thread>
#include <vector>

static int sFailures = 0;

#define CHECK(cond) \
    do { if (!(cond)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++sFailures; } } while (0)

static void Wait(int ms)
{
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

int main()
{
    CHECK(XrealLink::IsSupported());
    CHECK(!XrealLink::IsTracking());

    XrealLink::SetHost("127.0.0.1");
    XrealLink::Start();
    XrealLink::Start();  // a second call must be harmless

    for (int i = 0; i < 50 && !XrealLink::IsTracking(); ++i)
    {
        Wait(100);
    }
    CHECK(XrealLink::IsTracking());
    printf("status: %s\n", XrealLink::GetStatus().c_str());

    // The simulated head looks left and right, so the heading must move, and stay sane.
    float lowest = 1000.0f;
    float highest = -1000.0f;
    float steepest = 0.0f;
    for (int i = 0; i < 40; ++i)
    {
        Wait(100);
        const Xreal::HeadAngles a = Xreal::ToAngles(XrealLink::GetView());
        const float yaw = a.mYaw * 57.29578f;
        if (yaw < lowest) lowest = yaw;
        if (yaw > highest) highest = yaw;
        if (fabsf(a.mPitch * 57.29578f) > steepest) steepest = fabsf(a.mPitch * 57.29578f);
        CHECK(std::isfinite(a.mYaw) && std::isfinite(a.mPitch) && std::isfinite(a.mRoll));
    }
    const int rate = XrealLink::GetSampleRate();
    printf("yaw swept %.1f to %.1f degrees, pitch reached %.1f, %d readings a second\n", lowest, highest, steepest, rate);
    CHECK(highest - lowest > 20.0f);
    CHECK(highest - lowest < 70.0f);
    CHECK(steepest > 5.0f && steepest < 15.0f);
    CHECK(rate > 700 && rate < 1300);

    XrealLink::Recenter();
    Wait(20);
    CHECK(fabsf(Xreal::ToAngles(XrealLink::GetView()).mYaw) < 0.1f);

    // The control connection: ask what mode the glasses are in, switch to Full SBS and back.
    CHECK(XrealControl::GetInputMode() == -1);
    XrealControl::Refresh();
    for (int i = 0; i < 40 && XrealControl::GetEdidIndex() < 0; ++i) Wait(100);
    CHECK(XrealControl::GetInputMode() == 0);
    CHECK(XrealControl::GetEdidIndex() == 29);

    XrealControl::SetFullSbs(true);
    for (int i = 0; i < 80 && XrealControl::GetEdidIndex() != 5; ++i) Wait(100);
    CHECK(XrealControl::GetInputMode() == 1);
    CHECK(XrealControl::GetEdidIndex() == 5);
    printf("control: %s\n", XrealControl::GetStatus().c_str());

    XrealControl::SetFullSbs(false);
    for (int i = 0; i < 80 && XrealControl::GetEdidIndex() != 29; ++i) Wait(100);
    CHECK(XrealControl::GetInputMode() == 0);
    CHECK(XrealControl::GetEdidIndex() == 29);

    XrealControl::SetBrightness(42);  // out of range, so it is clamped to 9
    for (int i = 0; i < 40 && XrealControl::GetBrightness() != 9; ++i) Wait(100);
    CHECK(XrealControl::GetBrightness() == 9);
    XrealControl::Shutdown();

    // The camera: frames arrive at the size a 1S sends, and the row padding is left out.
    {
        std::vector<uint8_t> rgba;
        uint32_t width = 0;
        uint32_t height = 0;
        CHECK(XrealCamera::GetFrame(0, rgba, width, height) == 0);
        XrealCamera::SetQuarterTurns(0);
        XrealCamera::Start();
        uint64_t index = 0;
        for (int i = 0; i < 50 && index == 0; ++i)
        {
            Wait(100);
            index = XrealCamera::GetFrame(0, rgba, width, height);
        }
        CHECK(index > 0);
        CHECK(width == 504 && height == 378);
        CHECK(rgba.size() == size_t(504) * 378 * 4);
        if (rgba.size() == size_t(504) * 378 * 4)
        {
            // The test pattern steps one grey level per pixel along a row and down a column.
            CHECK(uint8_t(rgba[4] - rgba[0]) == 1);
            CHECK(uint8_t(rgba[504 * 4] - rgba[0]) == 1);
            CHECK(rgba[3] == 255);
        }
        Wait(1500);
        const int fps = XrealCamera::GetFrameRate();
        printf("camera: %s, %d frames a second\n", XrealCamera::GetStatus().c_str(), fps);
        CHECK(fps >= 10 && fps <= 20);
        CHECK(XrealCamera::GetFrame(index, rgba, width, height) > index);

        // A quarter turn swaps the sides, and what was the bottom-left corner is now top-left.
        std::vector<uint8_t> turned;
        uint32_t turnedWidth = 0;
        uint32_t turnedHeight = 0;
        XrealCamera::SetQuarterTurns(1);
        CHECK(XrealCamera::GetFrame(0, turned, turnedWidth, turnedHeight) > 0);
        CHECK(turnedWidth == 378 && turnedHeight == 504);
        // Along the turned picture's top row the source is being read up a column, so the
        // grey level falls by one per pixel.
        if (turned.size() == size_t(378) * 504 * 4)
        {
            CHECK(uint8_t(turned[0] - turned[4]) == 1);
        }
        XrealCamera::Stop();
    }

    // An address with nothing listening: tracking must stop and the status must say why.
    XrealLink::Stop();
    CHECK(!XrealLink::IsTracking());
    XrealLink::SetHost("127.0.0.2");
    XrealLink::Start();
    Wait(4000);
    CHECK(!XrealLink::IsTracking());
    printf("status: %s\n", XrealLink::GetStatus().c_str());
    CHECK(XrealLink::GetStatus().find("not found") != std::string::npos);
    XrealLink::Stop();

    if (sFailures == 0)
    {
        printf("All link tests passed\n");
        return 0;
    }
    printf("%d check(s) failed\n", sFailures);
    return 1;
}
