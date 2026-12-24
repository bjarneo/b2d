# The game loop

b2d calls functions that you write. These functions are named callbacks. You only write the ones that you need.

## The order

1. b2d reads `conf.lua` and calls `love.conf`.
2. b2d opens the window and runs `main.lua`.
3. b2d calls `love.load` one time.
4. For each frame, b2d:
   1. calls the input callbacks, such as `love.keypressed`
   2. calls `love.update(dt)`
   3. clears the window
   4. calls `love.draw()`
   5. shows the picture

## Settings

Put settings in `conf.lua`, next to `main.lua`. b2d reads this file before it opens the window.

```lua
function love.conf(c)
	c.identity = 'mygame'          -- the name of the save folder
	c.window.title = 'My game'
	c.window.width = 1280
	c.window.height = 720
	c.window.resizable = true
	c.window.vsync = 1             -- 0: do not wait for the screen
	c.window.msaa = 4              -- smooth edges
	c.modules.physics = false      -- a part that you do not use
end
```

Always set `c.identity`. Without it, the save folder has the name of the game's folder.

## Useful callbacks

| Callback | b2d calls it when |
|---|---|
| `love.load(args)` | the game starts |
| `love.update(dt)` | a new frame starts |
| `love.draw()` | it is time to draw |
| `love.keypressed(key, scancode, isrepeat)` | a key goes down |
| `love.keyreleased(key, scancode)` | a key goes up |
| `love.mousepressed(x, y, button)` | a mouse button goes down |
| `love.wheelmoved(x, y)` | the mouse wheel turns |
| `love.gamepadpressed(joystick, button)` | a gamepad button goes down |
| `love.resize(w, h)` | the window has a new size |
| `love.focus(focus)` | the window gets or loses the focus |
| `love.quit()` | the game stops; return `true` to continue |

## Time

`dt` is not always the same. If the computer is busy for a moment, `dt` becomes large, and a fast ball can go through a wall.
Set a maximum:

```lua
function love.update(dt)
	dt = math.min(dt, 1 / 30)
end
```

For a game that must always give the same result, use steps of equal length:

```lua
local STEP, left = 1 / 60, 0

function love.update(dt)
	left = left + math.min(dt, 0.25)
	while left >= STEP do
		simulate(STEP)
		left = left - STEP
	end
end
```

## Scenes

A game has more than one screen. Keep each one in a table and give the callbacks to the current table:

```lua
local scenes = { menu = require 'menu', play = require 'play' }
local scene = scenes.menu

function show(name, ...)
	scene = scenes[name]
	if scene.enter then scene.enter(...) end
end

function love.update(dt) scene.update(dt) end
function love.draw() scene.draw() end
function love.keypressed(key) if scene.keypressed then scene.keypressed(key) end end
```
