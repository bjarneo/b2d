-- love.keyboard
local N = ...
N.sdl = N.sdl or N.load 'sdl'
local ffi, sdl, E = N.ffi, N.sdl, N.E
local keys, scans = N.load 'keys'
local k = {}
local codes, scan_codes = {}, {}
for c, n in pairs(keys) do codes[n] = c end
for c, n in pairs(scans) do scan_codes[n] = c end
local state = sdl.b2d_sdl_keys(nil)
local repeats = false
local function handle() return ffi.cast('void *', E.window) end

function k._key(c) return keys[c] or 'unknown' end
function k._scan(c) return scans[c] or 'unknown' end
local function held(name)
	local c = codes[name] or error("Invalid key constant: '" .. tostring(name) .. "'", 3)
	return state[tonumber(sdl.b2d_sdl_scan_of(c, nil))]
end
function k.isDown(a, ...)
	if type(a) == 'table' then return k.isDown(unpack(a)) end
	if held(a) then return true end
	for i = 1, select('#', ...) do if held((select(i, ...))) then return true end end
	return false
end
function k.isScancodeDown(...)
	for i = 1, select('#', ...) do
		local n = select(i, ...)
		if state[scan_codes[n] or error("Invalid scancode: '" .. tostring(n) .. "'", 2)] then return true end
	end
	return false
end
function k.getKeyFromScancode(n) return keys[tonumber(sdl.b2d_sdl_key_at(scan_codes[n] or 0, 0, false))] or 'unknown' end
function k.getScancodeFromKey(n) return scans[tonumber(sdl.b2d_sdl_scan_of(codes[n] or 0, nil))] or 'unknown' end
function k.setKeyRepeat(on) repeats = on and true or false end
function k.hasKeyRepeat() return repeats end
function k.setTextInput(on, x, y, w, h)
	if E.window == 0 then return end
	if x then sdl.b2d_sdl_text_area(handle(), ffi.new('b2d_Rect', x, y, w, h), 0) end
	if on then sdl.b2d_sdl_text_on(handle()) else sdl.b2d_sdl_text_off(handle()) end
end
function k.hasTextInput() return E.window ~= 0 and sdl.b2d_sdl_text_is(handle()) end
function k.hasScreenKeyboard() return false end
function k.isModifierActive(name)
	local bit = ({ numlock = 0x1000, capslock = 0x2000, mode = 0x4000, scrolllock = 0x8000 })[name]
	return math.floor(sdl.b2d_sdl_mods() / bit) % 2 == 1
end
return k
