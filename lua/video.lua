-- love.video: streams of pictures that src/video.blood decodes.
local N = ...
local ffi, api, addr = N.ffi, N.api, N.addr
local v = {}
local Stream = N.class 'VideoStream'
local ticks = api.time

local function free(p) api.video_free(addr(p)) end
function v.newVideoStream(file)
	local bytes, name = N.contents(file, 'newVideoStream')
	local blob = N.bytes(bytes)
	local at = api.video_open(blob.b, addr(blob.b))
	if at == 0 then error('Invalid video file, video is not theora', 2) end
	return setmetatable({ v = ffi.gc(ffi.cast('b2d_Video *', at), free), at = at, name = name, clock = { pos = 0, since = 0, on = false } }, Stream)
end
function Stream:_free() ffi.gc(self.v, nil) free(self.v) self.v = nil end

-- A clock is a Source, or a table that counts for itself. Streams can share either.
local function now(c)
	if c._name then return c:tell() end
	return c.on and c.pos + ticks() - c.since or c.pos
end
local function set(c, pos, on) c.pos, c.since, c.on = pos, ticks(), on end
local function going(c) if c._name then return c:isPlaying() end return c.on end
--- Tell the decoder the time. Returns whether the clock runs.
function Stream:_sync()
	local on = going(self.clock)
	api.video_clock(self.at, now(self.clock), on and 1 or 0)
	return on
end
function Stream:setSync(other)
	if other == nil then
		local old = self.clock
		local new = {}
		set(new, now(old), going(old))
		self.clock = new
	elseif type(other) == 'table' and other._name == 'VideoStream' then self.clock = other.clock
	elseif type(other) == 'table' and other._name == 'Source' then self.clock = other
	else N.bad(1, 'setSync', 'Source or VideoStream or nil', other) end
	self:_sync()
end
function Stream:getFilename() return self.name end
function Stream:play() local c = self.clock if c._name then c:play() else set(c, now(c), true) end self:_sync() end
function Stream:pause() local c = self.clock if c._name then c:pause() else set(c, now(c), false) end self:_sync() end
function Stream:seek(t) local c = self.clock if c._name then c:seek(t) else set(c, t, c.on) end self:_sync() end
function Stream:rewind() self:seek(0) end
function Stream:tell() return now(self.clock) end
function Stream:isPlaying() return self:_sync() and self.v.eos == 0 end
return v
