# Getting started

This walks through a first run on a phone. If you only want to try it at your
desk, skip to [In the editor](#in-the-editor).

## 1. Install the addons

Copy both folders into `<Project>/Packages/`:

- `com.polyphase.xr.xreal` (this addon)
- `com.polyphase.build.target.xreal` (builds the Android app)

In the editor, run **Tools > Addons > Reload Native Addons** and press
**Continue** when it asks. `XrealHead3D` should now be in the Add Node list.

## 2. Set up the scene

1. Add an `XrealHead3D` node. Put it where the player's eyes are. If your scene
   is in metres, 1.5 to 1.7 up from the floor works for a standing player.
2. Drag your `Camera3D` onto it so the camera becomes its child. Set the
   camera's position and rotation to zero.
3. Make sure the project has a default scene set. A new project does not, and
   the app will start on an empty screen.

That is enough to look around. The node's defaults connect to the glasses when
the scene starts and treat the direction you are facing as straight ahead.

## 3. Set up the glasses

In the glasses' own menu:

- Screen mode: **Follow**. In Anchor mode the glasses move the picture
  themselves and fight the tracking.
- **Stabilizer**: off, for the same reason.
- **Developer > TCP/IP**: on. This is the connection the tracking arrives on.

If you have the XREAL Eye camera attached, check the mode again. The glasses
tend to go back to their own spatial anchoring when it is plugged in.

## 4. Build and run

1. **File > Build Profiles**, pick **Android > XREAL Glasses**, press **Build**.
2. Install the APK: `adb install -r <Project>/Build/Xreal/<Project>-xreal.apk`
3. Plug the glasses into the phone and wait for the phone's screen to show up in
   them.
4. Open the app.

The phone has one USB-C port, so you cannot have the glasses and a USB debugging
cable in at once. If you need the log, plug the phone back into the computer
afterwards and read it then, or set up wireless debugging first.

## In the editor

Plug the glasses into the computer. They show up as a second monitor and as a
network adapter. Press Play and the node follows them exactly as it does on the
phone.

To follow the glasses while editing, without pressing Play, tick **Preview In
Editor** on the node.

With no glasses at all, run the simulator:

```
python Tools/xreal-simulator.py
```

and point the addon at it from a script before the scene connects:

```lua
Xreal.SetHost("127.0.0.1")
```

`Xreal.SetHost("")` goes back to the real glasses. To use the simulator from a
phone, start it with `--bind 0.0.0.0` and give `SetHost` the computer's address
on your Wi-Fi.

## A status line helps

While you are setting things up, put the link's status on screen. A `Text`
widget with this script is all it takes:

```lua
XrealStatus = {}

function XrealStatus:Tick(deltaTime)
    if Xreal.IsTracking() then
        local yaw, pitch, roll = Xreal.GetAngles()
        self:SetText(string.format("yaw %.0f  pitch %.0f  roll %.0f", yaw, pitch, roll))
    else
        self:SetText(Xreal.GetStatus())
    end
end
```

When something is wrong, `GetStatus()` usually says what. The messages are
listed in [05-Troubleshooting.md](05-Troubleshooting.md).
