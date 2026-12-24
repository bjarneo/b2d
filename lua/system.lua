-- love.system
local N = ...
N.sdl = N.sdl or N.load 'sdl'
local ffi, sdl = N.ffi, N.sdl
local s = {}
function s.getOS() return 'Linux' end
function s.getProcessorCount() return sdl.b2d_sdl_cores() end
function s.setClipboardText(t) sdl.b2d_sdl_clip_set(t) end
function s.getClipboardText() local p = sdl.b2d_sdl_clip_get() local t = ffi.string(p) sdl.b2d_sdl_free(p) return t end
function s.openURL(url) return sdl.b2d_sdl_url(url) end
function s.vibrate() end
function s.hasBackgroundMusic() return false end
function s.getPowerInfo()
	local secs, pct = ffi.new 'int[1]', ffi.new 'int[1]'
	local v = sdl.b2d_sdl_power(secs, pct)
	return ({ 'battery', 'nobattery', 'charging', 'charged' })[v] or 'unknown', pct[0] >= 0 and pct[0] or nil, secs[0] >= 0 and secs[0] or nil
end
return s
