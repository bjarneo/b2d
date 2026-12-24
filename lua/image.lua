-- love.image
local N = ...
local ffi, api, addr = N.ffi, N.api, N.addr
local data = N.use 'data'
local im = {}
local ImageData = N.class('ImageData', N.Data)
N.data_kinds[2] = ImageData
local floor, max, min = math.floor, math.max, math.min
local packed_files = N.load 'compressed'
N.compressed = packed_files
local band, rshift, lshift, bor = bit.band, bit.rshift, bit.lshift, bit.bor

local names = { [0] = 'r8', 'rg8', 'rgba8', 'srgba8', 'r16', 'rg16', 'rgba16', 'r16f', 'rg16f', 'rgba16f', 'r32f', 'rg32f', 'rgba32f', 'la8', 'rgba4', 'rgb5a1', 'rgb565', 'rgb10a2', 'rg11b10f' }
local widths = { [0] = 1, 2, 4, 4, 2, 4, 8, 2, 4, 8, 4, 8, 16, 2, 2, 2, 2, 4, 4 }
local codes = {}
for i, n in pairs(names) do codes[n] = i end

-- How to read and write pixel `i` of each format.
-- No branches: a trace for each of the cases would be slower.
local function unit(v) return min(max(v, 0), 1) end
-- All that a byte can be, divided already.
local part = ffi.new 'double[256]'
for i = 0, 255 do part[i] = i / 255 end
-- A pixel is a struct, so that LuaJIT knows its channels to be apart in memory. That is
-- twice as fast as an array.
local function fields(ty, channels) return ('struct { %s %s; } *'):format(ty, ('r, g, b, a'):sub(1, channels * 3 - 2)) end
local function plain(ty, channels, most)
	local get, set
	if channels == 4 then
		get = most == 255 and function(p, i) p = p[i] return part[p.r], part[p.g], part[p.b], part[p.a] end
			or function(p, i) p = p[i] return p.r / most, p.g / most, p.b / most, p.a / most end
		set = function(p, i, r, g, b, a)
			p = p[i]
			p.r, p.g, p.b = unit(r) * most + 0.5, unit(g) * most + 0.5, unit(b) * most + 0.5
			p.a = a == nil and most or unit(a) * most + 0.5
		end
	elseif channels == 2 then
		get = function(p, i) p = p[i] return p.r / most, p.g / most, 0, 1 end
		set = function(p, i, r, g) p = p[i] p.r, p.g = unit(r) * most + 0.5, unit(g) * most + 0.5 end
	else
		get = function(p, i) return p[i].r / most, 0, 0, 1 end
		set = function(p, i, r) p[i].r = unit(r) * most + 0.5 end
	end
	return { fields(ty, channels), get, set }
end
local half, unhalf = api.half, api.unhalf
local function packed(rs, rm, gs, gm, bs, bm, as, am, ty)
	return { ty or 'uint16_t *', function(p, i)
		local v = p[i]
		return band(rshift(v, rs), rm) / rm, band(rshift(v, gs), gm) / gm, band(rshift(v, bs), bm) / bm, am and band(rshift(v, as), am) / am or 1
	end, function(p, i, r, g, b, a)
		local v = bor(lshift(unit(r) * rm, rs), lshift(unit(g) * gm, gs), lshift(unit(b) * bm, bs))
		if am then v = bor(v, lshift((a == nil and 1 or unit(a)) * am, as)) end
		p[i] = v < 0 and v + 2 ^ 32 or v
	end }
