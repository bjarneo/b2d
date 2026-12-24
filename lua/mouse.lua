-- love.mouse
local N = ...
N.sdl = N.sdl or N.load 'sdl'
local ffi, sdl, E = N.ffi, N.sdl, N.E
local m = {}
local x, y = ffi.new 'float[1]', ffi.new 'float[1]'
local function handle() return ffi.cast('void *', E.window) end
local floor = math.floor
function m.getPosition() sdl.b2d_sdl_mouse(x, y) return floor(x[0]), floor(y[0]) end
function m.getX() sdl.b2d_sdl_mouse(x, y) return floor(x[0]) end
function m.getY() sdl.b2d_sdl_mouse(x, y) return floor(y[0]) end
function m.setPosition(a, b) sdl.b2d_sdl_warp(handle(), a, b) end
function m.setX(a) m.setPosition(a, m.getY()) end
function m.setY(b) m.setPosition(m.getX(), b) end
function m.isDown(...)
	local held = sdl.b2d_sdl_mouse(x, y)
	for i = 1, select('#', ...) do
		local b = select(i, ...)
		b = b == 2 and 3 or b == 3 and 2 or b
		if math.floor(held / 2 ^ (b - 1)) % 2 == 1 then return true end
	end
	return false
end
function m.setVisible(on) if on then sdl.b2d_sdl_cursor_show() else sdl.b2d_sdl_cursor_hide() end end
function m.isVisible() return sdl.b2d_sdl_cursor_seen() end
function m.setGrabbed(on) if E.window ~= 0 then sdl.b2d_sdl_grab(handle(), on and true or false) end end
function m.isGrabbed() return E.window ~= 0 and sdl.b2d_sdl_grabbed(handle()) end
function m.setRelativeMode(on) return E.window ~= 0 and sdl.b2d_sdl_relative(handle(), on and true or false) end
function m.getRelativeMode() return E.window ~= 0 and sdl.b2d_sdl_is_relative(handle()) end
function m.isCursorSupported() return sdl.b2d_sdl_cursor_default() ~= nil end
local Cursor = N.class 'Cursor'
function Cursor:getType() return self.kind end
local shapes = { arrow = 0, ibeam = 1, wait = 2, crosshair = 3, waitarrow = 4, sizenwse = 5, sizenesw = 6, sizewe = 7, sizens = 8, sizeall = 9, no = 10, hand = 11 }
local known, current = {}, nil
function m.getSystemCursor(name)
	if not known[name] then
		known[name] = setmetatable({ kind = name, h = sdl.b2d_sdl_cursor(shapes[name] or error("Invalid cursor type '" .. tostring(name) .. "'", 2)) }, Cursor)
	end
	return known[name]
end
function m.newCursor(data, hx, hy)
	if type(data) == 'string' then data = N.use 'image'.newImageData(data) end
	local w, h = data:getDimensions()
	local s = sdl.b2d_sdl_surface(w, h, 0x16762004, ffi.cast('void *', data.b.data), w * 4)
	local c = sdl.b2d_sdl_cursor_image(s, hx or 0, hy or 0)
	sdl.b2d_sdl_surface_free(s)
	return setmetatable({ kind = 'image', h = ffi.gc(c, sdl.b2d_sdl_cursor_free) }, Cursor)
end
function m.setCursor(c) current = c sdl.b2d_sdl_cursor_set(c and c.h or sdl.b2d_sdl_cursor_default()) end
function m.getCursor() return current end
return m
