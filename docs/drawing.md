# Drawing

(0, 0) is the top left of the picture. x goes right and y goes down. Angles are in radians and go clockwise.

What you draw later goes on top.

## Colour

Set the colour. Then draw.

```blood
g.color(b2d.hex(0x3BC9FF))
g.circle(200.0, 200.0, 40.0)
g.color(b2d.hex(0x3BC9FF).with_alpha(0.5))
g.circle(300.0, 200.0, 40.0)
```

Each frame starts with white. White does not change images.

## Shapes

```blood
g.rect(20.0, 20.0, 100.0, 60.0)
g.round_rect(140.0, 20.0, 100.0, 60.0, 12.0)
g.circle(300.0, 50.0, 30.0)
g.ellipse(400.0, 50.0, 50.0, 25.0)
g.pie(500.0, 50.0, 30.0, 0.0, 4.0)
g.triangle(560.0, 80.0, 600.0, 20.0, 640.0, 80.0)
g.polygon([680.0, 20.0, 740.0, 30.0, 750.0, 70.0, 690.0, 80.0])
```

A polygon can be convex or concave; b2d triangulates concave shapes automatically.

Lines and outlines use the line width. An outline stays inside its shape.

```blood
g.line_width(4.0)
g.line(20.0, 120.0, 200.0, 160.0)
g.lines([220.0, 160.0, 260.0, 120.0, 300.0, 160.0, 340.0, 120.0])
g.rect_line(360.0, 110.0, 100.0, 60.0, 8.0)
g.circle_line(520.0, 140.0, 30.0)
g.arc(600.0, 140.0, 30.0, 0.0, 4.0)
```

The last number of `rect_line` is the radius of the corners. 0 gives sharp corners.

`cut_rect` and `cut_rect_line` cut the corners straight. `Cut` tells which corners: `.Across` is the top left and the bottom right, `.Back` is the other two, and `.All` is all four.

```blood
g.cut_rect(20.0, 180.0, 160.0, 48.0, 12.0, .Across)
g.cut_rect_line(200.0, 180.0, 160.0, 48.0, 12.0, .All)
```

## Images

Load images before the loop. PNG, JPEG, WebP, GIF and BMP files work.

```blood
let hero = g.load_image("art/hero.png")?
```

Draw in the loop. The simple way takes a position. `place` also turns and scales:

```blood
g.image(ship, 100.0, 100.0)
g.place(ship.centered(), b2d.Place { x: 300.0, y: 100.0, angle: 0.5, sx: 2.0, sy: 2.0 })
```

An image turns around its anchor. The anchor is also the point that goes to `x` and `y`. It starts at the top left:

- `ship.centered()` puts it in the middle.
- `ship.anchored(0.5, 1.0)` puts it at the middle of the bottom, where the feet are.

A negative `sx` mirrors the image.

### Sheets

`part` cuts a piece from an image. `cell` counts pieces of one size, from the top left:

```blood
let frame = (g.time() * 10.0).to_u32() % 4
g.image(sheet.cell(frame, 16.0, 16.0), 100.0, 200.0)
g.image(sheet.part(0.0, 16.0, 32.0, 16.0), 200.0, 200.0)
```

An `Image` is only a small handle. A copy or a part of it does not use more memory.

### Many at once

`g.many` draws a whole list with the pictures of one sheet. The graphics card turns and places them, so this is the quickest way for a crowd:

```blood
let birds: Vec<b2d.Spot> = []
for i in 0..10000u32 {
    birds.push(b2d.Spot { x: g.random(0.0, 1280.0), y: g.random(0.0, 720.0), cell: i % 4 })
}
while g.next() {
    for i in 0..birds.len() { birds[i].x += 60.0 * g.dt() }
    g.many(sheet, 16.0, 16.0, birds)
}
```

`x` and `y` are the middle of the picture. A `Spot` also has an `angle`, a `size`, the `cell` of the sheet, and a `tint`. A negative `size` mirrors the picture. `tint` is a colour in one number: `b2d.hex(0xFF8040).bits()`.

The list can be your game's own list: change the numbers in it, and draw it again.

### Images from pixels

`make_image` makes an image from a list of pixels. Each pixel has four numbers from 0 to 255: red, green, blue and alpha. `update_image` replaces a part of an image:

```blood
let map = g.make_image(64, 64, Vec.filled<u8>(64 * 64 * 4, 255))
let red: Vec<u8> = [255, 0, 0, 255]
g.update_image(map, 10, 20, 1, 1, red)
```

This makes one pixel of the image red, at 10, 20. Use it for a map that opens up, or for pictures that the game makes while it runs. Change images before you draw in a frame. A change after that costs one more draw call.