end
-- An 11 or 10-bit float is a half without a sign and with fewer bits.
local function small(v, drop) return v > 0 and rshift(half(v), drop) or 0 end
local access = {
	rg11b10f = { 'uint32_t *', function(p, i)
		local v = p[i]
		return unhalf(lshift(band(v, 2047), 4)), unhalf(lshift(band(rshift(v, 11), 2047), 4)), unhalf(lshift(rshift(v, 22), 5)), 1
	end, function(p, i, r, g, b)
		local v = bor(small(r, 4), lshift(small(g, 4), 11), lshift(small(b, 5), 22))
		p[i] = v < 0 and v + 2 ^ 32 or v
	end },
	r8 = plain('uint8_t', 1, 255), rg8 = plain('uint8_t', 2, 255), rgba8 = plain('uint8_t', 4, 255), srgba8 = plain('uint8_t', 4, 255),
	r16 = plain('uint16_t', 1, 65535), rg16 = plain('uint16_t', 2, 65535), rgba16 = plain('uint16_t', 4, 65535),
	r16f = { 'uint16_t *', function(p, i) return unhalf(p[i]), 0, 0, 1 end, function(p, i, r) p[i] = half(r) end },
	rg16f = { fields('uint16_t', 2), function(p, i) p = p[i] return unhalf(p.r), unhalf(p.g), 0, 1 end, function(p, i, r, g) p = p[i] p.r, p.g = half(r), half(g) end },
	rgba16f = { fields('uint16_t', 4), function(p, i) p = p[i] return unhalf(p.r), unhalf(p.g), unhalf(p.b), unhalf(p.a) end,
		function(p, i, r, g, b, a) p = p[i] p.r, p.g, p.b, p.a = half(r), half(g), half(b), half(a == nil and 1 or a) end },
	r32f = { 'float *', function(p, i) return p[i], 0, 0, 1 end, function(p, i, r) p[i] = r end },
	rg32f = { fields('float', 2), function(p, i) p = p[i] return p.r, p.g, 0, 1 end, function(p, i, r, g) p = p[i] p.r, p.g = r, g end },
	rgba32f = { fields('float', 4), function(p, i) p = p[i] return p.r, p.g, p.b, p.a end,
		function(p, i, r, g, b, a) p = p[i] p.r, p.g, p.b, p.a = r, g, b, a == nil and 1 or a end },
	la8 = { fields('uint8_t', 2), function(p, i) p = p[i] local l = part[p.r] return l, l, l, part[p.g] end, function(p, i, r, _, _, a) p = p[i] p.r, p.g = unit(r) * 255 + 0.5, (a == nil and 1 or unit(a)) * 255 + 0.5 end },
	rgba4 = packed(12, 15, 8, 15, 4, 15, 0, 15), rgb5a1 = packed(11, 31, 6, 31, 1, 31, 0, 1), rgb565 = packed(11, 31, 5, 63, 0, 31),
	rgb10a2 = packed(0, 1023, 10, 1023, 20, 1023, 30, 3, 'uint32_t *'),
}

for _, a in pairs(access) do a[1] = ffi.typeof(a[1]) end

local function ready(o)
	-- Kept on the object: these are looked up for every pixel.
	local b = o.b
	local name = names[b.format] or error('Unsupported pixel format.', 3)
	local a = access[name]
	o.w, o.h, o.format, o.p, o.get, o.set = b.w, b.h, name, ffi.cast(a[1], b.data), a[2], a[3]
	return o
end
ImageData._ready = ready

