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

## What costs time

b2d collects quads and draws up to 16,384 with one order. These things end a batch and start a new order:

| Change | Ends the batch |
|---|---|
| Colour, line width, font, `push`, `turn`, `camera` | No |
| Another image | No, until a frame has more than 16 |
| `.Alpha` and `.Add` | No |
| `.Multiply`, `.Screen`, `.Replace` | Yes |
| `clip`, `begin_canvas`, `shader` | Yes |

So:

- **Draw things with the same shader or clip together.** Do not change it for each thing.
- **Put small images on one sheet.** This matters only if you use more than 16 images.
- **Draw a still background one time, on a canvas.** Then draw the canvas.

## Cheap things

- A circle costs the same as a box, in each size. It has no triangles.
- Text costs about four images for each letter.
- An `Image`, a `Font` and a `Body` are small handles. Copy them freely.

## Load before the loop

`load_image`, `load_sound`, `load_font`, `make_canvas` and `make_shader` are slow. Never call them in each frame.

## Fill rate

The graphics card must colour each pixel of each thing. Many large, transparent images on top of each other are slow on a small graphics card. Make them smaller, or use fewer.

## Compare

`blood run bench.main --release` prints the time of each drawing function on your computer.

## Save power

`g.frame_rate(30.0)` shows at most 30 frames in a second. The game then uses less power. `g.frame_rate(0.0)` follows the display again.
