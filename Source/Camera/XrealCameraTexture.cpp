#include "Camera/XrealCameraTexture.h"

#include "Camera/XrealCamera.h"
#include "Camera/XrealColorCamera.h"

#include "AssetManager.h"
#include "AssetRef.h"
#include "Assets/Texture.h"
#include "Log.h"

#include <cstdint>
#include <vector>

namespace
{
    // An AssetRef, not a bare pointer: the texture is a transient asset the AssetManager owns,
    // and widgets refuse to draw a texture the AssetManager does not know about.
    AssetRef sTexture;
    uint64_t sFrameIndex = 0;
    std::vector<uint8_t> sPixels;
}

namespace XrealCameraTexture
{
    void Update()
    {
        const bool colour = XrealColorCamera::IsStarted();
        if (!colour && !XrealCamera::IsStarted())
        {
            // Nothing is listening, so nothing should be holding a texture either.
            if (sFrameIndex != 0)
            {
                Release();
            }
            return;
        }

        uint32_t width = 0;
        uint32_t height = 0;
        const uint64_t index = colour
            ? XrealColorCamera::GetFrame(sFrameIndex, sPixels, width, height)
            : XrealCamera::GetFrame(sFrameIndex, sPixels, width, height);
        if (index == sFrameIndex || width == 0 || height == 0)
        {
            return;
        }
        sFrameIndex = index;

        Texture* texture = sTexture.Get<Texture>();
        if (texture == nullptr || texture->GetWidth() != width || texture->GetHeight() != height)
        {
            sTexture = nullptr;

            texture = NewTransientAsset<Texture>();
            texture->SetName("XrealCamera");
            texture->SetMipmapped(false);
            texture->SetFilterType(FilterType::Linear);
            texture->SetWrapMode(WrapMode::Clamp);
            texture->SetFormat(PixelFormat::RGBA8);
            texture->Init(width, height, sPixels.data());
            texture->Create();
            sTexture = texture;
            LogDebug("[XREAL] Camera picture is %ux%u", width, height);
            return;
        }

        texture->UpdatePixels(sPixels.data(), sPixels.size());
    }

    Texture* Get()
    {
        return sTexture.Get<Texture>();
    }

    void Release()
    {
        sTexture = nullptr;
        sFrameIndex = 0;
        sPixels.clear();
    }
}
