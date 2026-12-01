# How it works

For anyone changing the addon, or porting it to another pair of glasses.

## Where the data comes from

The glasses plug in as a USB-C display. They also show up as a USB network
adapter, and through it they serve a few TCP ports at a fixed link-local
address. Port 52998 streams the motion sensor. Nothing has to be sent to start
it. Connect and the records arrive.

| | |
|---|---|
| Glasses address | `169.254.2.1` or `169.254.1.1`, depending on which kind of USB network adapter the host picked |
| Port | 52998 |
| Record size | 134 bytes |
| Rate | about 1000 motion records a second, plus 400 magnetometer records |

XREAL does not document any of this. The layout below was worked out by other
people and measured on a 1S.

### The record

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | Magic: `28 36`. Some firmware sends `27 36`. |
| 2 | 4 | Length of the rest, big-endian, always 128 |
| 14 | 8 | Timestamp in nanoseconds on the glasses' clock |
| 30 | 4 | Record type: `0x0B` motion, `0x04` magnetometer |
| 34 | 12 | Gyroscope x, y, z as floats, radians per second |
| 46 | 12 | Accelerometer x, y, z as floats, metres per second squared |
| 70 | 4 | Temperature in degrees C |

Everything after the length is little-endian. Magnetometer records carry
not-a-number in the gyroscope and accelerometer fields and are skipped.

### Axes

On a 1S, as worn:

| Movement | Sensor axis | Positive |
|---|---|---|
| Looking up | x | up |
| Turning | y | to the right |
| Tilting | z | toward the right shoulder |

Polyphase uses x right, y up, looking down negative z. The y and z axes are
therefore negated on the way in. That is the `(1, -1, -1)` in
`Fusion::SetAxisSigns`, and the node's Flip properties reverse an entry.

## From readings to an orientation

`Source/Tracking/XrealFusion.cpp` does this. It is a standard complementary
filter:

1. The gyroscope's turn rate is added up over time to follow movement.
2. When the accelerometer reads close to 1 g, the head is not accelerating much
   and the reading is gravity. The difference between where gravity is felt and
   where the current orientation says it should be becomes a small extra turn
   toward the truth. That keeps pitch and roll from drifting.
3. When the head is still for half a second, whatever the gyroscope reads is its
   resting error. That error is remembered and subtracted from then on.

Heading has no outside reference. The magnetometer is in the stream, but its
offset changes between sessions and it could not be made reliable.

The orientation is kept in world terms, and recentering stores a heading to
subtract. That is why recentering never tilts the horizon.

## The connection

`Source/Tracking/XrealLink.cpp` runs a background thread that connects, reads,
and reconnects when the link drops. The game thread only ever copies out the
latest orientation, so a stalled link cannot stall the game.

On Android there is one extra step. Android keeps each network's traffic
separate and an ordinary socket uses the default network, which is Wi-Fi or
mobile data. The glasses are on their own network. `XrealNetwork_Android.cpp`
finds that network by looking for one with a `169.254.x.x` address and binds
the socket to it with `android_setsocknetwork`. That is why the app needs the
`ACCESS_NETWORK_STATE` and `INTERNET` permissions.

## Stereo

The addon does not draw anything. `Source/Stereo/XrealStereo.cpp` passes the
node's settings to the engine's Vulkan renderer, which draws the scene and the
UI once per eye. The eye offset and the skew that lines the two views up at the
convergence distance are both folded into the projection matrix, so the camera
node never moves.

## Source layout

```
Source/
  XrealAddon.cpp              entry point
  Tracking/
    XrealProtocol.h/.cpp      turns bytes into motion readings
    XrealFusion.h/.cpp        turns readings into an orientation
    XrealLink.h/.cpp          the connection and its thread
    XrealNetwork_Android.cpp  finds the glasses' network on Android
  Stereo/
    XrealStereo.h/.cpp        stereo settings, passed to the engine
  Nodes/
    XrealHead3D.h/.cpp        the node
  Lua/
    Xreal_Lua.h/.cpp          the Xreal table and the node's methods
Tools/
  xreal-simulator.py          pretends to be the glasses
Tests/
  TrackingTest.cpp            parser and orientation maths
  LinkTest.cpp                the real connection code against the simulator
  run-tests.bat
```

`XrealProtocol` and `XrealFusion` do not include any engine headers, so they
build and test on their own.

## Tests

```
Tests\run-tests.bat
```

It needs Visual Studio, and Python for the second half. It builds and runs two
programs. Neither needs the engine.

- `TrackingTest` feeds made-up records and readings through the parser and the
  filter and checks the angles that come out, including the awkward cases: a
  stream joined halfway through a record, a stall, a clock that jumps backwards,
  a shake that is not gravity.
- `LinkTest` starts the simulator and runs the real socket code against it. It
  checks that tracking starts, that the angles move the way the simulator moved
  them, and that the status says so when nothing is listening.

## Porting to other glasses

If another model streams its sensor some other way, the pieces to replace are
`XrealProtocol` (the record layout) and the addresses and port at the top of
`XrealLink.cpp`. The filter, the node and the Lua table do not care where the
readings come from.
