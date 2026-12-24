-- love.event: SDL's events, turned into love's messages.
local N = ...
N.sdl = N.sdl or N.load 'sdl'
local ffi, api, E, sdl = N.ffi, N.api, N.E, N.sdl
local e = {}
local queue, head, tail = {}, 1, 0
local ev = ffi.new 'b2d_Event'

function e.push(name, ...)
	tail = tail + 1
	queue[tail] = { n = select('#', ...), name, ... }
	return true
end
local push = e.push
if N.is_thread then
	-- Events from other threads wait in a channel for the main one.
	local box = N.use 'thread'.getChannel '\0b2d events'
	function e.push(...) return box:push { n = select('#', ...), ... } ~= nil end
	function e.quit(code) return e.push('quit', code or 0) end
	return e
end
function e.clear() queue, head, tail = {}, 1, 0 end
function e.quit(code) push('quit', code or 0) end
local function pop()
	if head > tail then head, tail = 1, 0 return nil end
	local m = queue[head]
	queue[head] = nil
	head = head + 1
	return unpack(m, 1, m.n + 1)
end
function e.poll() return pop end
function e.poll_i() return pop() end

local on = {}
on[0x100] = function() push 'quit' end
on[0x202] = function() E.visible = 1 push('visible', true) end
on[0x203] = function() E.visible = 0 push('visible', false) end
on[0x209] = function() E.visible = 0 push('visible', false) end
on[0x20B] = function() E.visible = 1 push('visible', true) end
on[0x207] = function()
	local w, h = E.ww, E.wh
	api.window_sized(E)
	if E.ww ~= w or E.wh ~= h then push('resize', E.ww, E.wh) end
end
on[0x20C] = function() push('mousefocus', true) end
on[0x20D] = function() push('mousefocus', false) end
on[0x20E] = function() push('focus', true) end
on[0x20F] = function() push('focus', false) end
on[0x300] = function()
	local k = love.keyboard
	if not ev.key.repeated or k.hasKeyRepeat() then push('keypressed', k._key(ev.key.key), k._scan(ev.key.scancode), ev.key.repeated) end
end
on[0x301] = function() push('keyreleased', love.keyboard._key(ev.key.key), love.keyboard._scan(ev.key.scancode)) end
on[0x302] = function() push('textedited', ffi.string(ev.text.text), ev.text.start, ev.text.length) end
on[0x303] = function() push('textinput', ffi.string(ev.text.text)) end
local TOUCH_MOUSE = 0xFFFFFFFF
-- SDL3 gives parts of pixels. LÖVE 11 gives whole ones, and games index tables with them.
local floor = math.floor
on[0x400] = function()
	local v = ev.motion
	local x, y, dx, dy = floor(v.x), floor(v.y), v.dx, v.dy
	if not love.mouse or not love.mouse.getRelativeMode() then dx, dy = x - floor(v.x - dx), y - floor(v.y - dy) end
	push('mousemoved', x, y, dx, dy, v.which == TOUCH_MOUSE)
end
local function button(name)
	return function()
		local b = ev.button.button
		-- SDL counts the middle button second, LÖVE the right one.
		b = b == 2 and 3 or b == 3 and 2 or b
		push(name, floor(ev.button.x), floor(ev.button.y), b, ev.button.which == TOUCH_MOUSE, ev.button.clicks)
	end
end
on[0x401], on[0x402] = button 'mousepressed', button 'mousereleased'
on[0x403] = function()
	local s = ev.wheel.direction == 1 and -1 or 1
	push('wheelmoved', ev.wheel.ix * s, ev.wheel.iy * s)
end
local function joystick() return love.joystick and love.joystick._find(ev.joy.which) end
on[0x600] = function() local j = joystick() if j then push('joystickaxis', j, ev.joy.a + 1, math.max(ev.joy.value / 32767, -1)) end end
on[0x602] = function() local j = joystick() if j then push('joystickhat', j, ev.joy.a + 1, love.joystick._hat(ev.joy.b)) end end
on[0x603] = function() local j = joystick() if j then push('joystickpressed', j, ev.joy.a + 1) end end
on[0x604] = function() local j = joystick() if j then push('joystickreleased', j, ev.joy.a + 1) end end
on[0x605] = function() local j = love.joystick and love.joystick._add(ev.joy.which) if j then push('joystickadded', j) end end
on[0x606] = function() local j = joystick() if j then love.joystick._remove(j) push('joystickremoved', j) end end
on[0x650] = function() local j = joystick() if j then push('gamepadaxis', j, love.joystick._axis(ev.joy.a), math.max(ev.joy.value / 32767, -1)) end end
on[0x651] = function() local j = joystick() local b = love.joystick._button(ev.joy.a) if j and b then push('gamepadpressed', j, b) end end
on[0x652] = function() local j = joystick() local b = love.joystick._button(ev.joy.a) if j and b then push('gamepadreleased', j, b) end end
local function touch(name)
	return function()
		local t, w, h = ev.touch, E.ww, E.wh
		local id = ffi.cast('void *', ffi.cast('uintptr_t', t.finger))
		if love.touch then love.touch._set(t.finger, name ~= 'touchreleased' and { id = id, x = t.x * w, y = t.y * h, p = t.pressure } or nil) end
		push(name, id, t.x * w, t.y * h, t.dx * w, t.dy * h, t.pressure)
	end
end
on[0x700], on[0x701], on[0x702] = touch 'touchpressed', touch 'touchreleased', touch 'touchmoved'
on[0x1000] = function()
	local path = ffi.string(ev.drop.data)
	love.filesystem._drop(path, push)
end

local function take() local f = on[ev.type] if f then f() end end
local box
function e.pump()
	while sdl.b2d_sdl_poll(ev) do take() end
	if love.thread then
		box = box or love.thread.getChannel '\0b2d events'
		while true do
			local m = box:pop()
			if not m then break end
			push(unpack(m, 1, m.n))
		end
		love.thread._failures(push)
	end
end
function e.wait() if head > tail and sdl.b2d_sdl_wait(ev) then take() end return pop() end
return e
