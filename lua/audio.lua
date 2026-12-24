-- love.audio: sources are blocks that the mixer in src/audio.blood reads.
local N = ...
local ffi, api, addr, root = N.ffi, N.api, N.addr, N.root
local sound = N.use 'sound'
local a = {}
local Source = N.class 'Source'
local floor, max, cos, acos = math.floor, math.max, math.cos, math.acos
a._ok = api.audio_open(root) ~= 0
local m = ffi.cast('b2d_Mixer *', root.audio)

-- A playing source must not be collected, whether or not the game holds on to it.
local alive, since = {}, 0
local function sweep()
	since = 0
	for s in pairs(alive) do if s.s.state == 0 then alive[s] = nil end end
end

local function free(p) api.source_free(m, addr(p)) end
local kinds = { static = 0, stream = 1, queue = 2 }
local function wrap(o, kind, blob, decoder, channels, rate)
	o.kind = kind
	o.s = ffi.gc(ffi.cast('b2d_Source *', api.source_new(kinds[kind], blob, decoder, channels, rate)), free)
	return setmetatable(o, Source)
end
--- A second handle on the same block, since the game may release its own.
local function hold(d)
	api.blob_keep(addr(d.b))
	return N.adopt(addr(d.b), getmetatable(d), { p = d.p, count = d.count, wide = d.wide })
end
local function from_data(d)
	if d.b.bits == 8 then
		local w = sound.newSoundData(d.count, d.b.rate, 16, d.wide)
		for i = 0, d.count * d.wide - 1 do w.p[i] = (d.p[i] - 128) * 256 end
		d = w
	end
	return wrap({ sound = hold(d) }, 'static', addr(d.b), 0, d.wide, d.b.rate)
end
local function from_file(blob)
	local d = ffi.cast('b2d_Decoder *', ffi.C.b2d_calloc(1, ffi.sizeof 'b2d_Decoder'))
	if api.decoder_open(d, blob.b, addr(blob.b)) ~= 0 then
		ffi.C.b2d_cfree(d)
		error('Could not open the sound: b2d reads WAV, Ogg Vorbis, MP3 and FLAC.', 3)
	end
	local s = wrap({ file = blob, d = d }, 'stream', 0, addr(d), d.channels, d.rate)
	return s
end
ffi.cdef 'void *b2d_calloc(size_t, size_t) __asm__("calloc"); void b2d_cfree(void *) __asm__("free");'

function a.newSource(src, kind)
	if type(src) == 'table' and src._name == 'SoundData' then return from_data(src) end
	if kind ~= 'static' and kind ~= 'stream' then
		error(kind and ("Invalid source type '%s', expected one of: 'static', 'stream', 'queue'"):format(tostring(kind)) or 'Source type is not specified: use "static" or "stream".', 2)
	end
	if type(src) == 'table' and src._name == 'Decoder' then
		if kind == 'static' then return from_data(N.decode_all(src.d)) end
		return from_file(hold(src.blob))
	end
	if kind == 'static' then return from_data(sound.newSoundData(src)) end
	if type(src) == 'table' and src._data then return from_file(hold(src)) end
	return from_file(N.bytes((N.contents(src, 'newSource'))))
end
function a.newQueueableSource(rate, bits, channels, buffers)
	if bits ~= 8 and bits ~= 16 then error(bits .. '-bit sound is not supported', 2) end
	local s = wrap({ bits = bits, room = math.min(buffers or 8, 64) }, 'queue', 0, 0, channels, rate)
	return s
end

function Source:_free() alive[self] = nil ffi.gc(self.s, nil) free(self.s) end
function Source:clone()
	local o
	if self.kind == 'static' then o = from_data(self.sound)
	elseif self.kind == 'stream' then o = from_file(self.file)
	else o = a.newQueueableSource(self.s.rate, self.bits, self.s.channels, self.room) end
	local s, t = self.s, o.s
	for _, k in ipairs { 'looping', 'relative', 'volume', 'pitch', 'least', 'most', 'x', 'y', 'z', 'vx', 'vy', 'vz', 'dx', 'dy', 'dz', 'cone_in', 'cone_out',
		'cone_volume', 'cone_high', 'near', 'far', 'rolloff', 'filter', 'filter_volume', 'filter_low', 'filter_high' } do t[k] = s[k] end
	for i = 0, 3 do t.send[i], t.send_filter[i], t.send_low[i], t.send_high[i] = s.send[i], s.send_filter[i], s.send_low[i], s.send_high[i] end
	o.filter, o.effects = self.filter, self.effects and { unpack(self.effects) }
	if self.effects then o.effects = {} for k, v in pairs(self.effects) do o.effects[k] = v end end
	return o
