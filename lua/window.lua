-- love.window
local N = ...
local ffi, api, E = N.ffi, N.api, N.E
N.sdl = N.sdl or N.load 'sdl'
local sdl = N.sdl
local w = {}
local title, icon = 'Untitled', nil
local mode = { fullscreen = false, fullscreentype = 'desktop', vsync = 1, msaa = 0, stencil = true, depth = 0, resizable = false,
	borderless = false, centered = true, display = 1, minwidth = 1, minheight = 1, highdpi = false, usedpiscale = true, refreshrate = 0 }
assert(sdl.b2d_sdl_init(0x20), 'Cannot start SDL video')

local function handle() return ffi.cast('void *', E.window) end
local function displays()
	local n = ffi.new 'int[1]'
	local list = sdl.b2d_sdl_displays(n)
	local out = {}
	for i = 0, n[0] - 1 do out[i + 1] = list[i] end
	sdl.b2d_sdl_free(list)
	return out
end
local function display_id(i) local d = displays() return d[i or 1] or d[1] or 0 end

function w.setVSync(v)
	v = v == true and 1 or v == false and 0 or v
	if not sdl.b2d_sdl_interval(v) and v == -1 then sdl.b2d_sdl_interval(1) end
	local got = ffi.new 'int[1]'
	mode.vsync = sdl.b2d_sdl_get_interval(got) and got[0] or v
end
function w.getVSync() return mode.vsync end

-- SDL's offscreen driver never resizes the picture of a window, so tests get a new window.
local function offscreen() return ffi.string(sdl.b2d_sdl_driver()) == 'offscreen' end
local function again(w, h) if w ~= E.ww or h ~= E.wh then api.window_again(E, N.addr(title), w, h, 0) end end
local function set_fullscreen(on, kind, width, height)
	if offscreen() then
		local d = sdl.b2d_sdl_desktop(display_id(mode.display))
		if on and kind ~= 'exclusive' and d ~= nil then again(d.w, d.h) else again(mode.asked_w, mode.asked_h) end
		return true
	end
	if on and kind == 'exclusive' then
		local n = ffi.new 'int[1]'
		local list = sdl.b2d_sdl_modes(display_id(mode.display), n)
		local best
		for i = 0, n[0] - 1 do if list[i].w == width and list[i].h == height then best = best or list[i] end end
		sdl.b2d_sdl_fullscreen_mode(handle(), best or (n[0] > 0 and list[0] or nil))
		sdl.b2d_sdl_free(list)
	else
		sdl.b2d_sdl_fullscreen_mode(handle(), nil)
	end
	local ok = sdl.b2d_sdl_fullscreen(handle(), on and true or false)
	sdl.b2d_sdl_sync(handle())
	return ok
end

function w.setMode(width, height, settings)
	settings = settings or {}
	for k, v in pairs(settings) do if mode[k] ~= nil or k == 'x' or k == 'y' then mode[k] = v end end
	for _, k in ipairs { 'fullscreen', 'resizable', 'borderless', 'highdpi' } do mode[k] = settings[k] and true or false end
	mode.vsync = settings.vsync == nil and 1 or settings.vsync == true and 1 or settings.vsync == false and 0 or settings.vsync
	mode.display = settings.display or mode.display
	if width == 0 or height == 0 then
		local d = sdl.b2d_sdl_desktop(display_id(mode.display))
		if d ~= nil then width, height = d.w, d.h end
	end
	mode.asked_w, mode.asked_h = width, height
	if E.window == 0 then
		local flags = (mode.resizable and 0x20 or 0) + (mode.borderless and 0x10 or 0) + (mode.highdpi and 0x2000 or 0)
		local stencil = settings.stencil ~= false and 8 or 0
		local depth = type(settings.depth) == 'number' and settings.depth or settings.depth and 24 or 0
		if api.window_open(E, N.addr(title), width, height, flags, mode.msaa or 0, depth, stencil, os.getenv 'B2D_DEBUG' and 1 or 0) ~= 0 then
			error('Could not create window: ' .. N.failure(), 2)
		end
		N.window_stencil = stencil > 0
		E.visible = 1
		sdl.b2d_sdl_text_on(handle())
		if N.graphics_open then
			local s = {}
			for k, v in pairs { vendor = 0x1F00, renderer = 0x1F01, version = 0x1F02 } do s[k] = ffi.string(ffi.cast('const char *', api.gl_string(v))) end
			N.graphics_open(s)
		end
	elseif offscreen() then again(width, height)
	else
		if love.graphics and love.graphics.getCanvas() then
			error('love.window.setMode cannot be called while a Canvas is active in love.graphics.', 2)
		end
		if not mode.fullscreen then set_fullscreen(false) end
		sdl.b2d_sdl_resizable(handle(), mode.resizable)
		sdl.b2d_sdl_bordered(handle(), not mode.borderless)
		sdl.b2d_sdl_resize(handle(), width, height)
		sdl.b2d_sdl_sync(handle())
	end
	sdl.b2d_sdl_least(handle(), math.max(mode.minwidth or 1, 1), math.max(mode.minheight or 1, 1))
	if mode.fullscreen then set_fullscreen(true, mode.fullscreentype, width, height)
	elseif settings.x or settings.y then
		sdl.b2d_sdl_move(handle(), settings.x or 0, settings.y or 0)
	end
	w.setVSync(mode.vsync)
	if icon then w.setIcon(icon) end
	api.window_sized(E)
	return true
