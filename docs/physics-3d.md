# Physics in 3D

A world in 3D has bodies that fall, hit each other and hang together. People walk in it, and cars drive in it. It works as [physics in 2D](physics.md) does, but distances are metres, masses are kilograms, and y goes up.

```blood
let w = b2d.World3.open(b2d.v3(0.0, -9.81, 0.0))
defer w.close()
let _ = w.add_box(b2d.v3(0.0, -0.5, 0.0), b2d.v3(50.0, 1.0, 50.0), b2d.Solid3 { motion: .Fixed })
let box = w.add_box(b2d.v3(0.0, 5.0, 0.0), b2d.v3(1.0, 1.0, 1.0), b2d.Solid3 {})
let cube = g.make_mesh(b2d.Shape3.box(1.0, 1.0, 1.0), b2d.Look {})

while g.next() {
    w.step(g.dt())
    g.begin_3d(b2d.Camera3 {})
    g.mesh(cube, w.place(box))
    g.end_3d()
}
```

- `World3.open` takes the gravity. 9.81 is the earth. Many games feel better with 14 to 20.
- `w.step(g.dt())` lets time pass. Call it one time in each frame. b2d counts in steps of 1/60 second, and `place` is smooth between them.
- `w.place(box)` goes directly into `g.mesh`.

[wreck3d](../examples/wreck3d/src/main.blood) is a game with all of it: a truck, towers that fall, barrels that blow up, and dolls that walk and tumble.

## Bodies

| Function | Shape |
|---|---|
| `add_box`, `add_ball`, `add_capsule`, `add_cylinder` | One simple form. The place is its middle. |
| `add_parts` | One body from many forms, such as a table. |
| `add_hull` | A skin that is pulled tight around points. `shape.corners()` gives the points of a shape. |
| `add_mesh` | All triangles of a shape, for buildings and rocks that stay. |
| `add_ground` | [Ground from heights](3d.md), exactly where `make_ground` shows it, with its holes. |
| `add_blocks` | A world of cubes that a player digs and builds. |
| `add_walker` | Somebody who walks. |

`b2d.Solid3` tells what a body is like. Write only what you want to change:

```blood
let ice = b2d.Solid3 { motion: .Fixed, friction: 0.03 }
let lift = b2d.Solid3 { motion: .Driven }
let crate = b2d.Solid3 { mass: 40.0, bounce: 0.1 }
let coin = b2d.Solid3 { motion: .Fixed, sensor: true }
let belt = b2d.Solid3 { motion: .Fixed, belt: b2d.v3(2.0, 0.0, 0.0) }
```

- `.Free` falls, `.Fixed` never moves, and `.Driven` moves only as you say. For lifts and doors use `w.glide_to(lift, at, turn, seconds)`: it takes along what stands on it.
- The `density` decides the mass, unless you give a `mass`.
- A `sensor` does not stop others, but it tells you who is in it.
- Nothing passes through ground and walls, also when it is quick. `bullet` is for quick things that must also not pass through moving bodies.

Good sizes are 0.05 to 50 metres. When a heavy body stands on a light one, keep it below 30 times as heavy.

## Many bodies

`places` fills a list that you keep, in one call. Then one call draws them all:

```blood
let bodies: Vec<b2d.Body3> = []
let places: Vec<b2d.Place3> = []
for i in 0..500u32 {
    bodies.push(w.add_box(b2d.v3(0.0, 1.0 + i.to_f32(), 0.0), b2d.v3(1.0, 0.5, 1.0), b2d.Solid3 {}))
    places.push(b2d.Place3 { stretch: b2d.v3(1.0, 0.5, 1.0) })
}
let cube = g.make_mesh(b2d.Shape3.box(1.0, 1.0, 1.0), b2d.Look {})

while g.next() {
    w.step(g.dt())
    w.places(bodies, mut places)
    g.begin_3d(b2d.Camera3 {})
    g.meshes(cube, places)
    g.end_3d()
}
```

`places` changes only the place and the turn. The size, the stretch and the colour stay as you set them.

A body that lies still sleeps and costs almost nothing. It wakes when something touches it.