end
function Source:play()
	since = since + 1
	if since > 64 then sweep() end
	alive[self] = true
	return api.source_play(m, self.s, addr(self.s)) ~= 0
end
function Source:stop() api.source_halt(m, self.s, 0) end
function Source:pause() if self.s.state == 1 then api.source_halt(m, self.s, 1) end end
function Source:isPlaying() return self.s.state == 1 end
function Source:isPaused() local v = self.s.state return v == 2 or v == 4 end
function Source:isStopped() local v = self.s.state return v == 0 or v == 3 end
function Source:setVolume(v) self.s.volume = v end
function Source:getVolume() return self.s.volume end
function Source:setPitch(v)
	if v ~= v or v <= 0 or v == math.huge then error('Pitch has to be a positive finite number!', 2) end
	self.s.pitch = v
end
function Source:getPitch() return self.s.pitch end
function Source:setLooping(on)
	if self.kind == 'queue' then error('Queueable Sources can not be looped.', 2) end
	self.s.looping = on and 1 or 0
end
function Source:isLooping() return self.s.looping ~= 0 end
function Source:seek(t, u) api.source_seek(m, self.s, floor(u == 'samples' and t or t * self.s.rate)) end
function Source:tell(u) local n = tonumber(api.source_tell(m, self.s)) return u == 'samples' and floor(n) or n / self.s.rate end
function Source:getDuration(u)
	local n = self.kind == 'static' and tonumber(self.s.frames) or self.d and tonumber(self.d.frames) or 0
	if n < 0 then return -1 end
	return u == 'samples' and n or n / self.s.rate
end
function Source:getType() return self.kind end
function Source:getChannelCount() return self.s.channels end
Source.getChannels = Source.getChannelCount
local function mono(s) if s.s.channels > 1 then error('This spatial audio functionality is only available for mono Sources. Ensure the Source is not multi-channel before calling this function.', 3) end end
function Source:setPosition(x, y, z) mono(self) local s = self.s s.x, s.y, s.z = x, y, z or 0 end
function Source:getPosition() mono(self) local s = self.s return s.x, s.y, s.z end
function Source:setVelocity(x, y, z) mono(self) local s = self.s s.vx, s.vy, s.vz = x, y, z or 0 end
function Source:getVelocity() mono(self) local s = self.s return s.vx, s.vy, s.vz end
function Source:setDirection(x, y, z) mono(self) local s = self.s s.dx, s.dy, s.dz = x, y, z or 0 end
function Source:getDirection() mono(self) local s = self.s return s.dx, s.dy, s.dz end
function Source:setCone(inner, outer, volume, high)
	mono(self)
	local s = self.s
	s.cone_in, s.cone_out, s.cone_volume, s.cone_high = cos(inner / 2), cos(outer / 2), volume or 0, high or 1
end
function Source:getCone() mono(self) local s = self.s return acos(s.cone_in) * 2, acos(s.cone_out) * 2, s.cone_volume, s.cone_high end
function Source:setRelative(on) mono(self) self.s.relative = on and 1 or 0 end
function Source:isRelative() mono(self) return self.s.relative ~= 0 end
function Source:setVolumeLimits(lo, hi) self.s.least, self.s.most = lo, hi end
function Source:getVolumeLimits() return self.s.least, self.s.most end
function Source:setAttenuationDistances(near, far) mono(self) self.s.near, self.s.far = near, far end
function Source:getAttenuationDistances() mono(self) return self.s.near, self.s.far end
function Source:setRolloff(v) mono(self) self.s.rolloff = v end
function Source:getRolloff() mono(self) return self.s.rolloff end
function Source:setAirAbsorption(v) mono(self) self.air = v end
function Source:getAirAbsorption() mono(self) return self.air or 0 end
local filters = N.enum('filter type', { 'lowpass', 'highpass', 'bandpass' }, 1)
function Source:setFilter(t)
	self.filter = t or nil
	local s = self.s
	if not t then s.filter = 0 return true end
	s.filter_volume, s.filter_low, s.filter_high = t.volume or 1, t.lowgain or 1, t.highgain or 1
	s.filter = filters[t.type]
	return true