`fill_image` does the same for a part that no picture in this frame has shown yet. It costs no draw call, so you can use it in the middle of a frame:

```blood
let page = g.make_image(128, 64, Vec.filled<u8>(128 * 64 * 4, 0))
let pixels = Vec.filled<u8>(32 * 32 * 4, 255)
g.fill_image(page, 64, 0, 32, 32, pixels)
g.image(page.part(64.0, 0.0, 32.0, 32.0), 100.0, 100.0)
```

`b2d.read_pixels` reads an image file without a texture. Change the bytes, and then make the image:

```blood
let p = b2d.read_pixels("art/ship.png")?
for i in 0..p.bytes.len() / 4 { p.bytes[i * 4] = 255 }
let red = g.make_image(p.w, p.h, move p.bytes)
```

### Four corners

`quad` puts an image between four corners that you choose. Give the corners in a circle. Each corner has its place, the point of the image that goes there, and its colour:

```blood
g.quad(ship,
    b2d.Corner { x: 300.0, y: 200.0 },
    b2d.Corner { x: 380.0, y: 180.0, u: 32.0 },
    b2d.Corner { x: 390.0, y: 260.0, u: 32.0, v: 32.0, color: b2d.hex(0x405060) },
    b2d.Corner { x: 300.0, y: 250.0, v: 32.0, color: b2d.hex(0x405060) })
```

`u` and `v` count the pixels of the image. The colours flow from corner to corner. Use `quad` for ground with hills, for long shadows and for flags. It does not use `g.color`.

## Text

```blood
g.font_size(24.0)
g.text("Hello", 20.0, 20.0)
g.text_in("Long text continues on the next line.", 20.0, 60.0, 300.0, .Center)
```

`text_in` needs the width of the column, and `.Left`, `.Center` or `.Right`.

Use your own font:

```blood
let title = g.load_font("art/title.ttf", 48.0)?
g.font(title)
g.text("My game", 20.0, 20.0)
g.font(title.sized(20.0))
g.text("Press Enter", 20.0, 80.0)
```

Each frame starts with the font of b2d, in size 16. `g.main_font(title)` before the loop gives the whole game this font, also in menus. `text_width`, `text_height` and `line_height` measure text in the current font. Call `g.free_font(title)` when a loaded font is no longer needed.

Text stays sharp when you zoom. Repeated text keeps its quads from frame to frame — even when it moves or scrolls across the screen, b2d shifts the cached quads instead of shaping the text again.

## Move, turn and zoom

These change everything that you draw after them. `pop` goes back to the last `push`.

```blood
g.push()
g.move_by(400.0, 300.0)
g.turn(0.3)
g.scale(2.0, 2.0)
g.rect(-20.0, -10.0, 40.0, 20.0)
g.pop()
```

For a camera, give the point to look at, the zoom and the angle:

```blood
g.camera(player_x, player_y, 2.0, 0.0)
g.image(ship, player_x, player_y)
g.reset()
g.text("Score", 20.0, 20.0)
```

`reset` goes back to the plain picture. Draw the score and the menus after it.

To find what is under the mouse in the world, ask while the camera is set:

```blood
let m = g.mouse()
let (wx, wy) = g.to_world(m.x, m.y)
g.circle(wx, wy, 5.0)
```

## Blend

```blood
g.blend(.Add)
g.circle(300.0, 300.0, 60.0)
g.blend(.Alpha)
```

| Mode | Use it for |
|---|---|
| `.Alpha` | Normal drawing. |
| `.Add` | Light, fire and sparks. |
| `.Multiply` | Shadows and coloured glass. |
| `.Screen` | Soft light. |
| `.Replace` | Holes in a canvas. |
| `.Inside` | Marks on what a canvas already holds. Its empty places stay empty. |

## Clip

Draw only inside a box:

```blood
g.clip(100.0, 100.0, 200.0, 50.0)
g.text("This text ends at the edge of the box.", 100.0, 100.0)
g.no_clip()
```

### Stencil masks

For rotated, circular, or arbitrary shapes, use a stencil mask:

```blood
g.begin_mask()
g.circle(200.0, 200.0, 80.0)
g.use_mask()
g.image(ship, 120.0, 120.0)
g.use_mask_out()
g.rect(120.0, 120.0, 160.0, 160.0)
g.end_mask()
```

## Canvases

A canvas is an image that you can draw on. Use it for a picture that changes seldom, or to give the whole game an effect.

```blood
let map = g.make_canvas(256, 256)
g.begin_canvas(map)
g.clear(b2d.hex(0x203040))
g.circle(128.0, 128.0, 100.0)
g.end_canvas()
g.image(map.image, 20.0, 20.0)
```

