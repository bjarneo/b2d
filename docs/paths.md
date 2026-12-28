# Find ways

A figure needs a way around the walls. b2d finds ways on a flat grid and in a world of blocks, for one figure or for hundreds.

## On a flat grid

```blood
let p = b2d.Paths.new(100, 60)
p.set(5, 7, 0)
p.set(6, 7, 4)
for (x, y) in p.find(0, 0, 40, 30) { score += 1 }
```

`set` tells what a cell costs. 0 is a wall, 1 is usual ground, and 4 is ground on which a figure is four times as slow. A place with danger can cost more too: then figures only go there when the other way is long.

`find` gives the cells where the figure turns, from the start to the goal. Between two of them it can go straight. The list is empty when there is no way.

The way goes from the middle of a cell to the middle of the next one. A figure that stands beside the middle of its cell can hang on a corner when it goes to the second point at once. Let it go to the first point, the middle of its own cell, when something solid is near.

- `across` is `true`: a figure goes in 8 directions, but never cuts the corner of a wall. Set it to `false` for 4 directions.
- `room` is the space that a figure needs on each side of its middle, in cells. The usual value is 0.3.
- `joined` tells quickly whether there is any way.
- `nearest` gives the cell that a figure can reach, if the goal itself is a wall.
- `sees` tells whether a figure can go straight.

The walls of a map from the editor Tiled:

```blood
let m = g.load_map("art/village.tmx")?
let p = m.paths()
let (cx, cy) = m.cell_at(player_x, player_y)
let way = p.find(0, 0, cx, cy)
if way.len() > 1 {
    let (x, y) = m.place_of(way[1].0, way[1].1)
}
```

## Many figures with one goal

Do not find a way for each figure when all of them want the same thing. A `Flow` holds the way from everywhere, and each figure only looks at its own cell.

```blood
let p = b2d.Paths.new(100, 60)
let flow = b2d.Flow.new()
flow.aim(p, [(50, 30)])
let (dx, dy) = flow.steer(player_x / 16.0, player_y / 16.0)
player_x += dx * 80.0 * g.dt()
player_y += dy * 80.0 * g.dt()
```

Give more than one goal, and each figure goes to the nearest one. `far` tells how far it is, so a figure can begin to fight when it is near. Go away from the goal by looking for a cell with a larger `far`.

For a large grid, do the work in small parts. The figures follow the old ways until the new ones are complete:

```blood
let p = b2d.Paths.new(512, 512)
let flow = b2d.Flow.new()
flow.begin(p, [(50, 30)])
while g.next() {
    if flow.work(p, 20000) { flow.begin(p, [(50, 30)]) }
}
```

## In a world of blocks

`Blocks` knows which blocks are solid. `x` and `z` lie flat, and `y` goes up. A figure stands on a block, climbs one block, falls three, and needs air for its head. `Legs` changes this.

```blood
let b = b2d.Blocks.new(128, 64, 128, b2d.Legs { high: 2, climb: 1, fall: 3 })
b.fill({ (x: u32, y: u32, z: u32) -> bool => y < 20 })
b.set(5, 20, 7, true)
for (x, y, z) in b.find((0, 20, 0), (90, 20, 100), 5000) { score += 1 }
```

- The start and the goal can be in the air: b2d takes the ground under them.
- The last number is how many places `find` looks at before it gives up. So a goal that nobody can reach does not cost much time. 0 has no limit.
- The way has each place where a figure turns, climbs or falls. On flat ground it is straight.
- `set` is quick. Call it each time a block comes or goes.
- `set_column` takes a column as bits, 64 blocks in each number. It is the quickest way to take over a world.
- Leave some air at the top of the world.

Many figures with one goal use a `BlockFlow`:

```blood
let b = b2d.Blocks.new(128, 64, 128, b2d.Legs {})
b.fill({ (x: u32, y: u32, z: u32) -> bool => y < 20 })
let flow = b2d.BlockFlow.new()
flow.aim(mut b, [(64, 20, 64)])
if flow.next(3, 20, 5) is .Some((x, y, z)) { score += 1 }
```

It has `begin` and `work` too.

## In any 3D level (`NavMesh`)

For hills, ramps, stairs, bridges, or Blender levels (not only block grids), build a `NavMesh` from any `Shape3` or `Heights`:

```blood
let level = b2d.Shape3.plane(40.0, 40.0, 4)
let nav = b2d.NavMesh.from_shape(level, b2d.NavBuild { max_slope: 0.78, step_height: 0.5 })
for p in nav.find(b2d.v3(-10.0, 0.0, -10.0), b2d.v3(10.0, 0.0, 10.0)) { score += 1 }
```

- `NavMesh.from_heights(hills, b2d.NavBuild {})` builds directly from terrain heights in O(W×D).
- `find` (and `find_to`, which reuses a `Vec<V3>`) fast-paths clear line of sight, then runs portal-midpoint A* over walkable triangles and string-pulls smooth 3D waypoints with the funnel algorithm.
- `joined`, `nearest`, `ray` and `debug_shape` check reachability, snap points, raycast navmesh edges, and visualize the walkable surface.

## What it costs

A flat grid of 512 by 512 cells, where a third of the cells are walls:

| | Time |
|---|---|
| A way over 30 cells | 0.010 ms |
| A way over 100 cells | 0.13 ms |
| A way over 500 cells | 2.0 ms |
| A `Flow` for all cells | 6.2 ms |
| 1000 figures follow it, for each frame | 0.008 ms |
| The first `find` after a wall came or went | 2.3 ms more |

A world of 512 by 64 by 512 blocks with hills and trees:

| | Time |
|---|---|
| A way over 30 blocks, after a block changed | 0.044 ms |
| A way over 100 blocks | 0.44 ms |
| A way over 500 blocks | 9.3 ms |
| A `BlockFlow` for the whole world | 35 ms, or 0.7 ms in each of 51 frames |
| 1000 figures ask for the next place | 0.044 ms |

`blood run bench.path.main --release` measures it. These are the middle values of 200 ways. When every open cell of a `Paths` grid has cost `1`, b2d automatically uses Jump Point Search over 64-bit wall bitboards, making open rooms and corridors much faster than weighted terrain. For a goal that is very far away, first go to a place between.

For 3D sloped levels and heightfields, `b2d.NavMesh` (`from_shape`, `from_heights`) also supports dynamic runtime obstacles (`nav.add_obstacle(center, radius)`, `nav.add_box_obstacle(box)`, `nav.remove_obstacle(id)`, `nav.clear_obstacles()`) and wireframe visualization (`nav.debug_draw(mut g, 0.05)`).
