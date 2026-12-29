# Menus

b2d has the parts of a menu: buttons, switches, sliders, choices, text fields, lists, tabs, bars, cells and short messages. They work the same with the mouse, keys, a gamepad and fingers.

You call each part in every frame. The call draws it, and returns what the player did.

```blood
g.begin_menu("Pause", b2d.Panel {})
if g.button_with("Go on", b2d.Item { main: true }) { score = 0 }
if g.button("Quit") { g.quit() }
g.end_menu()
```

There is nothing to make before, and nothing to remove after. A menu is open as long as you call it.

## The parts

```blood
let (volume, shake, quality) = (0.8f32, true, 1u64)
g.begin_menu("Settings", b2d.Panel { width: 520.0, dim: 0.4 })
let _ = g.slider("Music", mut volume, b2d.Range {})
let _ = g.toggle("Shake the gamepad", mut shake)
if g.choice("Quality", ["Low", "Middle", "High"], mut quality) { g.note("The quality is new") }
if g.field("Name", mut name, 20) { g.note("Hello, $name") }
g.end_menu()
```

| Call | What it is | It returns |
|---|---|---|
| `button`, `button_with` | A button. `Item` adds a picture, a note, or the accent colour | `true` for a press |
| `toggle` | A switch for a `bool` | `true` for a change |
| `slider` | A number in a `Range` | `true` for a change |
| `choice` | One of several words | `true` for a change |
| `tabs` | The pages of a menu. Q and E, or the shoulder buttons, change them | `true` for a change |
| `field` | Text that the player writes. Supports selection (`Shift+arrows`, `Ctrl+A/C/X/V`) and a gamepad on-screen keyboard | `true` after Enter or Done |
| `text_area` | Multi-line text area with newlines (`Enter`), selection, scrolling, and gamepad keyboard | `true` after `Ctrl+Enter` or Done |
| `heading`, `label`, `picture`, `bar`, `divider`, `space` | Things to look at | |

## Where things stand

Parts stand under each other. `row` puts the next ones side by side. The numbers are their weights.

```blood
g.begin_menu("Sure?", b2d.Panel { width: 420.0 })
g.label("The old game will be lost.")
g.row([1.0, 2.0])
if g.button("No") { score = 1 }
if g.button_with("Start again", b2d.Item { main: true }) { score = 0 }
g.end_menu()
```

- `begin_column` and `end_column` put several parts under each other in one place of a row.
- `Panel` has the place of the menu: `x` and `y` go from 0 (left, top) to 1 (right, bottom).
- `g.at(x, y, w, h)` gives the next part its own rectangle in the picture, also without a menu.
- `g.blank(height)` keeps a place for your own drawing, and returns where it is.

Sizes are in the unit of menus: 1/720 of the height of the picture. On a phone the unit is larger, so that a thumb finds each button, and the menu stays in the safe area. `g.menu_unit()` returns this unit in the units of your game.

A menu that is too high for the picture scrolls.

## Lists

```blood
let (server, n) = (0u64, 100000u64)
g.begin_menu("Join a game", b2d.Panel { height: 500.0 })
g.begin_list(0.0)
let (from, end) = g.rows(n, 40.0)
for i in from..end {
    if g.button_with("Server $i", b2d.Item { on: i == server, align: .Left, note: "4/16" }) { server = i }
}
g.end_list()
g.end_menu()
```

`rows` tells which rows are in sight. Draw only these. A list with a million rows then costs as much as a short one. For a short list you can leave out `rows`, and draw all of it.

## A bag with things

```blood
let bag: Vec<u32> = [3, 0, 7, 0]
g.begin_menu("Bag", b2d.Panel {})
g.begin_cells(0, 4, 64.0)
for n in bag {
    let c = g.cell(b2d.Slot { picture: if n > 0 { .Some(ship) } else { .None }, count: n })
    if c.hot && n > 0 { g.tip("A small ship") }
}
g.end_cells()
g.end_menu()
if g.carried() is .Some(c) {
    // `to` is `None` when the player let it go outside of all cells.
    if c.to is .Some(_) { bag.swap(c.from_at, c.to_at) }
}
```

