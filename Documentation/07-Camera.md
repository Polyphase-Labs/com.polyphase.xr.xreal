# The camera

With the XREAL Eye attached, the glasses have a camera you can show in a scene
or use as a texture.

Tested on an XREAL 1S with a Pixel 10 Pro XL.

## Two cameras

| | Colour camera | Tracking camera |
|---|---|---|
| Picture | 1280x720 colour video, about 30 frames a second | 504x378, greyscale |
| Keeps running | Yes | No. A short burst, once each time the glasses are plugged in |
| Where it works | Android | Android, Windows, Linux |
| Use it for | A live view | Not much |

Use the colour camera. The tracking camera is the one the glasses use to pin
their screen in space. It can be read, but the glasses only hand over a few
frames when asked and nothing more until they are replugged, so it is no use as
a live view. It is in the addon because it was the first one found.

## Showing it

Add a `Quad` widget to your UI, give it a 16:9 size, and set its Script to:

```
Packages/com.polyphase.xr.xreal/XrealCameraView
```

The quad is transparent until the first frame arrives. On the glasses that takes
about a second after the scene starts.

The script has one option, **Colour**, which is on by default. Turn it off to
use the tracking camera.

## From Lua

```lua
function MyScript:Start()
    if Xreal.HasColorCamera() then
        Xreal.StartColorCamera()
    end
end

function MyScript:Tick(deltaTime)
    local texture = Xreal.GetCameraTexture()   -- nil until a frame arrives
    if texture ~= nil and not self.assigned then
        self.quad:SetTexture(texture)
        self.assigned = true
    end
end

function MyScript:Stop()
    Xreal.StopColorCamera()
end
```

| Function | What it does |
|---|---|
| `Xreal.HasColorCamera()` | `false` where the video cannot be decoded, which today is everywhere but Android. |
| `Xreal.StartColorCamera()` | Ask the glasses to start the camera and begin decoding. It waits for the glasses to connect. |
| `Xreal.StopColorCamera()` | Stop the camera and let go of the texture. |
| `Xreal.GetCameraTexture()` | The picture as a Texture, or `nil` until the first frame. The same texture is updated in place after that. |
| `Xreal.GetColorCameraFrameRate()` | Pictures decoded in the last second. |
| `Xreal.GetColorCameraStatus()` | What the camera is doing. |
| `Xreal.SetColorCameraShrink(n)` | Keep every nth pixel each way. 2 by default, which gives a 640x360 texture. 1 is the full 1280x720 and costs four times as much to copy each frame. |

Always stop the camera when you are done, and do not keep the texture in a
variable past that point. The engine frees it when play stops.

The texture can go anywhere a texture goes: a widget, a material on a mesh, a
particle.

The tracking camera has its own matching calls: `Xreal.StartCamera()`,
`Xreal.StopCamera()`, `Xreal.RequestCameraStart()`, `Xreal.GetCameraStatus()`,
`Xreal.GetCameraFrameRate()` and `Xreal.SetCameraTurns(n)`. Its picture comes
out of the same `Xreal.GetCameraTexture()`.

## Status messages

| Message | Meaning |
|---|---|
| Waiting for the glasses | The motion stream is not connected yet. |
| The glasses are not offering a colour camera. Is the XREAL Eye attached? | Nothing answered on the video port. |
| Asking the glasses to start the camera | Sent, waiting for video. |
| Receiving 1280x720 | Working. |
| No video came. Replug the glasses and start again | The glasses agreed to start and sent nothing. See below. |
| This phone has no HEVC video decoder | The phone cannot decode the video. Rare on anything recent. |

## When no video comes

The glasses sometimes agree to start the camera and then send nothing. It has
happened after the tracking camera was used in the same session, and after the
camera was asked for several times in a row. Unplugging the glasses and plugging
them back in clears it.

The addon asks once and then stops, on purpose. Asking again and again without
a replug does not help, and it can leave the glasses not answering any requests
until they are replugged.

## Cost

The video is decoded by the phone's hardware decoder, which is cheap. Turning
each picture into a texture is done on the processor, and at the default 640x360
it is not noticeable. At full size on a busy scene it might be.

The glasses run warmer with the camera on.

## How it works

The glasses send the video as HEVC on TCP port 52995, after a start request on
the control connection (see [06-HowItWorks.md](06-HowItWorks.md)). Each message
carries one frame. `Source/Camera/XrealColorCamera.cpp` hands the frames to
Android's `MediaCodec` and converts what comes out to RGBA.

The start request is always preceded by a stop. If the camera was left running,
for example by an app that was killed, joining its video partway through gives
the decoder nothing to begin from. Stopping and starting makes the glasses send
a fresh beginning.

Getting this into the editor needs an HEVC decoder on Windows and Linux, which
is the missing piece.
