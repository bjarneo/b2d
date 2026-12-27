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
- A letter costs the same as an image, if the text is the same as in the last frame. A new text costs about four images for each letter.
- The camera, and a turned or scaled image, cost no more than a straight one: the graphics card turns it.
- An `Image`, a `Font` and a `Body` are small handles. Copy them freely.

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

b2d compiles a program when a scene uses a combination of looks for the first time. Draw one frame with everything before the game starts, so that this does not stop the game later.

## Compare

These programs measure your own computer. Close other programs first.

- `blood run bench.main --release` prints the time of each drawing function, without the graphics card.
- `blood run bench.world.main --release` prints the time of whole frames with 200,000 things.
- `blood run bench.million.main --release` draws one million things, and prints the time of each frame.
- `blood run bench.scene.main --release` prints the time of 14 scenes in 3D. A number after `--` runs only that scene.
- `blood run bench.light.main --release` prints what lamps, surfaces, water and effects cost.
- `blood run bench.models.main --release` shows what `tidy` does. With files after `--`, it prints how long each model takes to load.
- `python3 tools/speed.py OLD NEW` builds two versions of b2d and compares these scenes.

The graphics card works at the same time as your code. So `work` can be small while the card is still busy. To measure both, draw some hundred frames, call `g.finish()`, and divide the time by the number of frames.

## Save power

`g.frame_rate(30.0)` shows at most 30 frames in a second. The game then uses less power. `g.frame_rate(0.0)` follows the display again.
