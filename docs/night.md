# Light and dark

A `Night` lays the dark over a scene. Lamps cut light into it, and walls throw soft shadows.

```blood
let night = g.make_night(b2d.hex(0x141A33))?
night.add_box(300.0, 120.0, 40.0, 260.0)
night.add_wall(500.0, 80.0, 700.0, 80.0)
while g.next() {
    g.image(ship, 200.0, 200.0)
    let m = g.mouse()
    night.add(b2d.Torch { x: m.x, y: m.y, reach: 300.0, flicker: 0.2 })
    g.night(mut night)
    g.text("What is drawn after the night is not dark", 20.0, 20.0)
}
```

The colour of `make_night` is the light that is everywhere. Black is a cave, a dark blue is a night with a moon, and white is a day. Change `night.dark` at any time, for a sun that goes down.

The transform in use is the camera. Call `g.night` before you go back to the units of the screen with `g.pop()`.

## Lamps

Add each lamp in each frame. A `Torch` has these parts, and you only write the ones that you need:

| Part | Meaning |
|---|---|
| `x`, `y`, `reach` | Its place, and how far its light goes |
| `color`, `power` | More than 1 makes the scene brighter than its own colours |
| `size` | How large the flame is. A larger one throws softer shadows |
| `angle`, `wide` | A lamp that shines only to one side: its direction, and how wide it is |
| `flicker` | From 0 to 1. A fire has 0.3 |
| `shadows` | `false` for small lights that no wall has to stop, such as sparks |

## Walls

`add_box`, `add_boxes` and `add_wall` are for walls that stay. Add them one time. For a map, give it the boxes of the solid tiles:

```blood
let m = g.load_map("art/village.tmx")?
let night = g.make_night(b2d.hex(0x101018))?
night.add_boxes(m.boxes())
```

`box_now` and `wall_now` are for this frame only: a door that opens, a crate, or a figure that throws a shadow.

Light goes `night.deep` units into a box, so that you see its sides. A lamp inside of a box gives no light outside, so put a lamp in front of its wall.

## More

- `night.haze` puts some of the light into the air, as in dust or fog. 0.1 is a little.
- `night.detail` is the size of the picture of the light, against the window. 0.5 is the usual value. A small chip is quicker with 0.33.
- What glows on its own, such as eyes, windows or shots, is drawn after `g.night`. Use `g.blend(.Add)` for it.

## What it costs

100 lamps with a reach from 150 to 350, and 500 boxes, in a window of 1920 by 1080:

| | Processor | The whole frame, with the graphics card |
|---|---|---|
| All lamps stand | 0.04 ms | 0.27 ms |
| All lamps move | 1.8 ms | 2.2 ms |
| All lamps stand, `detail` 0.33 | 0.04 ms | 0.18 ms |
| All lamps stand, `detail` 1 | 0.04 ms | 0.71 ms |

b2d keeps for each lamp how far it sees, and finds it again only when the lamp moves or a wall near it changes. So a lamp that moves costs about 0.02 ms on the processor. `blood run bench.night.main --release` measures it.
