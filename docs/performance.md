# Make it fast

b2d is fast without special code. If a game is slow, find the cause before you change anything.

## 1. Measure

Show the frame rate and the number of drawing calls:

```lua
function love.draw()
	drawGame()
	local stats = love.graphics.getStats()
	love.graphics.print(('%d FPS   %d calls'):format(love.timer.getFPS(), stats.drawcalls), 8, 8)
end
```

Measure one part:

```lua
local start = love.timer.getTime()
updateEnemies(dt)
print(('%.2f ms'):format((love.timer.getTime() - start) * 1000))
```

At 60 frames each second, one frame has 16.7 ms. To see how fast the game can run, set `c.window.vsync = 0` in `conf.lua`.

To find slow Lua code, use LuaJIT's profiler. It is in the package `luajit` of your system:

```lua
local profile = require 'jit.p'
profile.start('l', 'profile.txt')      -- one entry for each line
-- play for some seconds
profile.stop()
```

## 2. Know what b2d joins

b2d collects images, shapes and text in a batch. The batch goes to the graphics card when something important changes.

| This does not end a batch | This ends a batch |
|---|---|
| another position, angle or scale | another shader |
| another colour | another canvas |
| another image (as many as 16 in one batch) | another blend mode |
| a rectangle, a circle or text between images | another scissor or stencil test |
| a value for a shader that it has already | a new value for the current shader |

So put work with the same state together:

```lua
-- Slow: 2,000 changes of the blend mode.
for _, e in ipairs(enemies) do
	love.graphics.setBlendMode 'alpha' drawBody(e)
	love.graphics.setBlendMode 'add'   drawGlow(e)
end

-- Fast: 2 changes.
love.graphics.setBlendMode 'alpha'
for _, e in ipairs(enemies) do drawBody(e) end
love.graphics.setBlendMode 'add'
for _, e in ipairs(enemies) do drawGlow(e) end
```

A change of canvas is the slowest change of all. Draw everything for one canvas before you go to the next.

## 3. Make less garbage

Lua removes objects that you do not use any more. This takes time, and it can make one frame slow.

```lua
-- Slow: two new tables for each enemy, in each frame.
local position = { e.x, e.y }
love.graphics.setColor({ 1, 0, 0 })

-- Fast: no new tables.
love.graphics.setColor(1, 0, 0)
```

- Do not make images, fonts, canvases, quads or shaders in `love.update` or `love.draw`.
- Use bullets and particles again. Keep them in a list of free objects.
- Do not join strings in a loop. Use `table.concat`.

## 4. Help LuaJIT

LuaJIT makes machine code from loops that run often. These things prevent that:

- functions that you make inside a loop
- `pairs` in a hot loop; use a list and `ipairs`, or `for i = 1, n`
- `string.gsub` with a function
- C functions from Lua modules

Put global functions in local variables if a hot loop uses them: `local floor = math.floor`.

## 5. Choose the right tool

| You draw | Use |
|---|---|
| less than some thousand images | `love.graphics.draw` |
| a map that does not change | a sprite batch |
| many small things that live for a short time | a particle system |
| a complicated picture that rarely changes | a canvas |
| your own vertices | a mesh; keep `'dynamic'` or use `'stream'` if it changes in each frame |

To change many pixels, use `imageData:mapPixel`, or `imageData:getFFIPointer()` for the most speed.
