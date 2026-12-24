# Solve problems

## b2d does not start

| Message | What to do |
|---|---|
| `error while loading shared libraries: libSDL3.so.0` | Install SDL3. The other names of libraries work in the same way. |
| `Illegal instruction` | The processor does not have AVX2. b2d needs it. |
| The window does not open | Make sure that the graphics driver has OpenGL 4.5: `glxinfo -B` shows the version. |
| `b2d needs … to build` | Install the tool with this name. See [Get started](getting-started.md). |

## The game does not start

| Message | What to do |
|---|---|
| `Cannot load game at path` | The path is wrong. Give the folder, not `main.lua`. |
| `No code to run` | `main.lua` is not at the top of the folder or archive. |
| `Could not open file` | Look at the letters in the name. `Hero.png` and `hero.png` are different files. |

## The picture is wrong

- **Everything has a strange colour.** You set a colour before. Call `love.graphics.setColor(1, 1, 1)`.
- **Pixel art is not sharp.** Call `love.graphics.setDefaultFilter('nearest', 'nearest')` before you load images.
- **Nothing appears on a canvas.** Call `love.graphics.setCanvas()` before you draw the canvas.
- **Everything moves away.** A `push` has no `pop`, or a translation is outside of both.

To ask the graphics driver for its messages, start the game with `B2D_DEBUG=1 b2d mygame`. This is slower.

## Report a problem

[Open an issue](https://github.com/bjarneo/b2d/issues) with:

1. a small `main.lua` that shows the problem
2. the complete message
3. the result of `b2d --version`
4. your graphics card and driver
