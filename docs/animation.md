# Animation

## Sprites and clips

A `Sheet` is an image with many pictures, and the clips in it. A `Sprite` plays them. Many sprites share one sheet.

```blood
let hero_sheet = b2d.Sheet.new(sheet, 16.0, 16.0)
let walk = hero_sheet.add("walk", 0, 3, 0.1, .Always)
let jump = hero_sheet.add("jump", 4, 7, 0.08, .Once)
let hero = hero_sheet.sprite(walk)

while g.next() {
    hero.play(hero_sheet, if g.down(.Space) { jump } else { walk })
    hero.mirror = g.down(.Left)
    let _ = hero.step(hero_sheet, g.dt())
    g.sprite(hero_sheet, hero, 100.0, 100.0)
}
```

- `add` takes the first and the last picture, the seconds for each one, and what comes at the end: `.Always`, `.Once` or `.BackAndForth`. `add_list` takes any order of pictures.
- `play` does nothing while the clip plays already, so call it in each frame. `start` begins again.
- `set_time` gives one picture its own time.
- `hero.speed` makes a clip quicker or slower. `hero.done` tells that a clip came to its end.
- The place that you draw at is the middle of the picture. `sheet.anchored(0.5, 1.0)` makes it the feet.
- To turn or scale a sprite, take its picture: `g.place(hero.picture(sheet), b2d.Place { x, y, angle: 0.3 })`.

## Events

A step has a sound, and a sword hits at one picture. `mark` names such a moment and returns a bit. `step` returns the bits of all that happened.

```blood
let s = b2d.Sheet.new(sheet, 16.0, 16.0)
let walk = s.add("walk", 0, 3, 0.1, .Always)
let foot = s.mark(walk, 1, "foot")
let hero = s.sprite(walk)
if hero.step(s, g.dt()) & foot != 0 { g.play(jump) }
```

## Files of Aseprite

Export the sheet with its JSON data, as a list or as a hash. b2d loads both files:

```blood
let s = g.load_sheet("art/hero.json")?
let run = s.find("run") ?? s.add("all", 0, s.len() - 1, 0.1, .Always)
let foot = s.event("foot")
```

| In Aseprite | In b2d |
|---|---|
| A tag, with its direction and its number of repeats | A clip with this name |
| The time of a frame | The time of the picture |
| A slice with a pivot | The anchor |
| A slice | A rectangle: `hero.slice(s, "body")` |
| User data of a cel | An event with this name |

A file without tags has one clip with the name `all`. A trimmed sheet works too: the figure stays in its place.

## Movement

```blood
let door = b2d.Tween.new(0.0, 120.0, 0.6, .InOut)
let camera = b2d.Spring.new(0.0, 1.5, 1.0)
while g.next() {
    camera.goal = player_x
    x = door.step(g.dt())
    y = camera.step(g.dt())
}
```

| Name | Use it for |
|---|---|
| `Tween` | From one number to another in a time. `Ease` tells how it begins and ends. |
| `Spring` | A number that follows a goal which moves. `calm: 1.0` does not swing, `0.3` swings. |
| `toward(at, goal, step)` | The same speed all the way. |
| `follow(at, goal, half, dt)` | Quick when far, slow when near. It looks the same at 60 and at 144 frames in a second. |
| `turn_between(from, to)` | The short way between two angles. |

## What it costs

`Sprite` (24 bytes) and `Spring` (20 bytes) are small values you can keep in flat lists of tens of thousands. `Sprite.step` tracks its current frame and skips event scans while a clip stays on the same picture; `Spring.step` evaluates the exact damped harmonic solution directly without frame-rate drift. `blood run bench.sprite.main --release` measures 100,000 sprites and springs on your computer.
