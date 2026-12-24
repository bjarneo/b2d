---
name: b2d
description: Make, change, test, speed up and package 2D games for the b2d engine (Lua, Linux). Use when a project has a main.lua with love.* callbacks, a conf.lua, a .b2d or .love file, or when the user asks for a 2D game with b2d.
---

# b2d

b2d runs 2D games in Lua (LuaJIT, Lua 5.1 syntax). The API is that of LÖVE **11.5**, in the global table `love`.

## Commands

```sh
b2d <folder>                    # run a folder with main.lua
b2d --pack <folder> [out.b2d]   # one file to share
b2d --fuse <folder> [program]   # a program with the game inside
```

## Steps

1. Write `conf.lua` (`c.identity`, `c.window.title`, size) and `main.lua`.
2. Keep state in local tables. Change it in `love.update(dt)` only. Draw it in `love.draw()` only.
3. Run the game without a window and look at a picture. See `references/testing.md`. Always do this before you say that the game works.
4. Play it with made-up input for some seconds to find errors in rarely used code.
5. Pack it and run the packed file.

## Smallest game

```lua
local x = 0
function love.update(dt) x = x + 100 * dt end
function love.draw() love.graphics.circle('fill', x, 300, 24) end
function love.keypressed(key) if key == 'escape' then love.event.quit() end end
```

## Rules that prevent errors

- Colours go from 0 to 1, not to 255.
- Multiply speeds by `dt`, and limit it: `dt = math.min(dt, 1 / 30)`.
- Load images, fonts, sounds, canvases and shaders one time. Never load them in `love.update` or `love.draw`.
- The colour stays set. Call `love.graphics.setColor(1, 1, 1)` before you draw images.
- Pair each `push` with a `pop`, each `setCanvas(c)` with `setCanvas()`, and each `setShader(s)` with `setShader()`.
- For pixel art, call `love.graphics.setDefaultFilter('nearest', 'nearest')` before you load images.
- A game can write only with `love.filesystem.write`, to the save folder. It reads its own files with paths from its top folder.
- `send` gives an error for a shader value that the shader does not use. Check with `shader:hasUniform(name)`.
- Do not add or remove physics bodies in contact callbacks. Do it after `world:update`.
- Language: no `//`, no integer type, no `goto continue` past a local. `bit`, `ffi` and `utf8` are available with `require`.
- Do not use functions of LÖVE 12, such as `love.graphics.newTexture`. Do not use removed names of LÖVE 0.x.

## More

- `references/testing.md`: pictures and tests without a window
- `references/api.md`: the functions that games use most
- `references/speed.md`: what to do if the game is slow