function im.newImageData(a, h, format, raw)
	if type(a) == 'number' then
		if a <= 0 or h <= 0 then error('Invalid image size.', 2) end
		format = format or 'rgba8'
		local code = codes[format] or error(("Invalid pixel format '%s'"):format(tostring(format)), 2)
		local n = a * h * widths[code]
		local o = N.adopt(N.blob(2, n), ImageData)
		o.b.w, o.b.h, o.b.format = a, h, code
		if raw then
			if type(raw) == 'table' then raw = raw:getString() end
			if #raw < n then error('The size of the raw byte string must match the ImageData\'s actual size in bytes.', 2) end
			ffi.copy(ffi.cast('void *', o.b.data), raw, n)
		end
		return ready(o)
	end
	local bytes, name = N.contents(a, 'newImageData')
	local kind, w, h, at, swapped = packed_files.plain_dds(bytes)
	if kind then
		local o = im.newImageData(w, h, kind)
		ffi.copy(ffi.cast('void *', o.b.data), ffi.cast('const char *', bytes) + at, o:getSize())
		if swapped then for i = 0, w * h - 1 do local p = o.p[i] p.r, p.b = p.b, p.r end end
		return o
	end
	local b = api.image_decode(bytes, #bytes)
	if b == 0 then error(('Could not decode file \'%s\' to ImageData: unsupported or damaged file'):format(name), 2) end
	return ready(N.adopt(b, ImageData))
end

-- Compressed data keeps a table of its levels behind the pixels: offset and size of each.
local Compressed = N.class('CompressedImageData', N.Data)
N.data_kinds[8] = Compressed
function Compressed:_ready()
	local b = self.b
	self.format = packed_files.names[b.format]
	self.levels = ffi.cast('uint32_t *', b.data + b.size)
	return self
end
local function compressed(n, w, h, code, srgb, count)
	local o = N.adopt(N.blob(8, n + count * 8), Compressed)
	local b = o.b
	b.size, b.w, b.h, b.format, b.bits, b.rate = n, w, h, code, srgb and 1 or 0, count
	return o:_ready()
end
function im.newCompressedData(file)
	local bytes, name = N.contents(file, 'newCompressedData')
	local ok, format, srgb, w, h, levels = pcall(packed_files.read, bytes)
	if not ok then error(format, 2) end
	if not format then error('Could not parse compressed data: Unknown format.', 2) end
	if #levels == 0 then error('Could not parse compressed data: No valid data?', 2) end
	local n = 0
	for _, l in ipairs(levels) do n = n + (l[3] or l[2]) end
	local o = compressed(n, w, h, packed_files.formats[format].code, srgb, #levels)
	local at = 0
	for i, l in ipairs(levels) do
		ffi.copy(ffi.cast('char *', o.b.data) + at, ffi.cast('const char *', bytes) + l[1], l[2])
		o.levels[i * 2 - 2], o.levels[i * 2 - 1] = at, l[2]
		at = at + (l[3] or l[2])
	end
	return o
end
function im.isCompressed(file) return packed_files.is((N.contents(file, 'isCompressed'))) end
function Compressed:clone()
	local b = self.b
	local n = tonumber(b.size)
	local o = compressed(n, b.w, b.h, b.format, b.bits ~= 0, b.rate)
	ffi.copy(ffi.cast('void *', o.b.data), ffi.cast('const void *', b.data), n + b.rate * 8)
	return o
end
local function level(self, mip)
	mip = mip or 1
	if mip < 1 or mip > self.b.rate then error(('Mipmap level %d does not exist'):format(mip), 3) end
	return 2 ^ (floor(mip) - 1)
end
function Compressed:getWidth(mip) return max(floor(self.b.w / level(self, mip)), 1) end
function Compressed:getHeight(mip) return max(floor(self.b.h / level(self, mip)), 1) end
function Compressed:getDimensions(mip) local s = level(self, mip) return max(floor(self.b.w / s), 1), max(floor(self.b.h / s), 1) end
function Compressed:getMipmapCount() return self.b.rate end
function Compressed:getFormat() return self.format end
--- Where a level's bytes are, and how many.
function Compressed:_level(mip) return self.b.data + self.levels[mip * 2 - 2], self.levels[mip * 2 - 1] end

local function piece(d, x, y, w, h)
	local o = im.newImageData(w, h, d.format)
	o:paste(d, 0, 0, x, y, w, h)
	return o
end
--- The six sides of a cube, from a picture that holds them as a cross or in a row.
function im.newCubeFaces(d)
	local w, h, out = d.w, d.h, {}
	local s, order
	if w / 3 == h / 4 and w % 3 == 0 then s, order = w / 3, { 1, 1, 1, 3, 1, 0, 1, 2, 0, 1, 2, 1 }
	elseif w / 4 == h / 3 and w % 4 == 0 then s, order = w / 4, { 2, 1, 0, 1, 1, 0, 1, 2, 1, 1, 3, 1 }
	elseif w == h / 6 then s, order = w, { 0, 0, 0, 1, 0, 2, 0, 3, 0, 4, 0, 5 }
	elseif w / 6 == h then s, order = h, { 0, 0, 1, 0, 2, 0, 3, 0, 4, 0, 5, 0 }
	else error('Unknown cubemap image dimensions!', 2) end
	for i = 1, 6 do out[i] = piece(d, order[i * 2 - 1] * s, order[i * 2] * s, s, s) end
	return unpack(out)
end
--- The layers of a volume, from a picture that holds them in a row or a column.
function im._layers(d)
	local w, h, out = d.w, d.h, {}
	if w % h == 0 then for i = 1, w / h do out[i] = piece(d, (i - 1) * h, 0, h, h) end
	elseif h % w == 0 then for i = 1, h / w do out[i] = piece(d, 0, (i - 1) * w, w, w) end
	else error('Cannot extract volume layers from source ImageData.', 3) end
	return out
end

function ImageData:getWidth() return self.w end
function ImageData:getHeight() return self.h end
function ImageData:getDimensions() return self.w, self.h end
function ImageData:getFormat() return self.format end
function ImageData:clone() return ready(N.Data.clone(self)) end
local function outside() error('Attempt to get out-of-range pixel!', 3) end
function ImageData:getPixel(x, y)
	x, y = floor(x), floor(y)
	if x < 0 or y < 0 or x >= self.w or y >= self.h then outside() end
	return self.get(self.p, y * self.w + x)
end
function ImageData:setPixel(x, y, r, g, b, a)
	x, y = floor(x), floor(y)
	if x < 0 or y < 0 or x >= self.w or y >= self.h then error('Attempt to set out-of-range pixel!', 2) end
	if type(r) == 'table' then r, g, b, a = r[1], r[2], r[3], r[4] end
	self.set(self.p, y * self.w + x, r, g or 0, b or 0, a)
end
function ImageData:mapPixel(fn, x, y, w, h)
	x, y, w, h = x or 0, y or 0, w or self.w, h or self.h
	if x < 0 or y < 0 or x + w > self.w or y + h > self.h then error('Invalid rectangle dimensions', 2) end
	local p, get, set, row = self.p, self.get, self.set, self.w
	for j = y, y + h - 1 do
		for i = x, x + w - 1 do
			local k = j * row + i
			local r, g, b, a = fn(i, j, get(p, k))
			set(p, k, r, g or 0, b or 0, a)
		end
	end
end
function ImageData:paste(from, dx, dy, sx, sy, sw, sh)
	sx, sy, sw, sh = sx or 0, sy or 0, sw or from.w, sh or from.h
	if sx < 0 then dx, sw, sx = dx - sx, sw + sx, 0 end
	if sy < 0 then dy, sh, sy = dy - sy, sh + sy, 0 end
	if dx < 0 then sx, sw, dx = sx - dx, sw + dx, 0 end
	if dy < 0 then sy, sh, dy = sy - dy, sh + dy, 0 end
	sw, sh = min(sw, from.w - sx, self.w - dx), min(sh, from.h - sy, self.h - dy)
	if sw <= 0 or sh <= 0 then return end
	if self.format == from.format then
		local n = widths[codes[self.format]]
		for j = 0, sh - 1 do
			ffi.C.memmove(ffi.cast('void *', self.b.data + ((dy + j) * self.w + dx) * n), ffi.cast('void *', from.b.data + ((sy + j) * from.w + sx) * n), sw * n)
		end
		return
	end
	for j = 0, sh - 1 do
		for i = 0, sw - 1 do self.set(self.p, (dy + j) * self.w + dx + i, from.get(from.p, (sy + j) * from.w + sx + i)) end
	end
end
pcall(ffi.cdef, 'void *memmove(void *, const void *, size_t);')

function ImageData:encode(kind, name)
	local from = self
	if self.format ~= 'rgba8' then
		from = im.newImageData(self.w, self.h)
		from:paste(self, 0, 0)
	end
	local s
	if kind == 'png' then
		s = N.taken(api.png(ffi.cast('const uint8_t *', from.b.data), from:getSize(), from.w, from.h, N.size_out))
	elseif kind == 'tga' then
		local out = ffi.new('uint8_t[?]', from.w * from.h * 4)
		for i = 0, from.w * from.h - 1 do
			local k = i * 4
			out[k], out[k + 1], out[k + 2], out[k + 3] = from.p[k + 2], from.p[k + 1], from.p[k], from.p[k + 3]
		end
		s = string.char(0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, from.w % 256, floor(from.w / 256), from.h % 256, floor(from.h / 256), 32, 40) .. ffi.string(out, from.w * from.h * 4)
	else
		error("Invalid encoded image format '" .. tostring(kind) .. "'", 2)
	end
	if name then
		local ok, err = love.filesystem.write(name, s)
		if not ok then error(err, 2) end
	end
	return N.file_data(s, name or 'Image.' .. kind)
end
return im