end
function w.updateMode(width, height, settings)
	local merged = {}
	for k, v in pairs(mode) do merged[k] = v end
	merged.x, merged.y = nil, nil
	for k, v in pairs(settings or {}) do merged[k] = v end
	return w.setMode(width, height, merged)
end
function w.getMode()
	local out = {}
	for k, v in pairs(mode) do out[k] = v end
	out.asked_w, out.asked_h = nil, nil
	if E.window ~= 0 then
		local d = sdl.b2d_sdl_mode(sdl.b2d_sdl_display(handle()))
		out.refreshrate = d ~= nil and math.floor(d.rate + 0.5) or 0
		local x, y = ffi.new 'int[1]', ffi.new 'int[1]'
		sdl.b2d_sdl_position(handle(), x, y)
		out.x, out.y = x[0], y[0]
	end
	return E.ww, E.wh, out
end
function w.isOpen() return E.window ~= 0 end
function w.close() end
function w.setTitle(t) title = tostring(t) if E.window ~= 0 then sdl.b2d_sdl_title(handle(), title) end end
function w.getTitle() return title end
function w.setFullscreen(on, kind)
	if E.window == 0 then return false end
	mode.fullscreen, mode.fullscreentype = on and true or false, kind or mode.fullscreentype
	local ok = set_fullscreen(on, mode.fullscreentype, mode.asked_w, mode.asked_h)
	api.window_sized(E)
	return ok
end
function w.getFullscreen() return mode.fullscreen, mode.fullscreentype end
function w.getFullscreenModes(i)
	local n = ffi.new 'int[1]'
	local list, out, seen = sdl.b2d_sdl_modes(display_id(i), n), {}, {}
	for k = 0, n[0] - 1 do
		local key = list[k].w .. 'x' .. list[k].h
		if not seen[key] then seen[key] = true out[#out + 1] = { width = list[k].w, height = list[k].h } end
	end
	sdl.b2d_sdl_free(list)
	return out
end
function w.getDesktopDimensions(i)
	local d = sdl.b2d_sdl_desktop(display_id(i))
	if d == nil then return 0, 0 end
	return d.w, d.h
end
function w.getDisplayCount() return #displays() end
function w.getDisplayName(i) return ffi.string(sdl.b2d_sdl_display_name(display_id(i))) end
function w.getDisplayOrientation() return 'landscape' end
function w.getPosition()
	local x, y = ffi.new 'int[1]', ffi.new 'int[1]'
	sdl.b2d_sdl_position(handle(), x, y)
	return x[0], y[0], mode.display
end
function w.setPosition(x, y) sdl.b2d_sdl_move(handle(), x, y) end
function w.getSafeArea()
	local r = ffi.new 'b2d_Rect'
	sdl.b2d_sdl_safe(handle(), r)
	return r.x, r.y, r.w, r.h
end
function w.setIcon(data)
	icon = data
	if E.window == 0 then return true end
	local iw, ih = data:getDimensions()
	local s = sdl.b2d_sdl_surface(iw, ih, 0x16762004, ffi.cast('void *', data.b.data), iw * 4)
	local ok = sdl.b2d_sdl_icon(handle(), s)
	sdl.b2d_sdl_surface_free(s)
	return ok
end
function w.getIcon() return icon end
local function flag(bit) return E.window ~= 0 and math.floor(tonumber(sdl.b2d_sdl_flags(handle())) / bit) % 2 == 1 end
function w.isMinimized() return flag(0x40) end
function w.isMaximized() return flag(0x80) end
function w.hasFocus() return flag(0x200) end
function w.hasMouseFocus() return flag(0x400) end
function w.isVisible() return not flag(0x8) and E.visible ~= 0 end
function w.minimize() sdl.b2d_sdl_minimize(handle()) end
function w.maximize() sdl.b2d_sdl_maximize(handle()) end
function w.restore() sdl.b2d_sdl_restore(handle()) end
function w.requestAttention(continuous) sdl.b2d_sdl_flash(handle(), continuous and 1 or 2) end
function w.setDisplaySleepEnabled(on) if on then sdl.b2d_sdl_saver_on() else sdl.b2d_sdl_saver_off() end end
function w.isDisplaySleepEnabled() return sdl.b2d_sdl_saver() end
function w.getDPIScale() return 1 end
function w.getNativeDPIScale() return 1 end
function w.toPixels(...) return ... end
function w.fromPixels(...) return ... end
function w.showMessageBox(heading, message, a, b, c)
	local buttons, kind = { 'OK' }, a
	if type(a) == 'table' then buttons, kind = a, b end
	local list = ffi.new('b2d_Button[?]', #buttons)
	local keep = {}
	for i, t in ipairs(buttons) do
		keep[i] = tostring(t)
		list[i - 1].text, list[i - 1].id = keep[i], i
		list[i - 1].flags = (i == (buttons.enterbutton or 1) and 1 or 0) + (i == buttons.escapebutton and 2 or 0)
	end
	local box = ffi.new 'b2d_Box'
	box.flags = ({ error = 0x10, warning = 0x20, info = 0x40 })[kind or 'info'] or 0x40
	box.title, box.message, box.n, box.buttons = heading, message, #buttons, list
	if E.window ~= 0 then box.window = handle() end
	local hit = ffi.new 'int[1]'
	local ok = sdl.b2d_sdl_box(box, hit)
	if type(a) == 'table' then return hit[0] end
	return ok
end
w._handle = handle
return w
