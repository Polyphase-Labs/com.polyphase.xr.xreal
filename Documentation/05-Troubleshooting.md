# Troubleshooting

Start with `Xreal.GetStatus()`. Put it on screen while you are setting up.

## Status messages

| Message | What it means | What to try |
|---|---|---|
| Not started | Nothing has asked for a connection. | Tick **Auto Connect** on the node or call `Xreal.Connect()`. |
| Looking for the glasses | Just started. | Wait a second. |
| Glasses not found. Plug them in over USB-C | No answer at the glasses' address. | Check the cable. Check **Developer > TCP/IP** is on in the glasses' menu. Unplug and plug back in. |
| Connected, waiting for motion data | The glasses answered. | It should change to Tracking within a second. |
| Tracking | Working. | |
| Connected, but the glasses are not sending motion data | The glasses accepted the connection and stayed silent. | Replug the glasses. If it keeps happening, restart them by unplugging for ten seconds. |
| Connected, but the glasses are sending data this addon does not understand | The stream is not in the format the addon knows. | Probably a firmware update changed it. Check for a newer version of this addon. |
| The glasses closed the connection | They dropped it from their side. | Usually a replug in progress. It reconnects by itself. |
| The app may not list networks. It needs the ACCESS_NETWORK_STATE permission | Android only. The app's manifest is missing a permission. | Build with the XREAL build target, which adds it. |
| Android would not let the app use the glasses' network. It needs the INTERNET permission | Android only. Same cause. | Same fix. |
| XREAL glasses are not supported on this platform | You are on a console. | Nothing to do. |

## The view turns the wrong way

Tick the matching **Flip** property on the node. This should only happen on a
model other than the 1S.

## The picture swims or lags behind my head

The glasses are doing their own stabilising on top of the game's tracking.
Set the screen mode to **Follow** and turn the **Stabilizer** off.

## The view slowly turns by itself

That is drift, and a little of it is normal. If it is fast, the gyroscope's
resting error has not been measured yet. Hold your head still for two seconds.

## It works in the editor and not on the phone

- Check the app was built with the XREAL build target. A build from the plain
  Android target may be missing the network permissions.
- Read the log: `adb logcat -s Polyphase:V | grep XREAL`
- On the phone, some VPN and "private DNS" apps take over all networking and
  can block the link to the glasses. Turn them off to test.

## The phone loses its internet when the glasses are plugged in

The glasses show up to the phone as a network adapter and some phones try to
use it for internet. XREAL's own fix is to turn **Developer > TCP/IP** off, but
that also turns off tracking. Reconnecting Wi-Fi after plugging the glasses in
usually sorts it out.

## The screen goes black when I switch the glasses to 3D

Wait five seconds. The glasses drop the picture and bring it back in the new
mode. If it never comes back in Full SBS, the phone cannot send a 3840x1080
picture. Use Half SBS.

## In 3D I see double

- **Half SBS** on the node has to match the mode the glasses are in.
- The game has to fill the whole screen. The XREAL build target takes care of
  that. A different Android build may leave a strip beside the camera cutout,
  which shifts the picture off centre.
- Full SBS does not work with a mirrored phone screen at all.

## Switch Glasses To 3D does nothing

- It only switches to Full SBS. With **Half SBS** ticked it leaves the glasses
  alone.
- It waits for the glasses to connect. Check the status says Tracking.
- `Xreal.GetControlStatus()` says how the request went.

## The picture never comes back after switching to Full SBS

The phone or computer cannot send a 3840x1080 picture. Unplug the glasses and
plug them back in. They always start in 2D.

## The 3D is tiring to look at

Lower **Eye Separation**, then raise **Convergence**. See
[03-Stereo3D.md](03-Stereo3D.md).

## The app shows a black screen and never starts

That is an engine problem, not this addon. Older engine builds freeze at
startup on Android because of a lock in the logging code. Update the engine.
