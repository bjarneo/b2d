# Make it fast

b2d is fast without your help. Read this page if the game has thousands of things, or if a frame takes too long.

## Measure first

```blood
let s = g.stats()
g.text("${g.fps().to_u32()} fps, ${s.quads} quads, ${s.draws} draws", 20.0, 20.0)
```

- `quads` is the number of images, letters and shapes in the last frame.
- `draws` is the number of orders to the graphics card. A small number is good.
- `work` is the time in milliseconds that your code and b2d needed for the last frame. At 60 frames in a second, a frame has 16.7.
- `took` is the time from one picture to the next one, with the wait for the display.

Always measure with `blood run --release`. A normal `blood run` is much slower.

## Draw many things at once

One call for each thing is fine for some thousands of things. For more, tell b2d about all of them at once.

| You have | Use | A frame with 200,000 of them |
|---|---|---|
| Things that all move: a crowd, bullets, birds | [`many`](drawing.md#many-at-once) | 0.7 ms |
| Things that stay as they are: ground, walls, stars | [a layer](drawing.md#layers) | 0.05 ms |
| Fire, smoke, sparks, rain | [`Particles`](tools.md#particles) | 0.3 ms |
| Anything else | one call for each | 2 to 3 ms |

These numbers include the graphics card. The computer has a Ryzen 5 2600X from 2018 and an RTX 2080 SUPER.

With them, one million things fit in 3 ms. `blood run bench.million.main --release` shows that scene: 600,000 fish that each swim, 300,000 sparks and 129,600 tiles.

## What costs time

b2d collects quads and draws up to 16,384 with one order. These things end a batch and start a new order:

| Change | Ends the batch |
|---|---|
| Colour, line width, font, `push`, `turn`, `camera` | No |
| Another image | No, until a frame has more than 16 |
| `.Alpha` and `.Add` | No |
| `.Multiply`, `.Screen`, `.Replace`, `.Inside` | Yes |
| `clip`, `begin_canvas`, `shader` | Yes |
| `many`, `layer`, `particles` | Yes, each call is one batch or a few |

So:

- **Draw things with the same shader or clip together.** Do not change it for each thing.
- **Put small images on one sheet.** This matters only if you use more than 16 images.
- **Keep a still background in a layer.** A layer stays sharp in every zoom, and b2d skips the parts that are not on the screen. A canvas is better if the background has many images on top of each other.
- **Do not make a call to `many` for each thing.** Put all things with the same sheet in one list.

## Cheap things

- A circle costs the same as a box, in each size. It has no triangles.
- A letter costs the same as an image when the text appeared in an earlier frame — even when the text scrolls or moves across the screen, because b2d shifts the cached quads instead of re-shaping it.
- Menu parts at rest (buttons, switches, sliders, choices and cells) keep their quads the same way, so scrolling a menu or drawing repeated labels allocates no memory.
- The camera, and a turned or scaled image, cost no more than a straight one: the graphics card turns it.
- An `Image`, a `Font`, a `Sound`, a `Body`, a `Sprite` and a `Spring` are small values. Copy them freely.

## Load before the loop

`load_image`, `load_sound`, `load_font`, `make_canvas` and `make_shader` are slow. Never call them in each frame.

A game with levels loads images between them. Give the images of the old level back with `free_image` first. An image needs four bytes for each pixel, and a third more for its smaller copies.

## Fill rate

The graphics card must colour each pixel of each thing. Many large, transparent images on top of each other are slow on a small graphics card. Make them smaller, or use fewer.

## Small graphics chips

On a handheld, the graphics chip is often the limit, and not the processor. These things help there:

- Draw boxes on whole pixels. b2d draws such a box as an image, in a quarter of the time.
- Keep batches of images free from triangles and from parts of circles. b2d uses a shorter program for such a batch.
- Write `raw_pixel` in a shader in place of `pixel`. [Shaders](drawing.md#a-shader-for-a-small-graphics-chip) shows how.
- Draw an expensive picture into a small canvas, and draw it again only in every second frame.
- Open music with [`prepare_music`](sound.md) before it must start.

## Scenes in 3D

`g.stats()` has `triangles` and `draws_3d` of all scenes in the last frame, with the shadow map.

This is the time for one scene at 1920x1080 with OpenGL 4.5, on a Ryzen 5 2600X with an RTX 2080 SUPER. "Whole frame" has the graphics card too.

| Scene | Triangles | Draws | Processor | Whole frame |
|---|---|---|---|---|
| 1,000 copies that move: `g.meshes` | 21,120 | 1 | 0.021 ms | 0.042 ms |
| 50,000 copies that move | 477,648 | 1 | 0.38 ms | 0.41 ms |
| 200,000 trees that stay: `g.copies` | 444,260 | 2 | 0.09 ms | 0.28 ms |
| 20,000 pictures that look at the camera: `g.sprites` | 33,472 | 1 | 0.17 ms | 0.18 ms |
| 3,000 things, each with a mesh of its own | 29,316 | 2 | 0.25 ms | 0.27 ms |
| 100 figures with bones that move | 285,800 | 6 | 0.06 ms | 0.08 ms |
| Ground with 2 million triangles | 142,848 | 3 | 0.02 ms | 0.05 ms |
| All of a game: 500 things, 2,000 stones, trees, figures, sparks, ground, sky, snow and soft shadows | 1,244,601 | 30 | 0.39 ms | 0.44 ms |

OpenGL ES 3.1 needs about the same time. The number of triangles is less than all copies have, because b2d skips copies outside the picture.

This is what the extras cost, for a town with 2,000 houses on the same computer. A scene pays only for what it uses.

| The town | Processor | Whole frame |
|---|---|---|
| Without extras | 0.03 ms | 0.11 ms |
| Shadows near the camera | 0.07 ms | 0.19 ms |
| Shadows up to 300 units away | 0.12 ms | 0.30 ms |
| 4 simple lamps | 0.03 ms | 0.10 ms |
| 100 lamps | 0.06 ms | 0.32 ms |
| 4 torches that throw shadows | 0.13 ms | 0.35 ms |
| 2 lamps that throw shadows to all sides | 0.23 ms | 0.49 ms |
| Shadows, and all houses with a real surface | 0.07 ms | 0.21 ms |
| Shadows and effects: smooth edges and tone | 0.09 ms | 0.28 ms |
| Shadows and all effects | 0.21 ms | 0.63 ms |
| Shadows, all effects and water | 0.24 ms | 0.76 ms |

These things keep a scene quick on a handheld:

- **Leave out `effects` and `water` at first.** They look at each pixel some more times. Add them when the rest is quick enough.

- **Make the scene smaller** with `Effects { size: 0.7, sharp: 0.4 }`. The graphics chip then colours half as many pixels, and texts stay sharp. Give the player this number in the settings.
- **Give the window `depth: true`.** Without it, b2d draws the scene into a canvas and copies it to the window.
- **Call `tidy`** on a large shape that the game makes. Models from files are tidy already.
- **Use few looks.** All meshes with the same image and the same kind of look are one draw, if the graphics chip can take a list of orders. Colours, glow and tints can be different.
- **Put colours into the corners** with `painted`. Ten parts with ten colours are then one mesh.
- **Use `g.far`** for trees and rocks. A tree that is 20 pixels high needs 50 triangles and not 500.
- **Set `Look { shadow: false }`** for ground and for far things. Each thing with a shadow is drawn two times.
- **Use a small shadow map.** On 640x480, a `size` of 1024 with a `reach` of 24 looks the same as a larger one.
- **Keep `fine` for a few things.** It works out the light for each pixel. `gloss` needs it.
- **Prefer `Solid` to `Holes`.** A chip that draws in tiles cannot skip hidden pixels early when a mesh has holes.
- **Keep `Clear` things small.** Large clouds of smoke near the camera colour the same pixels many times.

A headset needs more pictures in a second than a screen, and two for each of them. [Make it fast](vr.md#make-it-fast) tells what helps there.

b2d compiles a program when a scene uses a combination of looks for the first time. Draw one frame with everything before the game starts, so that this does not stop the game later.

## Other subsystems

- **Pathfinding.** Keep open cells at cost `1` when you do not need weighted terrain: `Paths` then switches to Jump Point Search automatically and skips open corridors 64 cells at a time. When many figures share a goal, use `Flow` or `BlockFlow`, and spread rebuilds across frames with `begin` and `work`. For sloped 3D levels (`NavMesh`), build terrain navmeshes directly with `NavMesh.from_heights`, and reuse a `Vec<V3>` across frames with `nav.find_to(mut out, start, goal)`.
- **Maps.** `set_tile` only rebuilds the 64×64 block containing the changed cell, so batch edits inside the same region when possible. `find_walls` and `boxes` scan 64 cells at a time.
- **2D shadows & polygons.** `Night` caches each lamp's shadow map and only recasts when the lamp moves or a wall within its reach changes. Lower `night.detail` to `0.33` on small graphics chips. Concave `polygon` calls up to 64 vertices triangulate on the stack with zero heap allocations.
- **2D & 3D physics.** Fetch transforms for many bodies in one call with `w.places`, cast batches of lines with `w.rays`, and load 3D block worlds with `w.set_piece`. For `World.open_wide` and `World3.open_wide`, pick fewer cores than the computer has.
- **Sound.** Call `echo_sound` once when loading a level, never inside the frame loop. For live underwater/room effects, use `audio_filter`, `audio_reverb`, or per-bus `bus_filter`. Open large music files ahead of time with `prepare_music`.
- **Multiplayer.** Reuse one `b2d.Message` with `clear()` instead of making a new one per frame. Send frequent position updates with `quick_all` below 1,100 bytes so they stay in a single packet. Enabling `Lan.encrypt` uses SIMD ChaCha20 + 128-bit Poly1305 AEAD (~880 MB/s single-core), adding only ~1 µs per packet.

## Compare

These programs measure your own computer. Close other programs first, and always run with `--release`.

| Command | What it measures |
|---|---|
| `blood run bench.main --release` | Individual 2D drawing calls on the processor |
| `blood run bench.engine.main --release` | Pure processor cost across 2D calls/polygons, 3D culling/sorting/occlusion/particles, 2D shadow raycasting, noise, 2D physics, audio DSP, `NavMesh`, and AEAD encryption |
| `blood run bench.world.main --release` | Whole frames with 200,000 moving things, layers, and particles |
| `blood run bench.million.main --release` | One million moving things in one frame |
| `blood run bench.scene.main --release` | 14 scenes in 3D (pass a number after `--` for one scene) |
| `blood run bench.light.main --release` | Cost of 3D lamps, real surfaces, water, and effects |
| `blood run bench.models.main --release` | `Shape3.tidy`, or model loading times when given files after `--` |
| `blood run bench.solid3.main --release` | 3D physics: pyramids, falling piles, walkers, ground and block rays, and block edits across core counts |
| `blood run bench.sprite.main --release` | 100,000 animated sprites, events, and springs |
| `blood run bench.map.main --release` | 1000×1000 tilemap edits, wall extraction, box merging, and camera pan |
| `blood run bench.path.main --release` | 2D `Paths`/`Flow` and 3D `Blocks`/`BlockFlow` across 512×512 worlds |
| `blood run bench.night.main --release` | 100 lamps and 500 shadow-casting boxes, still and moving |
| `blood run bench.menu.main --release` | 500 menu parts, million-row lists, and per-widget cost and allocations |
| `B2D_NET=here blood run bench.net.main --release` | 2 to 32 players at 60 fps, message throughput, `Message`, and `Glide3` |

To compare two commits back-to-back on the same machine:

- `python3 tools/speed.py OLD NEW` compares the 3D scenes (`45` or `es` selects OpenGL 4.5 or ES 3.1).
- `python3 tools/speed.py OLD NEW engine` compares all pure-processor subsystems in `bench.engine.main`.

The graphics card works at the same time as your code. So `work` can be small while the card is still busy. To measure both, draw some hundred frames, call `g.finish()`, and divide the time by the number of frames.

## Save power

`g.frame_rate(30.0)` shows at most 30 frames in a second. The game then uses less power. `g.frame_rate(0.0)` follows the display again.
