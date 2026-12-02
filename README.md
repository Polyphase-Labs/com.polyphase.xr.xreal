# XREAL Head Tracking for Polyphase

Head tracking and stereo 3D for XREAL One-series glasses (One, One Pro, 1S).

Add an `XrealHead3D` node to a scene, put your camera under it, and the view
turns when the wearer turns their head. Switch on stereo and the game is drawn
once per eye for the glasses' 3D mode.

Tested on an XREAL 1S with a Pixel 10 Pro XL. It also runs in the editor on
Windows and Linux when the glasses are plugged into the computer, which saves a
phone build every time you want to check something.

## What you need

- A Polyphase project.
- For Android builds, the `com.polyphase.build.target.xreal` addon. It adds the
  two permissions this one needs and builds the APK.
- For stereo, an engine build that has side-by-side stereo in its Vulkan
  renderer (`GFX_SetStereoEnabled` in `GraphicsVulkanAddon.h`). On an older
  engine, remove `XREAL_ENGINE_STEREO=1` from `package.json` and everything
  except stereo still works.

## Install

Copy this folder into your project's `Packages/` folder, then run
**Tools > Addons > Reload Native Addons** in the editor.

## Quick start

1. Add an `XrealHead3D` node to your scene, at the height of the player's eyes.
2. Make your `Camera3D` a child of it, with its position and rotation at zero.
3. On the glasses, pick **Follow** as the screen mode and turn the
   **Stabilizer** off. Leave **Developer > TCP/IP** on.
4. Plug the glasses in and play.

The node only drives its own rotation. Where the head is, and which way is
straight ahead, comes from its parent, so you can hang it off a player body or a
vehicle seat.

Give the player a way to recenter. Heading drifts a little over time and there
is nothing in the glasses to correct it.

```lua
function Player:Tick(deltaTime)
    if Input.IsGamepadPressed(Gamepad.A) then
        Xreal.Recenter()
    end
end
```

## Stereo 3D

Tick **Stereo 3D** on the node, switch the glasses to 3D in their own menu, and
wait a few seconds for the picture to come back. For Full SBS the addon can do
the switching for you.

Use the glasses' **Half SBS** mode with a phone. Full SBS needs a 3840x1080
picture, which Pixel phones cannot send, and it does not line up when the phone
is mirroring its screen.

More in [Documentation/03-Stereo3D.md](Documentation/03-Stereo3D.md).

## The camera

With the XREAL Eye attached, the glasses' small greyscale tracking camera can be
shown in a scene. Put a `Quad` widget in your UI and attach
`Packages/com.polyphase.xr.xreal/XrealCameraView` to it.

It is experimental and has not been tried on real glasses yet. The picture only
arrives while the glasses are in their own Anchor mode. See
[Documentation/07-Camera.md](Documentation/07-Camera.md).

## Ready-made scripts

In `Scripts/`, usable from any project as
`Packages/com.polyphase.xr.xreal/<name>`:

| Script | Attach to | What it does |
|---|---|---|
| `XrealStatus` | a Text widget | Shows what the tracking is doing. Tap, R or A recenters. |
| `XrealComfortMenu` | a Text widget | A menu for 3D on/off, depth, screen distance and recenter. Start or Tab opens it. |
| `XrealCameraView` | a Quad widget | Shows the glasses' camera. |

## Working without the glasses

```
python Tools/xreal-simulator.py
```

and, before the scene connects:

```lua
Xreal.SetHost("127.0.0.1")
```

The simulator sends the same data the glasses do, with a head that slowly looks
left and right and nods. It also answers the 3D switch and sends a test pattern
as the camera picture.

## Documentation

| File | What is in it |
|---|---|
| [01-GettingStarted.md](Documentation/01-GettingStarted.md) | Setting up the glasses, the scene and a first run |
| [02-HeadTracking.md](Documentation/02-HeadTracking.md) | The node's properties, recentering, drift, smoothing |
| [03-Stereo3D.md](Documentation/03-Stereo3D.md) | Half and Full SBS, eye separation, convergence |
| [04-LuaAPI.md](Documentation/04-LuaAPI.md) | Every Lua function |
| [05-Troubleshooting.md](Documentation/05-Troubleshooting.md) | What the status messages mean and what to try |
| [06-HowItWorks.md](Documentation/06-HowItWorks.md) | The data format, the maths, the source layout, the tests |
| [07-Camera.md](Documentation/07-Camera.md) | The glasses' camera: what it is, how to show it, what is not known |

## Limits

- It tracks where the head points. It does not track where the head is.
- Heading drifts slowly. Pitch and roll do not, because gravity corrects them.
- XREAL does not publish the format this reads. A firmware update to the glasses
  could break tracking until the addon is updated.
- It can switch the glasses to Full SBS and back, and set their brightness. It
  cannot select Half SBS, which is the 3D mode phones need. Nobody has found the
  request for that yet, so it stays a menu choice.

## Credits

The layout of the motion stream and the 1S sensor axes come from the published
findings of [Skarian/one-xr](https://github.com/Skarian/one-xr),
[kevindurb/xreal-linux](https://github.com/kevindurb/xreal-linux) and
[wheaney/XRLinuxDriver](https://github.com/wheaney/XRLinuxDriver). None of their
code is included here.
