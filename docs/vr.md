# Virtual reality

One line in `Setup` shows your game in a headset. Without a headset, the same program starts in its window, as before.

![Both eyes of a player at a booth: two hands over six yellow balls, and ten cans on a table](images/vr.jpg)

```blood
namespace room

pub fn main() fails { b2d.Error } {
    provide { b2d.Host } {
        let g = b2d.open(b2d.Setup { title: "Room", depth: true, samples: 4, vr: true })?
        defer g.close()
        let floor = g.make_mesh(b2d.Shape3.plane(20.0, 20.0, 1), b2d.Look { color: b2d.hex(0x55704A) })
        let ball = g.make_mesh(b2d.Shape3.ball(0.2, 24), b2d.Look { color: b2d.hex(0xFF3B4E) })
        g.vr_room(b2d.VrRoom {})
        while g.next() {
            g.begin_3d(b2d.Camera3 { eye: b2d.v3(0.0, 1.6, 2.0), target: b2d.v3(0.0, 1.2, 0.0) })
            g.mesh(floor, b2d.Place3 {})
            g.mesh(ball, b2d.Place3 { at: b2d.v3(0.0, 1.2, -1.0) })
            g.vr_hands(b2d.Look { color: b2d.hex(0xE8C4A8) })
            g.end_3d()
            g.text("A ball", 20.0, 20.0)
        }
    }
}
```

