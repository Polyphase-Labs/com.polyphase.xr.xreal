# Head tracking

## The XrealHead3D node

`XrealHead3D` is a `Node3D` that sets its own rotation from the glasses every
frame. Anything parented to it turns with the head. Usually that is the camera,
but it can be a weapon, a flashlight or a helmet model too.

It leaves its position alone, and it rotates relative to its parent. So:

- To move the player, move the parent.
- To turn the player with a stick, rotate the parent. Head movement is added on
  top.
- When the glasses are not connected the node keeps whatever rotation it has.
  A scene can carry a mouse-look script for desk testing and it will not fight
  the tracking, as long as the script only runs when `Xreal.IsTracking()` is
  false.

There is one connection to the glasses for the whole game. Several
`XrealHead3D` nodes all read the same head.

## Properties

| Property | Default | What it does |
|---|---|---|
| Auto Connect | on | Start looking for the glasses when the scene starts. Turn it off if you want to call `Xreal.Connect()` yourself. |
| Recenter On Start | on | Treat the direction the head points when the scene starts as straight ahead. |
| Track Yaw | on | Follow left and right turns. |
| Track Pitch | on | Follow looking up and down. |
| Track Roll | on | Follow tilting the head to the side. Some games feel better with this off. |
| Smoothing Seconds | 0 | 0 follows the head exactly. Small values such as 0.03 to 0.08 take the edge off jitter and add a little lag. |
| Preview In Editor | off | Follow the glasses in the editor viewport without pressing Play. |
| Flip Pitch / Yaw / Roll | off | Reverse an axis. Only needed if a head movement turns the view the wrong way. |
| Stereo 3D, Half SBS, Eye Separation, Convergence | | See [03-Stereo3D.md](03-Stereo3D.md). |

## Recentering

Recentering makes the direction the head points right now the new straight
ahead. It only changes heading. Up and down always match the real world,
because the glasses can feel gravity.

Bind it to a button. Players need it more often than you would expect: after
turning their chair, after taking the glasses off and putting them back on, and
every few minutes to take out drift.

```lua
Xreal.Recenter()        -- from anywhere
head:Recenter()         -- on a node, does the same thing
```

## Drift

The glasses have a gyroscope and an accelerometer. The accelerometer gives a
true "down", so pitch and roll stay correct forever. Nothing gives a true
"north" (the glasses do have a compass, but its readings are not usable), so
heading is worked out by adding up small turns, and small errors add up with
them.

The addon measures the gyroscope's resting error whenever the head is still and
subtracts it, which keeps the drift small. Expect a few degrees over several
minutes. If you see much more than that, let the glasses sit still on the table
for a couple of seconds after plugging them in.

## Smoothing

The raw tracking is already steady, and at about 1000 readings a second there
is no visible stepping. Leave smoothing at 0 unless you have a reason. The usual
reason is a far-away, high-contrast target such as small text, where tiny head
tremors are distracting.

## If an axis is backwards

The sensor's axes were measured on an XREAL 1S. If you have a different model
and looking left turns the view right, tick **Flip Yaw**. The same goes for
pitch and roll. The setting is saved with the scene.