A canvas counts in its own pixels, also on a screen with a scale. `g.camera` puts its point in the middle of the canvas, and `g.reset` goes back to these pixels. `g.width()`, `g.height()` and `g.pixels()` always tell about the window.

For a canvas that is as sharp as the window, make it `g.pixels()` times larger. Then draw on it with the same scale:

```blood
let k = g.pixels()
let sharp = g.make_canvas((400.0 * k).to_u32(), (300.0 * k).to_u32())
g.begin_canvas(sharp)
g.scale(k, k)
g.circle(200.0, 150.0, 100.0)
g.end_canvas()
g.place(sharp.image, b2d.Place { x: 20.0, y: 20.0, sx: 1.0 / k, sy: 1.0 / k })
```

A canvas keeps its picture until you draw on it again. Call `g.free_canvas(map)` when you no longer need it.

## Layers

A layer keeps drawing on the graphics card. Use it for things that do not change, such as the ground of a level:

```blood
g.begin_layer()
for y in 0..400u32 {
    for x in 0..500u32 {
        let kind = (x * 7 + y * 3) % 4
        g.image(sheet.cell(kind, 16.0, 16.0), x.to_f32() * 16.0, y.to_f32() * 16.0)
    }
}
let ground = g.end_layer()

while g.next() {
    g.camera(player_x, player_y, 1.0, 0.0)
    g.layer(ground)
}
```

- Make a layer one time, before the loop. Draw it in each frame, as often as you want.
- It can hold images, shapes, text and blend modes. It cannot hold a clip, a canvas, a shader, particles, or another layer.
- `many` also works in a layer, for example for a sky with 50,000 stars.
- `move_by`, `turn`, `scale` and `camera` move the whole layer. The colour in use tints it.
- b2d skips the parts that are not on the screen, so a large level is no problem.
- `g.free_layer(ground)` gives the memory back, for example at the end of a level.

A canvas keeps pixels, and a layer keeps things. So a layer is sharp in every zoom.

## Shaders

A shader changes the colour of each pixel. Write one GLSL function, `pixel`:

```blood
let gray = g.make_shader("
vec4 pixel(vec4 color, vec2 uv) {
    float light = dot(color.rgb, vec3(0.3, 0.6, 0.1));
    return vec4(mix(color.rgb, vec3(light), value(0).x), color.a);
}
")?
g.shader_value(gray, 0, 0.8, 0.0, 0.0, 0.0)
g.shader(gray)
g.image(ship, 100.0, 100.0)
g.no_shader()
```

- `color` is the colour that b2d would draw.
- `uv` is the place in the image, from 0 to 1.
- `look(uv)` reads another place of the image.
- `brush()` is the colour from your game at this pixel, without the image.
- `value(0)` to `value(31)` are numbers from your game. `shader_value` sets four numbers at a time.

If the shader has a mistake, `make_shader` fails with the message and the line. Call `g.free_shader(gray)` to release it.

### A shader for a small graphics chip

`pixel` gets a colour without the alpha in it, and each step to that colour costs time. Write `raw_pixel` in its place to save these steps:

```blood
let glow = g.make_shader("
vec4 raw_pixel(vec4 image, vec4 brush, vec2 uv) {
    return image * brush + raw_look(uv + vec2(0.0, 0.01)) * value(0).x;
}
")?
```

- `image` is the pixel of the image, and `brush` is the colour from your game.
- Red, green and blue are multiplied by alpha in these colours, in `raw_look(uv)` and in the result.

## Curves, gradients, styled text & 2D post-processing

- **Curves & gradients:** `g.dashed_line(x1, y1, x2, y2, dash, gap)`, `g.bezier(x0, y0, cx, cy, x1, y1)`, `g.cubic_bezier(...)`, `g.rect_gradient(x, y, w, h, tl, tr, br, bl)`, and `g.circle_gradient(x, y, r, inner, outer)`.
- **Styled & rich text:** `g.text_styled` / `g.text_in_styled` accept `b2d.TextStyle` (drop shadow & outline); `g.rich_text` / `g.rich_text_in` draw inline multi-colored `[b2d.Span]`; `g.add_fallback_font` chains CJK/symbol/emoji fallback faces automatically.
- **2D post-processing:** Draw your scene to a `Canvas` and present it with `g.draw_post(canvas, 0.0, 0.0, w, h, b2d.Post2D { bloom: 0.4, vignette: 0.25, saturation: 1.1, contrast: 1.05, chromatic: 0.6, scanlines: 0.2 })`.
