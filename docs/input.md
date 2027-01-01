# Input

For keys and buttons there are three questions:

| Question | Function |
|---|---|
| Is it down now? | `down` |
| Did it go down since the last frame? | `pressed` |
| Did it go up since the last frame? | `released` |

Use `down` to walk and `pressed` to jump.

## Keyboard

```blood
if g.down(.Left) || g.down(.A) { x -= 300.0 * g.dt() }
if g.pressed(.Space) { g.play(jump) }
if g.pressed(.Escape) { g.quit() }
```

A key is a place on the keyboard. `.W` is above `.S` on each keyboard, also if other letters are printed there.

The [function reference](api.md#input) has all the names. The keys for digits are `.N0` to `.N9`.

## Mouse

```blood
let m = g.mouse()
g.circle(m.x, m.y, 5.0)
if g.mouse_pressed(.Left) { g.play(jump) }
```

`m.dx` and `m.dy` tell how far the mouse moved. `m.wheel` and `m.wheel_x` tell how far the wheel turned vertically and horizontally.

- `g.show_mouse(false)` hides the arrow.
- `g.capture_mouse(true)` keeps the mouse in the window. Use it for games that only need the movement.
- `g.touchpad_always(true)` lets a touchpad work while keys are held. Many desktops switch it off while somebody types, but a player always holds keys. b2d can change this on Hyprland, and only while the window of the game is in front. Other desktops keep their own rule.
- `g.clipboard()` and `g.set_clipboard("text")` read and write the system clipboard.

## Gamepads

Gamepads have the numbers 0 to 3. A player can connect one while the game runs.

```blood
let (sx, sy) = g.stick(0, .Left)
x += sx * 300.0 * g.dt()
y += sy * 300.0 * g.dt()
if g.pad_pressed(0, .A) {
    g.play(jump)
    g.rumble(0, 0.5, 0.2)
}
```

Buttons have the names of an Xbox controller. On other controllers, `.A` is the button in the same place.

`g.has_pad(0)` tells if there is a gamepad. Use it to show the right help: "Press A" or "Press Space".

You do not have to remove small wrong movements of a stick. b2d does that.

In a headset, the two controllers are gamepad 0. [Virtual reality](vr.md#hands) tells how to read the hands themselves.

## Own keys

Give the actions of your game names, and let the player choose the keys. Then the game asks for "jump" and not for Space.

```blood
let can = b2d.Actions.new()
let leap = can.add("Jump", [.Key(.Space), .Key(.W), .Pad(.A)])
let left = can.add("Left", [.Key(.A), .Key(.Left), .StickLeft(.Left)])
let right = can.add("Right", [.Key(.D), .Key(.Right), .StickRight(.Left)])
let shoot = can.add("Shoot", [.Mouse(.Left), .Trigger(.Right)])
while g.next() {
    if g.begins(can, leap) { g.play(jump) }
    if g.does(can, shoot) { score += 1 }
    x += (g.much(can, right) - g.much(can, left)) * 300.0 * g.dt()
}
```

| Question | Function |
|---|---|
| Does the player do it now? | `does` |
| Did the player begin since the last frame? | `begins` |
| Did the player stop since the last frame? | `ends` |
| How much, from 0 to 1? | `much` |

An action has at most two keys or mouse buttons, and two parts of a gamepad. `steer` makes a direction from four actions.

A menu lets the player change them. Save the text, and read it at the next start:

```blood
let can = b2d.Actions.new()
let leap = can.add("Jump", [.Key(.Space), .Pad(.A)])
can.read(g.load("keys")? ?? "")
while g.next() {
    g.begin_menu("Keys", b2d.Panel { width: 660.0 })
    if g.keys_page(mut can) { g.save("keys", can.text())? }
    g.end_menu()
}
```

If another action already has the key, the two change places. So no action is ever without one.

For help texts, b2d knows the right name: the letter that stands on this keyboard, or the sign on this gamepad. It takes what the player used last.

```blood
let can = b2d.Actions.new()
let leap = can.add("Jump", [.Key(.Space), .Pad(.A)])
g.text("Press ${g.hint(mut can, leap)} to jump", 20.0, 20.0)
let wide = g.draw_hint(mut can, leap, 20.0, 60.0, 32.0)
```

`draw_hint` draws the key or the button as a small picture. For two players, make two `Actions`, and give the second one `pad` 1.

## Touch screens

The first finger on the screen is also the mouse, so `g.mouse()` and `g.mouse_pressed(.Left)` work with it.

`g.fingers()` has all of them:

```blood
for f in g.fingers() {
    g.circle_line(f.x, f.y, 60.0)
    if f.pressed { g.play(jump) }
}
```

`f.id` stays the same as long as the finger is on the screen. `f.released` is true one time, when it leaves.

For a game with a stick and buttons, let b2d draw them. Do this one time, after `open`:

```blood
g.touch_pad(b2d.TouchPad { buttons: [.A, .B] })
```

They act as gamepad 0. Code for a gamepad needs no change. They are only there on a touch screen, and they go away when the player uses a real gamepad.

| Setting | What it gives |
|---|---|
| `left_stick: false` | No stick. |
| `arrows: true` | Four arrows in place of the left stick, for a game that goes in steps. |
| `right_stick: true` | A second stick, to aim. |
| `buttons: [.A, .B]` | Up to four of `.A`, `.B`, `.X` and `.Y`. Of two, the first is nearest to the thumb. More stand as on a gamepad. With a right stick, the first is above it and the next ones are more to the left. |
| `start: false` | No pause button at the top. |

`g.no_touch_pad()` takes them away, for a menu. A finger that is next to the controls is the mouse, and a short touch on the ground of a stick is a click.

`g.has_touch()` tells if the player uses a touch screen. Ask it before `g.has_pad(0)`: "Tap to play", "Press A" or "Press Space".

## Typed text

For names and chat, turn on typing. Then each frame has the text that the player typed:

```blood
g.type_text(true)
let typed = g.typed()
if typed.len() > 0 { name = "${name}${typed}" }
g.text(name, 20.0, 20.0)
```

Call `type_text(true)` one time, when the text field opens. Call `type_text(false)` when it closes.

## OS integration & device sensors

- **Drag-and-drop files:** `g.dropped_files()` returns file paths dropped onto the window during the current frame (on WebAssembly, dropped files are automatically loaded into memory so `read_file` works immediately).
- **Multi-monitor & locale:** `g.displays()` lists connected monitors (`Display { id, x, y, width, height, hz, scale }`), `g.set_display(id)` centers the window on a display, and `g.locale()` returns the player's OS language tag (e.g. `"en-US"`).
- **Native file dialogs:** `g.pick_file(name, ext)` and `g.pick_save(name, ext)` open OS file dialogs (returning `.None` when cancelled or headless).
- **Mobile/handheld sensors:** `g.accel()` (m/s²) and `g.gyro()` (rad/s) read live accelerometer and gyroscope sensors via SDL3 or browser `DeviceMotionEvent`.