end
function Source:getFilter() return self.filter end
function Source:getFreeBufferCount() return self.room - self.s.waiting end
function Source:queue(d, offset, n, rate, bits, channels)
	if self.kind ~= 'queue' then error('Only queueable Sources can be queued with sound data.', 2) end
	if type(d) ~= 'table' or not d._data then N.bad(1, 'queue', 'Data', d) end
	if rate == nil and d._name == 'SoundData' then rate, bits, channels = d.b.rate, d.b.bits, d.wide end
	if rate ~= self.s.rate or bits ~= self.bits or channels ~= self.s.channels then error('Queued sound data must have same format as sound Source.', 2) end
	if self.s.waiting >= self.room then return false end
	offset, n = offset or 0, n or d:getSize() - (offset or 0)
	local at = d.b.data + offset
	if bits == 8 then
		local from, wide = ffi.cast('uint8_t *', at), ffi.new('int16_t[?]', n)
		for i = 0, n - 1 do wide[i] = (from[i] - 128) * 256 end
		return api.source_queue(m, self.s, addr(wide), n * 2) ~= 0
	end
	return api.source_queue(m, self.s, at, n) ~= 0
end

-- Scene effects: four slots. For the simple ones, their settings in the order of
-- `p` in src/audio.blood: name, default, least and most, which are OpenAL's.
local slots, settings = {}, {}
local waves = { sine = 0, triangle = 1, sawtooth = 2, square = 3 }
local simple = {
	chorus = { 2, wave = 'triangle', { 'rate', 1.1, 0, 10 }, { 'depth', 0.1, 0, 1 }, { 'feedback', 0.25, -1, 1 }, { 'delay', 0.016, 0, 0.016 }, { 'phase', 90, -180, 180, 1 / 360 } },
	flanger = { 2, wave = 'triangle', { 'rate', 0.27, 0, 10 }, { 'depth', 1, 0, 1 }, { 'feedback', -0.5, -1, 1 }, { 'delay', 0.002, 0, 0.004 }, { 'phase', 0, -180, 180, 1 / 360 } },
	distortion = { 3, gain = { 0.05, 0.01, 1 }, { 'edge', 0.2, 0, 1 }, { 'lowcut', 8000, 80, 24000 }, { 'center', 3600, 80, 24000 }, { 'bandwidth', 3600, 80, 24000 } },
	ringmodulator = { 4, wave = 'sine', { 'frequency', 440, 0, 8000 }, { 'highcut', 800, 0, 24000 } },
	compressor = { 5, { 'enable', true } },
	equalizer = { 6, { 'lowgain', 1, 0.126, 7.943 }, { 'lowcut', 200, 50, 800 }, { 'lowmidgain', 1, 0.126, 7.943 }, { 'lowmidfrequency', 500, 200, 3000 }, { 'lowmidbandwidth', 1, 0.01, 1 },
		{ 'highmidgain', 1, 0.126, 7.943 }, { 'highmidfrequency', 3000, 1000, 8000 }, { 'highmidbandwidth', 1, 0.01, 1 }, { 'highgain', 1, 0.126, 7.943 }, { 'highcut', 6000, 4000, 16000 } },
}
local types = N.enum('effect type', { 'reverb', 'chorus', 'distortion', 'echo', 'flanger', 'ringmodulator', 'compressor', 'equalizer' })
local known = {
	reverb = { gain = 1, highgain = 1, density = 1, diffusion = 1, decaytime = 1, decayhighratio = 1, earlygain = 1, earlydelay = 1, lategain = 1, latedelay = 1, roomrolloff = 1, airabsorption = 1, highlimit = true },
	echo = { delay = 1, tapdelay = 1, damping = 1, feedback = 1, spread = 1 },
}
for name, kind in pairs(simple) do
	local k = { gain = kind.gain and 1, waveform = kind.wave and 'sine' }
	for i = 2, #kind do k[kind[i][1]] = kind[i][2] end
	known[name] = k
end
--- Complain about settings that this type does not have, as LÖVE does.
local function check(t)
	if t.type == nil then error('Effect type not specificed.', 3) end
	local _ = types[t.type]
	for k, v in pairs(t) do
		local want = k == 'volume' and 1 or known[t.type][k]
		if k ~= 'type' then
			if want == nil then error(("Invalid '%s' Effect parameter: %s"):format(t.type, tostring(k)), 3) end
			want = type(want)
			if type(v) ~= want and not (want == 'number' and tonumber(v)) then
				error(('Bad parameter type for %s %s: %s expected, got %s'):format(t.type, k, want, type(v)), 3)
			end
			if want == 'string' and not waves[v] then error(("Invalid waveform type: '%s'"):format(v), 3) end
		end
	end