To see it without a headset, start it in the [simulator](#try-it-without-a-headset): `B2D_VR=fake blood run room.main`.

This part of b2d is new. Its tests use the OpenXR runtime Monado, a strict stand-in for OpenXR on Linux and in the Android emulator, and Chromium. On a Meta Quest 3, [cans](../examples/cans/src/main.blood) runs at 72 pictures a second. Nobody has tried another headset yet, so tell us what does not work.

[cans](../examples/cans/src/main.blood) is a small game for a headset and for a screen. The player takes balls with the hands and throws them at cans.

## Where it works

| The player has | You make |
|---|---|
| A headset on a PC with Linux | [The normal program](sharing.md). The player needs an OpenXR runtime, such as SteamVR, Monado or WiVRn |
| A headset on a PC with Windows | [The normal Windows program](windows.md). The player needs an OpenXR runtime, such as SteamVR or the Meta app |
| A headset with Android inside, such as a Quest, a Pico or an Android XR device | [An app for headsets](#an-app-for-headsets), with `tools/android.py --vr` |
| A browser in a headset, or a browser on a PC with one | [The normal web page](web.md). It gets the button **Enter VR** |

The program looks for the headset itself. A player without one sees no message and no change.

## Where the player is

Everything is in metres. There are two ways to put the player into the world.

**With a room**, the player stands on the ground of your world. They walk, bend down and look around a corner:

```blood
g.vr_room(b2d.VrRoom { at: b2d.v3(0.0, 0.0, 4.0), yaw: 0.0, size: 1.0 })
```

- `at` is the point on the ground where the player stands at the start.
- `yaw` is where they look. 0 is against z, which is where a camera looks by default.
- `size` is how large the player is. With 10, the player is a giant, and your world looks like a toy on a table.

**Without a room**, the player sits at the camera of `begin_3d` and turns with it. This is right for a car, for a plane, and for a game that had no plan for a headset. The horizon stays level: b2d takes the direction of the camera, but not its tilt.

In both cases, the eyes of the player are the camera of the scene. From your `Camera3`, b2d takes `near` and `far`. `fov` does nothing, because the lenses of the headset decide it.

### Move the player

```blood
if g.vr_hand(.Left) is .Some(h) {
    let (x, y) = h.stick
    let ahead = g.vr_head().turn.apply(b2d.v3(0.0, 0.0, 1.0))
    let way = b2d.v3(ahead.x, 0.0, ahead.z).unit()
    let right = way.cross(b2d.v3(0.0, 1.0, 0.0))
    g.vr_stand(g.vr_feet().plus(way, y * 2.0 * g.dt()).plus(right, x * 2.0 * g.dt()))
}
if g.pad_pressed(0, .RightStick) { g.vr_turn(3.1416) }
```

- `vr_stand` brings the feet to a point. Use it for a walk with the stick, and to jump to a place that the hand points at.
- `vr_turn` turns the player on the spot.
- `vr_feet` is the point on the ground below the head. `vr_head` is the head itself. Its front, `turn.apply(v3(0, 0, 1))`, is where the player looks.
- `vr_area` is the size of the free floor, when the headset knows it.
- `vr_recenter` makes the place of the player the middle again. The player can also do this in the menu of the headset.

A world that moves while the body stands still makes many people sick. Jumps and turns in steps help. Give the player the choice.

## Hands

`vr_hand` tells where a hand is and what it does. It is `.None` while the headset does not see the hand.

```blood
if g.vr_hand(.Right) is .Some(h) {
    // A ball in the hand.
    w.glide_to(a, h.grip.at, h.grip.turn, 1.0 / 60.0)
    // The player opens the hand: the ball flies.
    if g.vr_released(.Right, .Squeeze) {
        w.set_speed(a, h.speed)
        w.set_spin(a, h.spin)
    }
    // A shot goes where the hand points.
    if g.vr_pressed(.Right, .Trigger) && w.ray(h.aim.from, h.aim.from.plus(h.aim.way, 50.0), b2d.Seek3 {}) is .Some(s) {
        w.kick(s.body, h.aim.way.mul(5.0))
        g.vr_rumble(.Right, 0.8, 0.1)
    }
}
```

| Part | What it is for |
|---|---|
| `grip` | A thing in the closed hand, such as a sword. Its front goes from the little finger to the thumb |
| `place` | A thing that points, such as a torch. Its front is where the hand points |
| `aim` | The line from the hand to what it points at |
| `trigger`, `squeeze` | How far the two fingers pull, from 0 to 1 |
| `stick` | The stick. x goes right and y goes up |
| `speed`, `spin` | How the hand moves and turns, for things that the player throws |
| `bare` | The headset sees the hand itself, without a controller |

The buttons are `.Trigger`, `.Squeeze`, `.A`, `.B`, `.Stick` and `.Menu`. `.A` is the lower button of each controller, and `.B` is the upper one. On the left side they have the names X and Y.

A hand without a controller works too. To pinch is the trigger, and to close the hand is the grip.

`g.vr_hands(look)` draws both hands with their fingers. `g.vr_fingers(side)` gives the 26 joints for hands of your own, or to press a button with a fingertip: 10 is the tip of the index finger. For a controller, b2d works out the fingers from the trigger and the grip.

## Menus and points

What you draw in 2D comes onto a panel that floats in front of the player. The code stays the same: `g.text`, `g.button`, images and canvases.

- While a menu is open, or while there is no scene, each hand shows a laser. The laser is the mouse, and the trigger is its left button. The stick turns the wheel.
- In a game in 3D without a menu, there is no laser. `g.mouse()` still tells where the hand points on the panel, and the trigger still clicks.
- A game that is only 2D also works. Its whole picture is on the panel, as on a large screen.

`vr_panel` says where the panel is:

```blood
// On a wall of the world, 3 metres wide.
g.vr_panel(b2d.VrPanel { at: .World { place: b2d.Place3 { at: b2d.v3(0.0, 2.0, -4.0) } }, wide: 3.0 })
// Above the left hand, as a watch.
g.vr_panel(b2d.VrPanel { at: .Hand { side: .Left }, wide: 0.3 })
// In front of the player again.
g.vr_panel(b2d.VrPanel {})
```

| `at` | Where it is |
|---|---|
| `.Follow` | In front of the player. It comes after them when they turn away. This is the start value |
| `.Front` | In front of the place where the player started. It stays there |
| `.Hand` | Above a hand |
| `.World` | At a place in the world. Its front is the side that people read |
| `.Off` | Nowhere |

Text that is good on a screen can be too small on a panel. Take at least `g.readable()` for its size. It knows how far away the panel is.

## Controllers as a gamepad

The two controllers are also [gamepad 0](input.md#gamepads). So a game for a gamepad works in a headset without a change.

| Gamepad | Controllers |
|---|---|
| Sticks, and to press them | The two sticks |
| `.A`, `.B` | The two buttons on the right |
| `.X`, `.Y` | The two buttons on the left |
| Triggers | Triggers |
| `.LeftShoulder`, `.RightShoulder` | The grips |
| `.Start` | The menu button |

`g.rumble(0, ..)` shakes both controllers.

## Try it without a headset

`B2D_VR=fake` shows your game in a simulated headset, in the window. It works with every game, also without `vr: true`:

```sh
B2D_VR=fake blood run cans.main
```

| You do | In the simulator |
|---|---|
| Move the mouse | The hand points there |
| Left button | The trigger |
| Middle button | The grip |
| Wheel | The hand goes forward and back |
| Hold the right button, and move the mouse | The head turns |
| Hold the right button, and W A S D Q E | The head moves. Q goes down, and E goes up |
| Hold the right button, and the arrow keys | The stick |
| Hold the right button, and F | The grip |
| Hold the right button, and 1 2 3 4 | The buttons `.A`, `.B`, `.Stick` and `.Menu` |
| Hold the right button, and Tab | You move the left hand, until you hold the right button without Tab |

| Setting | What it does |
|---|---|
| `B2D_VR=fake` | The simulator, with the picture of one eye |
| `B2D_VR=both` | The simulator, with both eyes side by side |
| `B2D_VR=on` | Shows any game in a real headset, also without `vr: true` |
| `B2D_VR=off` | Starts in the window, also when there is a headset |

[`B2D_SHOT` and `B2D_KEYS`](tools.md#pictures-and-films) work in the simulator, so you can test your game for headsets with a script.

The simulator does not show how it feels, and how quick a headset is. So try your game on a real one before you share it.

## An app for headsets

A Quest, a Pico and an Android XR headset start Android apps. Make one with the tool for [Android](android.md), and add `--vr`:

```sh
python3 tools/android.py cans.main --vr -o cans-vr.apk
adb install cans-vr.apk
```

- This is a second app. The app for phones is the one without `--vr`, because a phone and a headset need different entries in the app.
- It runs on Android 10 or later. Your game needs b2d v0.24.0 or newer, and the `tools/android.py` of that version.
- To install it, turn on the developer mode of the headset, and connect it with a cable.
- `--run` installs the app and starts it. `adb logcat -s b2d` shows its messages.
- To give it to players, sign it with [your own key](android.md#give-it-to-players). Each store has its own rules for what an app must do.

On Android XR, b2d does not ask for the permission to see the fingers. There it works them out from the trigger and the grip.

## In a browser

`python3 tools/web.py` makes the page as before. When the browser finds a headset, a game with `vr: true` shows the button **Enter VR**.

- The browser gives a headset only to a page with `https://`, or to `localhost`.
- A page in an `<iframe>` needs `allow="xr-spatial-tracking"`.
- The browser wants a click before it starts. So `g.start_vr()` shows the button, or starts at once after the player clicked in the game.
- `?vr=on` at the end of the address shows the button for any game, and `?vr=off` for none.
- The button `.Menu` does not exist there, because the browser keeps it.

## Start and stop

With `vr: true`, the game looks for a headset at its start. To let the player decide, leave it out and use these:

```blood
g.begin_menu("Start", b2d.Panel {})
if g.vr() {
    if g.button("Back to the screen") { g.stop_vr() }
} else if g.button("Play in VR") {
    if !g.start_vr() { g.set_title("No headset found") }
}
g.end_menu()
```

- `g.start_vr()` returns false when the computer has no software for headsets. When it has, the headset shows the game after a few frames.
- `g.vr()` tells whether the headset shows the game now. Ask it in each frame, because the headset can come and go.
- While the menu of the headset covers the game, `g.has_focus()` is false. Pause the game then.
- When the player takes the headset off, a game on a PC can go back to its window until they put it on again. A headset with Android inside stops the game, as a phone does: [save when `g.leaves()` is true](android.md#when-the-player-leaves).
- The window shows what one eye sees, so that others can watch.

## Make it fast

A headset wants 72 to 120 pictures in a second, and each of them has two eyes. A picture that comes too late makes the player dizzy.

- b2d collects and sorts a scene one time, and draws it for each eye. So the time of the processor grows less than that of the graphics chip.
- Shadow maps are made one time for both eyes.
- `g.stats()` has the time of a frame. At 72 pictures in a second, the game has 13.8 ms for all of it. At 90 it has 11.1 ms.
- `Effects { size: 0.8 }` draws the scene smaller. It is the quickest help.
- On a headset with Android inside, leave out `effects` and `water` at first. Use one shadow map, and `samples: 4`.
- [Scenes in 3D](performance.md#scenes-in-3d) tells what the rest costs.

## When it does not work

- **The game stays in the window.** Start the software of the headset first. On Linux, the file `~/.config/openxr/1/active_runtime.json` names the runtime, or the variable `XR_RUNTIME_JSON` does.
- **The program tells why.** Start it in a terminal. When there is a runtime but it cannot show the game, b2d writes the reason.
- **Everything is too large or too small.** One unit of your world is one metre. Change `size` in `VrRoom`.
- **The player is in the ground.** `at` in `VrRoom` is the ground, and not the eyes.
- **A thing looks flat or doubled.** A picture in 2D behind the scene, such as a painted sky, has no depth. Use `g.sky` or a skybox.

Mixed reality passthrough is enabled with `g.vr_set_passthrough(.AlphaBlend)`, foveated rendering with `g.vr_set_foveation(.Medium)`, dynamic resolution scaling with `DynamicRes`, spatial anchors with `AnchorStore`, eye gaze with `g.vr_eye_gaze()`, grab/throw interaction with `VrGrabber`, and arc teleportation with `VrLocomotion`.
