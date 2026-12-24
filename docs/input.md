# Input

There are two ways to read input:

- **Ask** in `love.update`: "Is this key down now?" Use this for movement.
- **Wait** for a callback: "This key went down." Use this for one action, such as a jump.

## Keyboard

```lua
function love.update(dt)
	if love.keyboard.isDown('left', 'a') then hero.x = hero.x - 200 * dt end
	if love.keyboard.isDown('right', 'd') then hero.x = hero.x + 200 * dt end
end

function love.keypressed(key)
	if key == 'space' then jump() end
end
```

`key` depends on the keyboard layout. A scancode is the position of the key and does not depend on it.
Use scancodes for movement:

```lua
if love.keyboard.isScancodeDown 'w' then moveUp() end
```

To read text, such as a name, use `love.textinput`. It gives the correct letters for each language:

```lua
local utf8 = require 'utf8'
local name = ''

function love.textinput(text) name = name .. text end

function love.keypressed(key)
	if key == 'backspace' then
		local last = utf8.offset(name, -1)
		if last then name = name:sub(1, last - 1) end
	end
end
```

## Mouse

```lua
local x, y = love.mouse.getPosition()

function love.mousepressed(x, y, button)
	if button == 1 then shoot(x, y) end      -- 1 left, 2 right, 3 middle
end

function love.wheelmoved(x, y) zoom = zoom + y * 0.1 end
```

For a first-person or drawing game, `love.mouse.setRelativeMode(true)` hides the pointer and gives movement only.
Read the movement in `love.mousemoved(x, y, dx, dy)`.

## Gamepad

```lua
local pad

function love.joystickadded(joystick)
	if joystick:isGamepad() then pad = joystick end
end

function love.joystickremoved(joystick)
	if joystick == pad then pad = nil end
end

function love.update(dt)
	if not pad then return end
	local x = pad:getGamepadAxis 'leftx'
	if math.abs(x) > 0.2 then hero.x = hero.x + x * 200 * dt end
end

function love.gamepadpressed(joystick, button)
	if button == 'a' then jump() end
end
```

A stick is never exactly at zero. Ignore small values, as `0.2` does here.
