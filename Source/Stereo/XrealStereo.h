#pragma once

// Side-by-side stereo 3D, for when the glasses are in their 3D mode (3840x1080, left half of
// the picture to the left eye). This only passes settings to the engine's Vulkan renderer, which
// does the drawing.
//
// Where the engine cannot do it, these do nothing and IsAvailable() is false: on the consoles,
// and when the addon is built without XREAL_ENGINE_STEREO for an engine that has no stereo
// renderer. In the editor it shows while playing.

namespace XrealStereo
{
    bool IsAvailable();

    void SetEnabled(bool enabled);
    bool IsEnabled();

    // Distance between the eyes in world units. 0.064 is an average adult if 1 unit is 1 metre.
    void SetEyeSeparation(float worldUnits);
    float GetEyeSeparation();

    // Distance in world units at which things appear at the depth of the glasses' virtual
    // screen. Nearer things come forward of it, farther things sit behind it.
    void SetConvergence(float worldUnits);
    float GetConvergence();

    // Half side-by-side: for the glasses' "Half SBS" 3D mode, where the picture stays 1920x1080
    // and each half is stretched to fill an eye. Off is full side-by-side (3840x1080), which
    // some phones, Pixels among them, cannot output.
    void SetHalfWidth(bool halfWidth);
    bool IsHalfWidth();
}
