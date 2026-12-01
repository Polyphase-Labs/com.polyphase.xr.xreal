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
