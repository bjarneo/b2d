-- love.sound
local N = ...
local ffi, api, addr = N.ffi, N.api, N.addr
N.use 'data'
local s = {}
local SoundData, Decoder = N.class('SoundData', N.Data), N.class 'Decoder'
N.data_kinds[3] = SoundData
local floor = math.floor

local function ready(o)
	local b = o.b
	o.wide, o.count = b.channels, tonumber(b.size) / (b.channels * b.bits / 8)
	o.p = ffi.cast(b.bits == 16 and 'int16_t *' or 'uint8_t *', b.data)
	return o
end
SoundData._ready = ready
local function make(count, rate, bits, channels)
	local o = N.adopt(N.blob(3, count * channels * bits / 8), SoundData)
	o.b.rate, o.b.bits, o.b.channels = rate, bits, channels
	if bits == 8 then ffi.fill(ffi.cast('void *', o.b.data), tonumber(o.b.size), 128) end
	return ready(o)
end

function N.decoder(src, fn)
	local bytes, name = N.contents(src, fn)
	local blob = type(src) == 'table' and src._data and src or N.bytes(bytes)
	local d = ffi.new 'b2d_Decoder'
	if api.decoder_open(d, blob.b, addr(blob.b)) ~= 0 then
		error(('Could not open file %s: b2d reads WAV, Ogg Vorbis, MP3 and FLAC.'):format(name), 3)
	end
	return ffi.gc(d, api.decoder_close), blob
end
function s.newDecoder(src, size)
	local d, blob = N.decoder(src, 'newDecoder')
	return setmetatable({ d = d, blob = blob, size = size or 16384 }, Decoder)
end
function Decoder:decode()
	local d = self.d
	local o = make(floor(self.size / (d.channels * 2)), d.rate, 16, d.channels)
	local n = tonumber(api.decoder_read(d, o.b.data, o.count))
	if n == 0 then return nil end
	o.b.size = n * d.channels * 2
	return ready(o)
end
function Decoder:seek(t) api.decoder_seek(self.d, floor(t * self.d.rate)) end
function Decoder:getChannelCount() return self.d.channels end
Decoder.getChannels = Decoder.getChannelCount
function Decoder:getBitDepth() return 16 end
function Decoder:getSampleRate() return self.d.rate end
function Decoder:getDuration() local n = tonumber(self.d.frames) return n < 0 and -1 or n / self.d.rate end
function Decoder:clone() return s.newDecoder(self.blob, self.size) end

--- Decode everything that is left.
function N.decode_all(d)
	local parts, total = {}, 0
	local room = tonumber(d.frames) > 0 and tonumber(d.frames - d.pos) or 65536
	while room > 0 do
		local buf = ffi.new('int16_t[?]', room * d.channels)
		local n = tonumber(api.decoder_read(d, addr(buf), room))
		if n == 0 then break end
		parts[#parts + 1] = { buf, n }
		total = total + n
		room = math.max(room - n, 65536)
	end
	local o = make(math.max(total, 1), d.rate, 16, d.channels)
	local at = 0
	for _, p in ipairs(parts) do
		ffi.copy(o.p + at, p[1], p[2] * d.channels * 2)
		at = at + p[2] * d.channels
	end
	return o
end
function s.newSoundData(a, rate, bits, channels)
	if type(a) == 'number' then
		rate, bits, channels = rate or 44100, bits or 16, channels or 2
		if a <= 0 then error('Invalid sample count: ' .. a, 2) end
		if bits ~= 8 and bits ~= 16 then error('Invalid bit depth: ' .. tostring(bits), 2) end
		return make(a, rate, bits, channels)
	end
	return N.decode_all(type(a) == 'table' and a._name == 'Decoder' and a.d or (N.decoder(a, 'newSoundData')))
end
function SoundData:getChannelCount() return self.wide end
SoundData.getChannels = SoundData.getChannelCount
function SoundData:getBitDepth() return self.b.bits end
function SoundData:getSampleRate() return self.b.rate end
function SoundData:getSampleCount() return self.count end
function SoundData:getDuration() return self.count / self.b.rate end
function SoundData:clone() return ready(N.Data.clone(self)) end
local function place(o, i, channel)
	if channel then
		if channel < 1 or channel > o.wide then error('Attempt to use out-of-range channel!', 3) end
		i = i * o.wide + channel - 1
	end
	if i < 0 or i >= o.count * o.wide then error('Attempt to use out-of-range sample!', 3) end
	return i
end
function SoundData:getSample(i, channel)
	i = place(self, floor(i), channel)
	if self.b.bits == 16 then return self.p[i] / 32767 end
	return (self.p[i] - 128) / 127
end
function SoundData:setSample(i, channel, v)
	if v == nil then channel, v = nil, channel end
	i = place(self, floor(i), channel)
	if self.b.bits == 16 then self.p[i] = v * 32767 else self.p[i] = v * 127 + 128 end
end
return s
