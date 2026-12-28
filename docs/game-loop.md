# The game loop

A b2d game is one loop. Each turn of the loop makes one frame.

```blood
while g.next() {
    // 1. Read the input and move things.
    // 2. Draw everything.
}
```

`g.next()` does this:

1. It shows what you drew.
2. It reads the keyboard, the mouse and the gamepads.
3. It measures the time.
4. It clears the picture and resets the drawing state.

It returns `false` when the player closes the window, or after `g.quit()`.

## Time

`g.dt()` is the time since the last frame, in seconds. Multiply speeds by it. Then the game has the same speed on every computer.

```blood
let speed: f32 = 200.0
x += speed * g.dt()
```

`g.dt()` is never more than 0.1. A long pause does not throw things through walls.

`g.time()` is the time that the game has run. Use it for things that swing or blink:

```blood
let y = 300.0 + std.f32.sin(g.time().to_f32() * 3.0) * 20.0
g.circle(x, y, 10.0)
```

## Settings

`b2d.Setup` has a good value for each setting. Write only what you want to change:

```blood
let setup = b2d.Setup {
    title: "My game"
    width: 960, height: 540
    fit: .Scale { width: 320.0, height: 180.0 }
    filter: .Sharp
    background: b2d.hex(0x101820)
}
```

| Setting | Start value | Meaning |
|---|---|---|
| `title` | `"b2d"` | Text on the window. Also the name of the folder for saved files. |
| `width`, `height` | 1280, 720 | Size of the window. |
| `fit` | `.Window` | How the picture fits the window. See below. |
| `filter` | `.Smooth` | `.Sharp` keeps the pixels of pixel art square. |
| `background` | nearly black | Colour behind everything. |
| `spill` | `false` | With `.Scale`: also show what you draw outside the picture. See below. |
| `vsync` | `true` | Follow the speed of the screen. |
| `resizable` | `true` | The player can change the size of the window. |
| `fullscreen` | `false` | Fill the screen. |

### The size of the picture

- With `fit: .Window`, one unit is one pixel. `g.width()` and `g.height()` follow the window.
- With `fit: .Scale { width, height }`, your game always has this size. b2d makes the picture as large as the window allows, and keeps its form. Mouse positions follow.

Use `.Scale` if the game must show the same area to each player.

If the window has another form than the game, there are bars beside the picture. They have the colour of `background`, and b2d keeps them clean. With `spill: true`, the player also sees what you draw there, for example more of the sky.

`g.pixels()` tells how many pixels of the screen one unit has. `g.readable()` is the smallest size of text that people can read on this screen.

## Change the window

```blood
g.set_title("Level 2")
g.set_fullscreen(true)
g.set_vsync(true)
g.set_size(1280, 720)
g.set_cursor(.Hand)
```

`g.is_fullscreen()` and `g.has_focus()` report the current window state, and `g.set_icon(w, h, pixels)` sets the window icon.
