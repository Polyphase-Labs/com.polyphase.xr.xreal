#include "Stereo/XrealStereo.h"

// XREAL_ENGINE_STEREO comes from package.json. Take it out there to build against an engine
// whose Vulkan renderer has no side-by-side stereo.
#if API_VULKAN && XREAL_ENGINE_STEREO
#define XREAL_HAS_STEREO 1
#include "Graphics/Vulkan/GraphicsVulkanAddon.h"
#else
#define XREAL_HAS_STEREO 0
#endif

namespace XrealStereo
{
#if XREAL_HAS_STEREO

    bool IsAvailable() { return true; }

    void SetEnabled(bool enabled) { GFX_SetStereoEnabled(enabled); }
    bool IsEnabled() { return GFX_IsStereoEnabled(); }

    void SetEyeSeparation(float worldUnits) { GFX_SetStereoEyeSeparation(worldUnits); }
    float GetEyeSeparation() { return GFX_GetStereoEyeSeparation(); }

    void SetConvergence(float worldUnits) { GFX_SetStereoConvergence(worldUnits); }
    float GetConvergence() { return GFX_GetStereoConvergence(); }

    void SetHalfWidth(bool halfWidth) { GFX_SetStereoHalfWidth(halfWidth); }
    bool IsHalfWidth() { return GFX_IsStereoHalfWidth(); }

#else

    // The settings are remembered so scripts read back what they set, but nothing is drawn
    // differently.
    static bool sEnabled = false;
    static float sEyeSeparation = 0.064f;
    static float sConvergence = 3.0f;
    static bool sHalfWidth = false;

    bool IsAvailable() { return false; }

    void SetEnabled(bool enabled) { sEnabled = enabled; }
    bool IsEnabled() { return sEnabled; }

    void SetEyeSeparation(float worldUnits) { sEyeSeparation = worldUnits; }
    float GetEyeSeparation() { return sEyeSeparation; }

    void SetConvergence(float worldUnits) { sConvergence = worldUnits; }
    float GetConvergence() { return sConvergence; }

    void SetHalfWidth(bool halfWidth) { sHalfWidth = halfWidth; }
    bool IsHalfWidth() { return sHalfWidth; }

#endif
}
