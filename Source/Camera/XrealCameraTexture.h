#pragma once

// Keeps an engine Texture showing the newest camera frame, so it can go on a Quad, a material
// or anything else that takes a texture.

class Texture;

namespace XrealCameraTexture
{
    // Call once a frame on the game thread. Copies the newest frame into the texture, creating
    // or resizing it as needed.
    void Update();

    // Null until the first frame has arrived.
    Texture* Get();

    // Lets go of the texture. This has to happen whenever the camera stops: the engine frees
    // temporary textures when play ends, and a reference kept past that would be left pointing
    // at freed memory.
    void Release();
}
