# Maps

b2d reads the maps of the editor Tiled, and draws them quickly.

```blood
let m = g.load_map("art/village.tmx")?
while g.next() {
    if m.back is .Some(c) { g.clear(c) }
    g.push()
    g.move_by(g.width() * 0.5 - player_x, g.height() * 0.5 - player_y)
    g.map(mut m)
    g.pop()
}
```

The transform in use is the camera: move, scale and turn it as you want. What is not on the screen costs nothing.

## What b2d reads

- `.tmx`, `.tmj` and `.json`, with tilesets in the map or in their own `.tsx`, `.tsj` and `.json` files.
- Layers of tiles as CSV, Base64 or tags, plain or with zlib, gzip or zstd. Maps with an end and without one.
- Tiles that are turned, mirrored or animated. Tilesets from one image with a border and spaces, or with an image for each tile.
- Layers with objects, layers with an image, groups, colours, offsets and parallax.
- Properties of the map, of layers, of tiles and of objects.
- Maps with square cells, diamonds, staggered grids, and hexagonal grids. Also imports Tiled object templates (`.tx` and `.tj`).

A file that b2d cannot use gives `Error.BadMap`, with the reason.

## Draw between the layers

```blood
let m = g.load_map("art/village.tmx")?
let roofs = m.layer("roofs") ?? m.layers.len()
for i in 0..m.layers.len() {
    if i == roofs { g.image(ship, player_x, player_y) }
    g.map_layer(mut m, i)
}
if roofs < m.layers.len() { m.layers[roofs].color.a = 0.4 }
```

A layer has `visible`, `color`, `x` and `y`. Change them at any time.

## Objects and facts

An object in the editor becomes a `MapObject`: its name, its kind (the class), its place and its size. Its place is always its top left. What somebody wrote in the properties is in `facts`.

```blood
let m = g.load_map("art/village.tmx")?
if m.object("start") is .Some(i) {
    player_x = m.objects[i].x
    player_y = m.objects[i].y
}
for i in m.objects_of("door") {
    let to = m.objects[i].facts.text("to") ?? "cave"
    let price = m.objects[i].facts.number("price") ?? 0.0
    let locked = m.objects[i].facts.flag("locked")
}
```

`outline` tells what an object is: a box, a point, a line with `points`, a text, or a picture. b2d draws the objects with a picture. If one only marks a place, set its `visible` to `false`.

## Walls

A tile is solid in three cases:

- It has the property `solid`.
- Its layer has the property `solid`.
- Somebody gave it a shape in the collision editor that fills it.

Layers that are not visible count too, so you can paint the walls on a hidden layer.

```blood
let m = g.load_map("art/village.tmx")?
let (cx, cy) = m.cell_at(player_x, player_y)
if m.is_solid(cx, cy + 1) { score += 1 }

let world = b2d.World.open(0.0, 900.0)
defer world.close()
let walls = m.add_to(mut world, b2d.Solid { friction: 0.8 })
```

`add_to` joins the solid cells to few large boxes. Tiles with a smaller shape, such as a slope, keep this shape. `boxes` returns only the boxes, for a game without physics.

## Change and make maps

`tile` and `set_tile` read and change a cell. The number has the tile, and `TILE_MIRROR`, `TILE_FLIP` and `TILE_TURN` tell how it is turned.

A game can also make a map itself:

```blood
let m = b2d.TileMap.new(100, 40, 16.0, 16.0)
let first = m.add_tiles(mut g, b2d.read_pixels("tiles.png")?, 16, 16)
let ground = m.add_layer("ground")
for x in 0..100i32 { m.set_tile(ground, x, 39, first + 2) }
m.set_solid(first + 2, true)
```

## What it costs

A map of 1000 by 1000 cells with three layers, in a window of 1920 by 1080:

| | Time |
|---|---|
| Draw it, while the camera stands | 0.009 ms |
| Draw it, while the camera moves | 0.017 ms |
| Prepare a new block of 64 by 64 cells, one time | about 0.3 ms |
| Draw it so small that all of it is in the picture | 0.44 ms |
| Find the walls, and join 495,000 solid cells to 16,000 boxes | 11 ms |

The graphics card keeps the tiles in blocks of 64 by 64 cells. `set_tile` only marks the single block that changed, so change as many cells as you want in a frame, but not cells in many blocks. `find_walls` and `boxes` scan 64 cells at a time using bitmasks. Animated tiles are drawn one by one. `blood run bench.map.main --release` measures it.