`World3.open_wide(gravity, 4)` uses four cores. It helps when hundreds of bodies move: see the numbers [below](#how-quick-it-is). Take fewer cores than the computer has. With all of them, a step sometimes waits for another program: in our tests, one step in some hundreds then took 21 ms.

## Move a body

```blood
w.set_speed(a, b2d.v3(0.0, 0.0, 12.0))
w.kick(a, b2d.v3(0.0, 5.0, 0.0))
w.kick_at(a, b2d.v3(0.0, 1.0, 0.0), b2d.v3(3.0, 0.0, 0.0))
w.push(a, b2d.v3(0.0, 9.81, 0.0))
w.blast(b2d.v3(0.0, 0.0, 0.0), 8.0, 20.0, b2d.Seek3 {})
```

- `kick` changes the speed one time. `kick_at` does it at a point, so that the body also turns.
- `push` works like gravity for one step: call it before each step, for wind and rockets.
- `blast` is an explosion: everything in a ball flies away from its middle.
- `move_to` puts a body in another place at once.

## Who hit whom

Ask after `step`:

```blood
for t in w.touches() {
    if t.speed > 5.0 { g.play(jump) }
}
```

`t.at` is the place, and `t.speed` tells how hard it was. `w.touching(body)` gives all bodies that touch it now, or that are in a sensor. `w.parted()` tells who no longer touches whom.

You can add and remove bodies in this loop.

## Look around

```blood
let eye = b2d.v3(0.0, 1.7, 0.0)
if w.ray(eye, eye.add(b2d.v3(0.0, 0.0, 100.0)), b2d.Seek3 { skip: hero }) is .Some(s) {
    w.kick_at(s.body, s.at, b2d.v3(0.0, 0.0, 4.0))
}
let near = w.near(eye, 5.0, b2d.Seek3 {})
```

| Function | What it tells |
|---|---|
| `ray` | What a line meets first: the body, the point, the direction of the surface and how far it is. |
| `rays` | The same for many lines at once, on all cores. |
| `sweep` | What a ball or another form meets on its way. Use it for the camera, so that no wall gets in between. |
| `near`, `inside` | All bodies in a ball or in another form. |
| `find` | The body at a point. |

`Seek3` says who counts: a bit for each group, one body that does not count, and whether sensors count.

To shoot at what the mouse shows, ask `g.ray(camera, x, y)` for the line.

## People who walk

A walker is made for players and foes. It climbs steps, slides along walls, stands still on slopes, rides on lifts, and pushes light things away:

```blood
let p = w.add_walker(b2d.v3(0.0, 0.0, 0.0), b2d.Walker { height: 1.8, radius: 0.35 })
while g.next() {
    let (x, z) = g.stick(0, .Left)
    w.walk(p, b2d.v3(x, 0.0, z).mul(5.0))
    if g.pressed(.Space) { w.jump(p, 1.2) }
    w.step(g.dt())
    let feet = w.at(p)
    let on_ground = w.stands(p)
}
```

- `walk` sets the speed that it wants, until you give another one.
- `jump` takes the height in metres, and says whether the walker could jump.
- `w.at(p)` is the point between the feet. A walker does not turn by itself: use `face`.
- `resize` lets it duck. When there is a ceiling above it, it stays small, and the answer is no.
- `fly` is for swimming, ladders and ghosts: no gravity, and `walk` goes up and down too.
- `kick` throws it, for a blast or a hit.
- `floor` tells on what it stands.

A walker is a body, so rays hit it, sensors feel it, and `remove` takes it away.

For a game over a network, `walker_state` and `set_walker_state` go back to a moment, and `tick_walker` goes on from there with this walker alone.

## A world of blocks

```blood
let land = w.add_blocks(b2d.v3(0.0, 0.0, 0.0), 1.0, b2d.Solid3 { motion: .Fixed })
for x in 0..32i32 { for z in 0..32i32 { let _ = w.set_block(land, x, 0, z, true) } }
if w.ray(b2d.v3(5.5, 9.0, 5.5), b2d.v3(5.5, 0.0, 5.5), b2d.Seek3 {}) is .Some(s) {
    let (x, y, z) = w.block_of(s)
    let _ = w.set_block(land, x, y, z, false)
}
```

- `block_of` is the block that a ray met: the one to dig. `block_before` is the free place in front of it: the one to build in.
- `set_piece` sets 16 by 16 by 16 blocks at once. Use it to load a world.
- What stood on a block falls when you take the block away.
- Bodies slide over the edges between blocks as if the ground was one piece.

## Joints

```blood
let door = w.join(a, b, .Hinge { at: b2d.v3(1.0, 0.0, 0.0), axis: b2d.v3(0.0, 1.0, 0.0), low: 0.0, high: 1.6, stiff: 0.0 })
w.motor(door, 1.0, 200.0)
if w.strain(door) > 5000.0 { w.unjoin(door) }
```

| Joint | What it does |
|---|---|
| `.Weld` | They become one. |
| `.Ball` | They turn around a point: a shoulder, with a limit for each way. |
| `.Hinge` | They turn around a line: a door, a knee, a wheel. |
| `.Slide` | They slide along a line. |
| `.Rope`, `.Rod`, `.Spring` | Their middles stay at most so far, exactly so far, or about so far apart. |

`motor` drives a hinge or a slide. `bend` tells how far it is, and `strain` how hard it is pulled.

A figure that falls is ten bodies on such joints. `Doll.fall` in [wreck3d](../examples/wreck3d/src/main.blood) shows how to make one.

## Cars

A car is a `.Free` body with wheels. Its front is where z goes:

```blood
let car = w.add_box(b2d.v3(0.0, 1.2, 0.0), b2d.v3(1.8, 0.7, 4.0), b2d.Solid3 { mass: 1200.0 })
for x in [-0.8f32, 0.8] { for z in [-1.3f32, 1.3] {
    let _ = w.add_wheel(car, b2d.Wheel3 { at: b2d.v3(x, -0.2, z), motor: 2.0, steer: if z > 0.0 { 0.5 } else { 0.0 } })
} }
w.drive(car, b2d.Drive { gas: 1.0, steer: 0.3 })
```

`w.wheel(car, i)` is the place of a wheel for `g.mesh`, with its spring and its steering. `w.pace(car)` is its speed ahead. Less `side` in `Wheel3` lets the car drift, and `hand` is the hand brake.

## Groups

Give a body a group from 0 to 31. `hits` has one bit for each group that it hits. Both bodies must agree, or they pass through each other:

```blood
let ghost = b2d.Solid3 { group: 2, hits: 1 << 0 }
```

## The same each time

The same calls give exactly the same numbers in each run, and with each number of cores. In our tests, x86-64 and 64-bit ARM also gave the same numbers, bit for bit, with the same compiler. We do not promise that for other compilers. So a network game still needs a server that has the last word.

Use `tick` in place of `step` when the count of steps must be exact.

## Ragdolls, ropes, cloth & debug draw

- **3D Ragdolls (`b2d.Ragdoll`)**: `b2d.Ragdoll.from_model(mut w, model, stance, place, b2d.RagdollSetup {})` binds a skeleton's bones to capsule rigid bodies connected by ball joints. Call `rag.kick(mut w, impulse)` and blend physics back into animation with `rag.apply(w, model, place, mut stance, weight)`.
- **Ropes & Cloth (`b2d.Rope`, `b2d.Cloth`)**: Verlet position-based soft bodies for chains, cables, capes, banners, and flags. Advance with `step(dt, gravity, wind, floor_y, iters)`, collide against spheres with `push_sphere`, and generate 3D meshes with `shape(color)`.
- **Debug visualizer**: `w.debug_draw(mut g, 0.02)` draws wireframe 3D collider shapes inside `begin_3d`/`end_3d`.

## How quick it is

In milliseconds for one step of 1/60 second, on a Ryzen 5 2600X from 2018:

| World | 1 core | 4 cores |
|---|---|---|
| A pyramid of 820 boxes that never sleeps | 0.98 | 0.38 |
| 5,000 boxes fall on a pile | 4.33 | 2.03 |
| 10,000 bodies lie still and 1,000 balls jump between them | 0.47 | 0.32 |
| 96 walkers on ground | 0.23 | 0.12 |
| 96 walkers on blocks | 0.07 | 0.05 |
| 10,000 long rays over ground | 2.87 | 0.81 |
| 10,000 long rays over blocks | 16.68 | 4.84 |

The first three and the walkers are the middle one of 240 to 600 steps. Long rays over block worlds march chunk by chunk in front-to-back order, skipping empty and all-solid 4×4×4 sub-cubes in one step, and `w.places` updates thousands of body transforms in a few microseconds.

A game that uses physics in 3D becomes 1.4 MB larger. Other games stay as small as before.

To measure your computer, run `blood run bench.solid3.main --release`.

## Limits

- A `.Free` body cannot be a mesh. Use `add_hull` or `add_parts`.
- A mesh and ground have a front only. What comes from behind passes through.
- A cylinder has 16 sides, so it rolls a little less smoothly than a ball.
- Bodies stop at 400 metres a second, and at 50 kilometres from the point (0, 0, 0). Shoot quicker bullets with `ray`.
- Zero sizes and numbers that are none do no harm: you get a body for which `has` says no, or the call does nothing.
