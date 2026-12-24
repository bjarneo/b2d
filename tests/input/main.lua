-- Only for b2d: feeds SDL3 events in, and checks what reaches the callbacks.
local ffi = require 'ffi'
ffi.cdef [[
typedef union {
	uint32_t type;
	struct { uint32_t type, r; uint64_t ts; uint32_t window, which, state; float x, y, dx, dy; } motion;
	struct { uint32_t type, r; uint64_t ts; uint32_t window, which; uint8_t button; bool down; uint8_t clicks, pad; float x, y; } button;
	struct { uint32_t type, r; uint64_t ts; uint32_t window, which; float x, y; uint32_t direction; float mx, my; int32_t ix, iy; } wheel;
	struct { uint32_t type, r; uint64_t ts; uint32_t window, which, scancode, key; uint16_t mod, raw; bool down, again; } key;
	struct { uint32_t type, r; uint64_t ts; uint64_t touch, finger; float x, y, dx, dy, pressure; uint32_t window; } touch;
	struct { uint32_t type, r; uint64_t ts; uint32_t window; float x, y; const char *source, *data; } drop;
	uint8_t all[128];
} test_event;
bool test_push(test_event *) __asm__("SDL_PushEvent");
typedef struct { uint32_t version; uint16_t type, padding, vendor, product, axes, buttons, balls, hats, touchpads, sensors, p2[2]; uint32_t button_mask, axis_mask; const char *name; const void *touch, *sensor; void *user, *f[9]; } test_pad;
uint32_t test_attach(const test_pad *) __asm__("SDL_AttachVirtualJoystick");
bool test_detach(uint32_t) __asm__("SDL_DetachVirtualJoystick");
bool test_axis(void *, int, int16_t) __asm__("SDL_SetJoystickVirtualAxis");
bool test_button(void *, int, bool) __asm__("SDL_SetJoystickVirtualButton");
void *test_open(uint32_t) __asm__("SDL_OpenJoystick");
]]
local seen, failed = {}, 0
local function send(kind, fields) local e = ffi.new 'test_event' for k, v in pairs(fields) do e[kind][k] = v end ffi.C.test_push(e) end
local function check(name, want)
	love.event.pump()
	seen = {}
	for n, a, b, c, d, e, f in love.event.poll() do
		local t = { n }
		for i, v in ipairs { tostring(a), tostring(b), tostring(c), tostring(d), tostring(e), tostring(f) } do if v ~= 'nil' then t[#t + 1] = v end end
		seen[#seen + 1] = table.concat(t, ' ')
	end
	local got = table.concat(seen, '; ')
	if got ~= want then failed = failed + 1 print(('FAILED %s\n  want %s\n  got  %s'):format(name, want, got)) end
end
function love.load()
	love.event.pump() love.event.clear()
	send('motion', { type = 0x400, x = 10.7, y = 20.2, dx = 1.5, dy = 0 }) check('motion', 'mousemoved 10 20 1 0 false')
	send('button', { type = 0x401, button = 3, x = 5, y = 6, clicks = 2 }) check('right button', 'mousepressed 5 6 2 false 2')
	send('button', { type = 0x402, button = 2, x = 5, y = 6, clicks = 1 }) check('middle button', 'mousereleased 5 6 3 false 1')
	send('wheel', { type = 0x403, y = 1, iy = 1 }) check('wheel', 'wheelmoved 0 1')
	send('key', { type = 0x300, scancode = 4, key = 97, down = true }) check('key', 'keypressed a a false')
	send('key', { type = 0x300, scancode = 4, key = 97, down = true, again = true }) check('repeat off', '')
	love.keyboard.setKeyRepeat(true) send('key', { type = 0x300, scancode = 79, key = 0x4000004F, again = true }) check('repeat on', 'keypressed right right true')
	send('key', { type = 0x301, scancode = 44, key = 32 }) check('release', 'keyreleased space space')
	local pad = ffi.new('test_pad', { version = ffi.sizeof 'test_pad', type = 1, axes = 6, buttons = 15, hats = 0, name = 'Test pad' })
	local id = ffi.C.test_attach(pad)
	love.event.pump() love.event.clear()
	local j = love.joystick.getJoysticks()[1]
	assert(j and j:isGamepad() and j:getName() == 'Test pad' and j:getAxisCount() == 6, 'the pad was not found')
	local h = ffi.C.test_open(id)
	ffi.C.test_axis(h, 0, 32767) ffi.C.test_button(h, 0, true)
	-- SDL also tells where the other axes rest.
	love.event.pump() local got = {} for n, _, b, c in love.event.poll() do got[n .. ' ' .. tostring(b) .. ' ' .. tostring(c)] = true end
	for _, want in ipairs { 'gamepadaxis leftx 1', 'gamepadpressed a nil', 'joystickaxis 1 1', 'joystickpressed 1 nil' } do if not got[want] then failed = failed + 1 print('FAILED pad: no ' .. want) end end
	assert(j:isGamepadDown 'a' and j:getGamepadAxis 'leftx' == 1 and j:isDown(1), 'the pad state is wrong')
	ffi.C.test_detach(id) love.event.pump() assert(not j:isConnected() and love.joystick.getJoystickCount() == 0, 'the pad did not leave')
	print(failed == 0 and 'input ok' or failed .. ' failed') love.event.quit(failed)
end
