# Physics

A world has bodies. They fall, hit each other and hang together. Distances are the same units as in drawing. For scenes in 3D, read [Physics in 3D](physics-3d.md).

```blood
let w = b2d.World.open(0.0, 900.0)
defer w.close()
let _ = w.add_ground([0.0, 600.0, 1280.0, 600.0], b2d.Solid {})
let box = w.add_box(300.0, 100.0, 40.0, 40.0, b2d.Solid { bounce: 0.3 })

while g.next() {
    w.step(g.dt())
    g.place(ship.centered(), w.place(box))
}
```

- `World.open` takes the gravity. 900 downwards is right for many games.
- `w.step(g.dt())` lets time pass. Call it one time in each frame.
- `w.place(box)` is the position and the angle. Give it to `g.place`.

b2d counts in steps of 1/60 second, on each computer. Between the steps it moves the picture smoothly.

## Bodies

| Function | Shape |
|---|---|
| `add_box` | A box. `x` and `y` are its middle. |
| `add_circle` | A ball. |
| `add_capsule` | A rounded pill shape (`radius`, `length`). |
| `add_parts` | One compound body from several `Part2` shapes (boxes, circles, capsules). |
| `add_polygon` | A shape with 3 to 8 corners and no dents. |
| `add_ground` | Lines from point to point. They never move. |

`b2d.Solid` tells what a body is like. Write only what you want to change:

```blood
let wall = b2d.Solid { motion: .Fixed }
let lift = b2d.Solid { motion: .Driven }
let hero = b2d.Solid { upright: true, friction: 0.2 }
let coin = b2d.Solid { motion: .Fixed, sensor: true }
let shot = b2d.Solid { bullet: true, density: 3.0 }
```

- `.Free` falls, `.Fixed` never moves, and `.Driven` moves only with the speed that you set.
- `upright` stops a body from turning.
- A `sensor` does not stop others, but it tells you who touches it.
- `bullet` is for small, quick things. They do not pass through walls.

## Move a body

```blood
w.set_speed(hero, 200.0, 0.0)
w.kick(hero, 0.0, -500.0)
w.push(hero, 0.0, -300.0)
```

- `kick` changes the speed one time. `kick_at` hits at a world point so off-center hits also spin the body. `blast` pushes all bodies in a circle outward.
- `push` is a force. Call it in each frame, for wind or a rocket.
- `move_to` puts a body in another place at once. `glide_to` moves a `.Driven` lift or door smoothly while carrying what stands on it.
- `tick` advances one exact 1/60 s step, and `places` reads interpolated transforms for many bodies in one call.

## Who hit whom

Ask after `step`:

```blood
for t in w.touches() {
    if t.a == hero || t.b == hero {
        if t.speed > 300.0 { g.play(jump) }
    }
}
```

`t.x` and `t.y` are the place. For a sensor, `t.a` is the sensor and `t.b` is the visitor. `w.parted()` reports pairs that stopped touching (or exited a sensor), and `w.touching(body)` returns all bodies currently touching or inside `body`.

It is safe to call `w.remove(body)` in this loop.

## Look around

A ray finds the first body on a line. Use it to know if the hero stands on something:

```blood
let (hx, hy) = (w.x(hero), w.y(hero))
let on_ground = w.ray(hx, hy + 21.0, hx, hy + 26.0) is .Some(_)
if on_ground && g.pressed(.Space) { w.kick(hero, 0.0, -500.0) }
```

`w.ray_with`, `w.rays`, `w.sweep` (circle cast), and `w.near` (circle overlap) take a `b2d.Seek2` to filter collision groups, skip a body, or include sensors. `w.find(x, y)` gives the body at a point, such as the mouse.

## Join bodies

```blood
w.join(a, b, .Rope)
w.join(a, b, .Spring { hertz: 2.0 })
let hinge = w.link(a, b, .Hinge { x: 300.0, y: 100.0, low: -1.0, high: 1.0 })
w.motor(hinge, 2.0, 50000.0)
if w.strain(hinge) > 20000.0 { w.unjoin(hinge) }
```

| Joint | What it does |
|---|---|
| `.Pin { x, y }` | The bodies turn around a point, as on a hinge. |
| `.Hinge { x, y, low, high }` | Like `.Pin`, with angle limits in radians. |
| `.Slide { x, y, ax, ay, low, high }` | Slides along `(ax, ay)`, with optional limits. |
| `.Wheel { x, y, ax, ay, hertz, damp }` | A suspended wheel sliding along `(ax, ay)` with a rotational motor. |
| `.Weld { x, y }` | They become one. |
| `.Rope` | They never get further apart than now. |
| `.Rod` | They keep the distance of now. |
| `.Spring { hertz }` | The same, but it swings. |

`w.link` returns a `Link2` handle for `motor`, `bend`, `strain`, and `unjoin`. When you remove a body, its joints go too.

## Groups

Give a body a group from 0 to 31. `hits` has one bit for each group that it hits:

```blood
let ghost = b2d.Solid { group: 2, hits: 1 << 0 }
```

This body hits only group 0. Both bodies must agree, or they pass through each other.

## Large worlds

5,000 boxes in a pile take about 2 ms in each step. `World.open_wide` uses more than one core:

```blood
let big = b2d.World.open_wide(0.0, 900.0, 2)
defer big.close()
```

## Platformer controller & debug visualizer

- **`Mover2`**: `let hero = w.add_mover(x, y, 28.0, 48.0, b2d.Mover2Setup {})` creates a 2D platformer character controller with coyote time, jump buffering, variable jump height, ground/wall/ceiling probes, and moving-platform velocity carry. Advance each tick with `hero.step(mut w, dt, move_x, jump_down, drop_through)`.
- **Debug draw**: `w.debug_draw(mut g)` renders every 2D collider (boxes, circles, capsules, polygons) with color-coded motion states (fixed, dynamic, kinematic, sensor).
