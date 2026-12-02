# The camera

This part is experimental. It works against the simulator and has not been
tried on real glasses.

## Which camera

The XREAL Eye gives the glasses two kinds of camera picture, and only one of
them is reachable here.

| | Tracking camera | Photo camera |
|---|---|---|
| What it is for | The glasses use it to pin their screen in space | Photos and video |
| Picture | 504x378, greyscale | Up to 1920x1080 colour |
| How it reaches the phone or computer | Over the same link as the motion data, port 52997 | As a USB webcam, after the glasses are switched into a different USB mode |
| In this addon | Yes | No |

The tracking camera's picture is coarse. People who have looked at it report
only about 16 distinct grey levels and faint stripes on alternate rows. It is
good enough to see the room, and not good enough to read text.

## When the picture arrives

The glasses send it only while they are in their own **Anchor** mode, at about
15 frames a second. In Follow mode there is no picture.

That is awkward, because head tracking in this addon wants Follow mode. In
Anchor mode the glasses move the picture themselves to keep it fixed in the
room, which fights a game that is also turning the camera. So for now it is one
or the other: Follow for a head-tracked game, Anchor to see the camera.

The addon never asks the glasses to start the camera. There are requests for
that, but when someone tried them the glasses sent four frames and stopped, and
on one occasion stopped answering until they were replugged. Listening is safe.
Asking is not understood well enough yet.

## Showing it

Add a `Quad` widget to your UI, size it 4:3, and set its Script to:

```
Packages/com.polyphase.xr.xreal/XrealCameraView
```

The quad keeps whatever it had until the first frame arrives, then shows the
camera.

## From Lua

```lua
Xreal.StartCamera()

function MyScript:Tick(deltaTime)
    local texture = Xreal.GetCameraTexture()   -- nil until a frame arrives
    if texture ~= nil and not self.assigned then
        self.quad:SetTexture(texture)
        self.assigned = true
    end
end

function MyScript:Stop()
    Xreal.StopCamera()
end
```

| Function | What it does |
|---|---|
| `Xreal.StartCamera()` | Start listening for the picture. It waits for the glasses to connect. |
| `Xreal.StopCamera()` | Stop, and let go of the texture. |
| `Xreal.GetCameraTexture()` | The picture as a Texture, or `nil` until the first frame. The same texture is updated in place after that. |
| `Xreal.GetCameraFrameRate()` | Frames in the last second. |
| `Xreal.GetCameraStatus()` | What the camera connection is doing. |

Always call `StopCamera()` when you are done, and do not keep the texture in a
variable past that point. The engine frees it when play stops.

The texture can go anywhere a texture goes: a widget, a material on a mesh, a
particle.

## Status messages

| Message | Meaning |
|---|---|
| Waiting for the glasses | The motion stream is not connected yet. |
| The glasses are not offering a camera. Is the XREAL Eye attached? | Nothing answered on the camera port. |
| Connected, no picture. The glasses send it only in Anchor mode | Connected and silent. Switch the glasses to Anchor. |
| Receiving 504x378 | Working. |

## Trying it without the glasses

The simulator sends a moving pattern of diagonal bands as the camera picture.
Start it with `--no-camera` to behave like glasses with no Eye attached.

## What would make this better

- Finding out how to start the tracking camera from the app, so it works in
  Follow mode.
- The photo camera. Other people have switched a One Pro into a mode where it
  shows up as an ordinary USB webcam (1920x1080 MJPEG) and report the same works
  on a 1S. That goes through a different USB interface from everything in this
  addon and changes how the glasses present themselves to the phone, so it has
  been left alone for now.