end
function a.setEffect(name, t)
	if not t then
		local i = slots[name]
		if not i then return false end
		api.effect_free(m, i)
		slots[name], settings[name] = nil, nil
		return true
	end
	check(t)
	local kind = simple[t.type]
	local i = slots[name]
	if not i then
		local used = {}
		for _, v in pairs(slots) do used[v] = true end
		for k = 0, 3 do if not used[k] then i = k break end end
		if not i then return false end
	end
	local f = ffi.cast('b2d_Effect *', api.effect_new(m, i))
	local function v(x, default, lo, hi) x = tonumber(x or default) return x < lo and lo or x > hi and hi or x end
	if t.type == 'reverb' then
		f.gain, f.high = v(t.gain, 0.32, 0, 1) * (t.volume or 1), v(t.highgain, 0.89, 0, 1)
		f.early, f.early_delay = v(t.earlygain, 0.05, 0, 3.16), v(t.earlydelay, 0.007, 0, 0.3)
		f.late, f.late_delay = v(t.lategain, 1.26, 0, 10), v(t.latedelay, 0.011, 0, 0.1)
		f.decay, f.decay_high, f.spread = v(t.decaytime, 1.49, 0.1, 20), v(t.decayhighratio, 0.83, 0.1, 2), v(t.density, 1, 0, 1)
		f.kind = 0
	elseif kind then
		-- OpenAL plays these as if they came from the front, which is this loud on each side.
		f.gain = (t.volume or 1) * (kind.gain and v(t.gain, unpack(kind.gain)) or 1) * (kind[1] > 2 and 0.5957 or 1)
		f.wave = waves[t.waveform] or waves[kind.wave] or 0
		for i = 2, #kind do
			local k = kind[i]
			local x = t[k[1]]
			if x == nil then x = k[2] end
			f.p[i - 2] = type(x) == 'boolean' and (x and 1 or 0) or v(x, k[2], k[3], k[4]) * (k[5] or 1)
		end
		f.kind = kind[1]
	else
		f.gain, f.early_delay, f.late_delay = (t.volume or 1) * 0.5, v(t.delay, 0.1, 0, 0.207), v(t.tapdelay, 0.1, 0, 0.13)
		f.decay_high, f.decay, f.spread = v(t.damping, 0.5, 0, 0.99), v(t.feedback, 0.5, 0, 0.99), v(t.spread, -1, -1, 1)
		f.kind = 1
	end
	slots[name], settings[name] = i, t
	return true
