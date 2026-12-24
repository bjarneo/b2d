# Test a game without a window

Use SDL's drivers without a screen and without sound:

```sh
SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy timeout 30 b2d <folder>
```

A Lua error opens the error screen, which waits. So always use `timeout`, and make errors stop the game.

## Take a picture and look at it

Do not change the game's files. Make a second folder that loads the game and adds a test:

```sh
rm -rf /tmp/b2d-test && cp -r mygame /tmp/b2d-test && cat >> /tmp/b2d-test/main.lua <<'LUA'

-- Test: errors stop the program, steps have equal length, frame 120 becomes a picture.
function love.errorhandler(message)
	io.stderr:write(debug.traceback(tostring(message), 2), '\n')
	os.exit(1)
end
love.timer.step = function() return 1 / 60 end
love.timer.getDelta = function() return 1 / 60 end
local frame, present = 0, love.graphics.present
love.graphics.present = function()
	frame = frame + 1
	if frame == 30 then love.event.push('keypressed', 'space', 'space', false) end
	if frame == 120 then
		love.graphics.captureScreenshot(function(data)
			local file = assert(io.open('/tmp/b2d-test.png', 'wb'))
			file:write(data:encode 'png':getString())
			file:close()
			love.event.quit()
		end)
	end
	present()
end
LUA
SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy timeout 30 b2d /tmp/b2d-test; echo "exit $?"
```

Exit code 0 means that the game ran for 120 frames. Now open `/tmp/b2d-test.png` and look at it. Is everything there? Is the text readable?
Exit code 1 is an error with a message. Exit code 124 means that the game did not stop.

## Hold a key

`love.event.push('keypressed', ...)` calls the callback. It does not change `love.keyboard.isDown`. Replace that function in the test:

```lua
local held = { right = true }
love.keyboard.isDown = function(...)
	for i = 1, select('#', ...) do if held[select(i, ...)] then return true end end
	return false
end
```

## Test rules without drawing

Put the rules of the game in a module that does not use `love.graphics`. Then a test is a small game:

```lua
-- tests/main.lua, run with: b2d tests
package.path = love.filesystem.getSource() .. '/../?.lua;' .. package.path
local rules = require 'rules'
assert(rules.score { 1, 2, 3 } == 6)
print 'all tests passed'
os.exit(0)
```
