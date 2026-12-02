# Stereo 3D

With stereo on, the engine draws the scene twice, once from each eye's position,
side by side. The glasses in 3D mode show the left half of the picture to the
left eye and the right half to the right eye. The UI is drawn once per eye as
well, so text reads as a single line.

## Turning it on

1. Tick **Stereo 3D** on the `XrealHead3D` node, or call `Xreal.SetStereo(true)`.
2. On the glasses, open the menu and switch to 3D mode.
3. Wait. The picture goes black for a few seconds while the glasses change mode.
   It is easy to think they have frozen.

The glasses forget 3D mode when they are unplugged, so you will do steps 2 and 3
each time, unless the addon does it for you.

## Letting the addon switch the glasses

Tick **Switch Glasses To 3D** on the node. When the scene starts and the glasses
are connected, the addon asks them for Full SBS, and it puts them back to 2D
when the scene stops.

This only works for **Full SBS**, so **Half SBS** has to be unticked too. The
request that selects Half SBS is not known. With Half SBS ticked the addon
leaves the glasses alone and you pick the mode in their menu as before.

So in practice:

- From a computer, or a device that can send 3840x1080: untick Half SBS, tick
  Switch Glasses To 3D, and it is automatic.
- From a Pixel: leave Half SBS ticked and use the menu.

The same thing from a script:

```lua
Xreal.SetGlassesFullSbs(true)     -- Full SBS
Xreal.SetGlassesFullSbs(false)    -- back to 2D
```

## Half SBS or Full SBS

The glasses offer two 3D modes, and the **Half SBS** property has to match the
one you pick.

| | Half SBS | Full SBS |
|---|---|---|
| Picture the glasses expect | 1920x1080 | 3840x1080 |
| What the glasses do | Stretch each half to fill an eye | Show each half as it is |
| Sharpness | Half the horizontal detail | Full |
| Works when the phone mirrors its screen | Yes | No |
| Works on Pixel phones | Yes | No, they cannot send 3840x1080 |
| The addon can switch the glasses to it | No | Yes |

**Half SBS** is the default because it is the one that works from a phone.
Small text will look softer than it does in 2D. Make HUD text larger than you
would normally.

Use Full SBS from a computer, or from a device that can send a 3840x1080
picture and run the game on the glasses' display.

## Eye separation

The distance between the two eye positions, in world units. Human eyes are
about 0.064 m apart, so 0.064 is right for a scene built in metres. If your
scene uses a different scale, scale this to match. A scene where 1 unit is a
centimetre wants 6.4.

Making it larger makes everything look like a small model. Making it smaller
flattens the depth. If the 3D is uncomfortable, lower this first.

## Convergence

The distance at which things appear to sit at the depth of the glasses' virtual
screen. Things nearer than this come out toward the viewer. Things farther away
sit behind it.

Set it to about the distance of whatever the player looks at most. For a
first-person game, 2 to 4 metres is a reasonable start. If everything seems to
float in front of the screen and is tiring to look at, raise it. Setting it to 0
uses parallel eyes, which puts the whole scene in front of the screen and is
rarely what you want.

## From Lua

```lua
if Xreal.HasStereo() then
    Xreal.SetHalfSbs(true)
    Xreal.SetEyeSeparation(0.064)
    Xreal.SetConvergence(3.0)
    Xreal.SetStereo(true)
end
```

A settings menu with a 3D toggle and a depth slider (eye separation from 0 to
about 0.07) goes a long way. People differ in how much depth they find
comfortable.

There is one ready to use. Add a Text widget and set its Script to
`Packages/com.polyphase.xr.xreal/XrealComfortMenu`. Start on a gamepad, or Tab,
opens it. It has recenter, 3D on and off, Half or Full SBS, depth and screen
distance. Copy it into your own project to restyle it.

## What is drawn per eye

- Perspective cameras: yes.
- UI widgets: yes, squeezed into each half.
- Orthographic cameras: drawn the same for both eyes, so they look flat.
- The Blur and FXAA post effects work across the whole picture and will smear
  the middle seam. Leave them off in stereo.

## Where stereo is available

`Xreal.HasStereo()` tells you. It is false on the consoles, and false if the
addon was built without `XREAL_ENGINE_STEREO=1` for an older engine. In the
editor, stereo shows while playing and never in the editing viewport.
