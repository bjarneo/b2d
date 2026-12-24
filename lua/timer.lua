-- love.timer
local N = ...
N.sdl = N.sdl or N.load 'sdl'
local now, sdl = N.api.time, N.sdl
local t = {}
local last, delta, frames, fps, average, since = now(), 0, 0, 0, 0, now()
function t.step()
	local n = now()
	delta, last = n - last, n
	frames = frames + 1
	local span = n - since
	if span > 1 then
		fps, average = math.floor(frames / span + 0.5), span / frames
		frames, since = 0, n
	end
	return delta
end
function t.getDelta() return delta end
function t.getFPS() return fps end
function t.getAverageDelta() return average end
function t.getTime() return now() end
function t.sleep(s) if s > 0 then sdl.b2d_sdl_delay(s * 1e9) end end
return t
