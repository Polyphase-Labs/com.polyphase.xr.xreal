# Lua API

Everything lives in a global table called `Xreal`. It is there whether or not
the scene has an `XrealHead3D` node, so a script can use tracking data for
something other than turning a camera.

## Connection

### `Xreal.IsSupported()`

Returns `false` on platforms the glasses cannot reach (GameCube, Wii, 3DS).
The other functions are safe to call there. They just do nothing.

### `Xreal.Connect()`

Starts looking for the glasses and keeps trying until `Disconnect()`, so they
can be plugged in at any point. `XrealHead3D` calls this for you when **Auto
Connect** is on.

### `Xreal.Disconnect()`

Stops looking and drops the connection.

### `Xreal.IsTracking()`

`true` while head movement is arriving. It goes `false` if the glasses are
unplugged and back to `true` by itself when they return.

### `Xreal.GetStatus()`

One line of text saying what the connection is doing or what went wrong.
See [05-Troubleshooting.md](05-Troubleshooting.md) for the list.

### `Xreal.GetSampleRate()`

How many motion readings arrived in the last second. Around 1000 is healthy.
A number far below that means the link is struggling.

### `Xreal.SetHost(address)`

Connects to the simulator at `address` (for example `"127.0.0.1"`) in place of
the glasses. An empty string goes back to the glasses. It takes effect the next
time the addon connects, so call it before `Connect()` or before the scene
starts.

## Orientation

### `Xreal.GetAngles()`

Returns three numbers in degrees: `yaw, pitch, roll`.

| Angle | Positive means |
|---|---|
| yaw | turned to the left |
| pitch | looking up |
| roll | head tilted toward the left shoulder |

They are measured from the last recenter. All three are 0 until tracking starts.

```lua
local yaw, pitch, roll = Xreal.GetAngles()
if pitch < -35 then
    -- the player is looking at their feet
end
```

### `Xreal.Recenter()`

Makes the current heading straight ahead. Pitch and roll are left alone.

## Stereo

### `Xreal.HasStereo()`

`true` when the engine can draw stereo here. See
[03-Stereo3D.md](03-Stereo3D.md).

### `Xreal.SetStereo(on)` / `Xreal.IsStereo()`

Turns side-by-side drawing on or off.

### `Xreal.SetHalfSbs(on)` / `Xreal.IsHalfSbs()`

`true` for the glasses' Half SBS mode, `false` for Full SBS.

### `Xreal.SetEyeSeparation(units)` / `Xreal.GetEyeSeparation()`

Distance between the eyes in world units. 0.064 for a scene in metres.

### `Xreal.SetConvergence(units)` / `Xreal.GetConvergence()`

Distance at which things appear at the depth of the glasses' screen.

## Asking the glasses to do things

These go to the glasses over a second connection. They need the glasses to be
connected, and they are sent in the background, so the result shows up a moment
after the call returns.

### `Xreal.SetGlassesFullSbs(on)`

`true` switches the glasses to Full SBS (3840x1080). `false` switches them back
to 2D. The picture goes black for a couple of seconds while they change over.
There is no request for Half SBS.

### `Xreal.SetGlassesBrightness(level)`

0 is dimmest, 9 is brightest. Values outside that are clamped.

### `Xreal.RefreshGlassesMode()`

Asks the glasses what mode they are in. Read the answer with `GetGlassesMode()`
a moment later.

### `Xreal.GetGlassesMode()`

Returns two numbers, `mode, format`. Each is -1 until the glasses have answered.

| mode | Meaning |
|---|---|
| 0 | 2D |
| 1 | Full SBS |

`format` is the picture format the glasses are offering. On a 1S, 29 is
1920x1200 and 5 is 3840x1080. Other values exist and are not all identified. The
addon writes both numbers to the log each time it reads them, which is how the
unknown ones can be worked out: set a mode in the glasses' menu, call
`RefreshGlassesMode()`, and look at the log.

### `Xreal.GetControlStatus()`

One line saying how the last request went, for example `Done: set 3D mode` or
`The glasses refused to set 3D mode (status 10001)`.

## Node methods

An `XrealHead3D` node has every `Node3D` method plus two of its own:

```lua
head:Recenter()
head:IsTracking()
```

The node's settings are ordinary properties, so the usual property calls work
on them from a script.

## Example: a look-to-select menu

```lua
LookMenu = {}

function LookMenu:Tick(deltaTime)
    if not Xreal.IsTracking() then
        return
    end

    local yaw = Xreal.GetAngles()
    local choice = 2
    if yaw > 15 then
        choice = 1          -- looking left
    elseif yaw < -15 then
        choice = 3          -- looking right
    end

    self:Highlight(choice)
    if Input.IsGamepadPressed(Gamepad.A) then
        self:Pick(choice)
    end
end
```
