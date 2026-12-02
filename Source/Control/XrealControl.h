#pragma once

// Asks the glasses to do a few things: switch between 2D and 3D, change brightness, and report
// which picture mode they are in. Requests are queued and sent from a background thread, so
// nothing here ever makes the game wait. They only go through while the motion stream is
// connected, because that is how the glasses' address is known.
//
// What the glasses can be told is deliberately short. See XrealControlProtocol.h.

#include <string>

namespace XrealControl
{
    // What the glasses last reported. -1 until they have been asked and have answered.
    //   input mode   0 = 2D, 1 = Full SBS. Other values have been seen but not identified.
    //   EDID index   which picture format the glasses are offering the phone or computer.
    //                29 is 1920x1200 and 5 is 3840x1080 on a 1S.
    //   brightness   0 to 9, known only after SetBrightness: the glasses are not asked for it
    int GetInputMode();
    int GetEdidIndex();
    int GetBrightness();

    // Asks the glasses for their 3D mode and picture format.
    void Refresh();

    // true asks for Full SBS (3840x1080), false for 2D. The picture goes black for a couple of
    // seconds while the glasses change over. There is no known request for Half SBS; that one
    // still has to be picked in the glasses' own menu.
    void SetFullSbs(bool on);

    // 0 (dimmest) to 9.
    void SetBrightness(int level);

    // Asks the glasses to start sending their tracking camera's picture. Experimental. These
    // two requests were answered on a 1S, but the glasses then sent only four frames, and on
    // one occasion stopped answering on this connection until they were replugged. Nothing
    // here is permanent: unplugging the glasses puts them back as they were.
    void RequestCameraStart();

    // Starts or stops the colour camera's video.
    void RequestColorCamera(bool on);

    // One line saying how the last request went.
    std::string GetStatus();

    // Stops the background thread. Called when the addon unloads.
    void Shutdown();
}