end
function a.getEffect(name) return settings[name] end
function a.getActiveEffects() local out = {} for n in pairs(slots) do out[#out + 1] = n end return out end
function a.getMaxSceneEffects() return 4 end
function a.getMaxSourceEffects() return 4 end
function a.isEffectsSupported() return a._ok end
function Source:setEffect(name, how)
	local i = slots[name]
	self.effects = self.effects or {}
	if how == false then
		self.effects[name] = nil
		if i then self.s.send[i] = 0 end
		return true
	end
	if not i then return false end
	self.effects[name] = how == nil and true or how
	local s = self.s
	if type(how) == 'table' then
		s.send[i], s.send_filter[i], s.send_low[i], s.send_high[i] = how.volume or 1, filters[how.type], how.lowgain or 1, how.highgain or 1
	else
		s.send[i], s.send_filter[i] = 1, 0
	end
	return true
end
function Source:getEffect(name)
	local v = self.effects and self.effects[name]
	if not v then return false end
	return true, type(v) == 'table' and v or nil
end
function Source:getActiveEffects() local out = {} for n in pairs(self.effects or {}) do out[#out + 1] = n end return out end

function a.play(s, ...)
	if s._name then
		local ok = true
		for _, v in ipairs { s, ... } do ok = v:play() and ok end
		return ok
	end
	return a.play(unpack(s))
end
function a.stop(s, ...)
	if s == nil then for v in pairs(alive) do v:stop() end return end
	for _, v in ipairs(s._name and { s, ... } or s) do v:stop() end
end
function a.pause(s, ...)
	if s == nil then
		local out = {}
		for v in pairs(alive) do if v:isPlaying() then v:pause() out[#out + 1] = v end end
		return out
	end
	for _, v in ipairs(s._name and { s, ... } or s) do v:pause() end
end
function a.getActiveSourceCount() local n = 0 for s in pairs(alive) do if s:isPlaying() then n = n + 1 end end return n end
a.getSourceCount = a.getActiveSourceCount
function a.setVolume(v) m.volume = v end
function a.getVolume() return m.volume end
function a.setPosition(x, y, z) m.x, m.y, m.z = x, y, z or 0 end
function a.getPosition() return m.x, m.y, m.z end
function a.setVelocity(x, y, z) m.vx, m.vy, m.vz = x, y, z or 0 end
function a.getVelocity() return m.vx, m.vy, m.vz end
function a.setOrientation(fx, fy, fz, ux, uy, uz) m.front_x, m.front_y, m.front_z, m.up_x, m.up_y, m.up_z = fx, fy, fz, ux, uy, uz end
function a.getOrientation() return m.front_x, m.front_y, m.front_z, m.up_x, m.up_y, m.up_z end
function a.setDopplerScale(v) m.doppler = v end
function a.getDopplerScale() return m.doppler end
local meter = 1
function a.setMeter(v) meter = v end
function a.getMeter() return meter end
local models = N.enum('distance model', { 'none', 'inverse', 'inverseclamped', 'linear', 'linearclamped', 'exponent', 'exponentclamped' })
function a.setDistanceModel(n) m.model = models[n] end
function a.getDistanceModel() return models.names[m.model] end

-- Recording. Devices are known by name, and each has one object for as long as it is there.
local Recorder = N.class 'RecordingDevice'
local recorders = {}
local DEFAULT = 0xFFFFFFFE
function a.getRecordingDevices()
	local list = ffi.new 'uint64_t[1]'
	local n = api.recorders(addr(list))
	local ids, out, now = ffi.cast('uint32_t *', list[0]), {}, {}
	local function add(id)
		local p = api.recorder_name(id)
		if p == 0 then return end
		local name = ffi.string(ffi.cast('const char *', p))
		if now[name] then return end
		now[name] = recorders[name] or setmetatable({ name = name, samples = 8192, rate = 8000, bits = 16, channels = 1 }, Recorder)
		now[name].id = id
		out[#out + 1] = now[name]
	end
	if n > 0 then
		add(DEFAULT)
		for i = 0, n - 1 do add(ids[i]) end
	end
	if ids ~= nil then ffi.C.b2d_cfree(ids) end
	recorders = now
	return out
end
local function finish(self)
	if self.stream then ffi.gc(self.keep, nil) api.record_end(self.stream) self.stream, self.keep = nil, nil end
end
function Recorder:_free() finish(self) end
function Recorder:start(samples, rate, bits, channels)
	if samples == nil then samples, rate, bits, channels = self.samples, self.rate, self.bits, self.channels
	else samples, rate, bits, channels = floor(samples), floor(rate or 8000), floor(bits or 16), floor(channels or 1) end
	if bits ~= 8 and bits ~= 16 or channels < 1 or channels > 2 then
		error(('Recording %d channels with %d bits per sample is not supported.'):format(channels, bits), 2)
	end
	if samples <= 0 then error('Invalid number of samples.', 2) end
	if rate <= 0 then error('Invalid sample rate.', 2) end
	finish(self)
	local s = api.record(self.id, bits, channels, rate)
	if s == 0 then return false end
	self.stream, self.samples, self.rate, self.bits, self.channels = s, samples, rate, bits, channels
	self.keep = ffi.gc(ffi.new 'char[1]', function() api.record_end(s) end)
	return true
end
function Recorder:getSampleCount()
	if not self.stream then return 0 end
	return math.min(floor(api.recorded(self.stream) / (self.channels * self.bits / 8)), self.samples)
end
function Recorder:getData()
	local n = self:getSampleCount()
	if n == 0 then return nil end
	local d = sound.newSoundData(n, self.rate, self.bits, self.channels)
	api.record_take(self.stream, d.b.data, tonumber(d.b.size), n == self.samples and 1 or 0)
	return d
end
function Recorder:stop() local d = self:getData() finish(self) return d end
function Recorder:getSampleRate() return self.rate end
function Recorder:getBitDepth() return self.bits end
function Recorder:getChannelCount() return self.channels end
Recorder.getChannels = Recorder.getChannelCount
function Recorder:getName() return self.name end
function Recorder:isRecording() return self.stream ~= nil end
function a.setMixWithSystem() return false end
return a