The player pulls a thing with the mouse or a finger, or takes it with Enter or A and puts it down in the same way. `carried` tells it for one frame, and your game moves the thing. The first number of `begin_cells` tells two bags apart.

`c.second` is the second mouse button, or X. `carried` has `half` when the player took the thing with it.

## Back, and who has the keys

```blood
if g.menu_back() { g.quit() }
if !g.in_menu() { x += 200.0 * g.dt() }
```

- `menu_back` is Escape, B, or the Back button of a phone. In a text field it only ends the writing.
- One press does one thing. The press that opens a menu does not close it again, and it does not close the menu below.
- `in_menu` is `true` while a menu has the keys. Do not move the player then.
- `Panel { aside: true }` makes a menu beside a game that goes on. It takes no keys, only the mouse and fingers.
- `g.hand()` tells what the player used last, for the right help text.
- The controls of `touch_pad` go away while a menu is open.

## The look

```blood
g.menu_style(b2d.Style { accent: b2d.hex(0x7AD1C2), round: 4.0, card: b2d.hex(0x10231F) })
g.menu_sounds(b2d.MenuSounds { press: .Some(jump), step: .Some(drops) })
```

Do this one time, before the loop. `Style` has the colours, the font, the sizes and the corners. It can also have your own images: `card_image`, `button_image`, `button_hot_image` and `cell_image`. Each one is a `Patch`: an image with nine parts. The corners keep their size, and the middle fills the rest.

```blood
let wood = b2d.Patch { image: ship, edge: 5.0 }
g.menu_style(b2d.Style { button_image: .Some(wood) })
// You can also draw one yourself.
g.patch(wood, 20.0, 20.0, 300.0, 90.0)
```

`corners: .Cut` cuts two corners of each part straight, and gives switches and sliders sharp forms. `tab_line: true` shows the chosen page of `tabs` with a line under it, in the font of titles. Each page then starts at its main button, or at its first part.

```blood
let letters = g.load_font("art/title.ttf", 30.0)?
g.menu_style(b2d.Style { corners: .Cut, round: 9.0, tab_line: true, title_font: .Some(letters) })
```

`motion: false` stops all movement in menus. Some players need that.

## Sounds of your own

`menu_sounds` has four sounds. For more, ask `g.menu_did()` after your menus. It tells what the player did in this frame, so that each thing can have its own sound.

```blood
let did = g.menu_did()
if did.main { g.play(jump) }
if did.on || did.off { g.play(drops) }
if did.slide { g.play_with(drops, b2d.Play { pitch: 0.8 + did.at * 0.4 }) }
```

- `step` is a new part under the mouse or the focus, and `press` is any press. `main` is a press on a main button.
- `on`, `off`, `change`, `slide` and `page` are for switches, choices, sliders and `tabs`. `at` is the place of the slider, from 0 to 1.
- `back` is Escape or B, `key` is a letter in a text field, and `refused` is a press on a button that is off.

`g.is_hot()` tells if the mouse or the focus is on the part before this call. Use it to explain that part in another place.

## What it costs

500 parts, all in sight with their texts, take 0.06 ms for each frame, and no memory. A part that is at rest keeps its quads — even while scrolling or sliding across the screen, b2d shifts those cached quads instead of building them again. `blood run bench.menu.main --release` measures it.

## Good to know

- The title is also the name of a menu. Two menus with different titles remember their own focus.
- The place and the label together tell two parts apart. A label can change at any time.
- `begin_menu` draws over the game, so call it last. It ends a `clip` and a `shader`.
- When activating a `field` or `text_area` with a gamepad, b2d opens a built-in on-screen keyboard (D-pad/stick to move, A to type, X backspace, Y space, LB shift, RB symbols, Start done, B cancel). On a phone the system shows its own.
- Additional widgets available inside any menu: `g.dropdown(label, options, mut chosen)` (collapsible list), `g.color_picker(label, mut color)` (swatch + expandable RGBA sliders), `g.tooltip(text)` (hover/focus tooltip for the immediately preceding widget), `g.confirm(title, message, ok, cancel)` (modal confirmation dialog returning `1`/`-1`/`0`), and `g.rich_log(lines, height)` (scrollable multi-colored combat/chat log).
