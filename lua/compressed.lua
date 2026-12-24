-- Compressed textures: reads DDS, KTX, PKM, PVR and ASTC files.
-- Which files are accepted, and what is read from them, follows LÖVE 11.5's
-- image/magpie handlers and ddsparse (zlib and MIT licences, see NOTICE).
local N = ...
local ffi, bit = N.ffi, require 'bit'
local floor, max = math.floor, math.max
local M = {}

-- name = OpenGL format, its sRGB twin, block width, block height, bytes in a block
local formats, names = {}, {}
local function f(name, gl, srgb, bw, bh, bytes)
	names[#names + 1] = name
	formats[name] = { code = #names, name = name, gl = gl, srgb = srgb or gl, bw = bw, bh = bh, bytes = bytes }
end
f('DXT1', 0x83F1, 0x8C4D, 4, 4, 8) f('DXT3', 0x83F2, 0x8C4E, 4, 4, 16) f('DXT5', 0x83F3, 0x8C4F, 4, 4, 16)
f('BC4', 0x8DBB, nil, 4, 4, 8) f('BC4s', 0x8DBC, nil, 4, 4, 8) f('BC5', 0x8DBD, nil, 4, 4, 16) f('BC5s', 0x8DBE, nil, 4, 4, 16)
f('BC6h', 0x8E8F, nil, 4, 4, 16) f('BC6hs', 0x8E8E, nil, 4, 4, 16) f('BC7', 0x8E8C, 0x8E8D, 4, 4, 16)
f('PVR1rgb2', 0x8C01, 0x8A54, 8, 4, 8) f('PVR1rgb4', 0x8C00, 0x8A55, 4, 4, 8) f('PVR1rgba2', 0x8C03, 0x8A56, 8, 4, 8) f('PVR1rgba4', 0x8C02, 0x8A57, 4, 4, 8)
-- ETC2 decoders read ETC1 as it is.
f('ETC1', 0x9274, nil, 4, 4, 8) f('ETC2rgb', 0x9274, 0x9275, 4, 4, 8) f('ETC2rgba', 0x9278, 0x9279, 4, 4, 16) f('ETC2rgba1', 0x9276, 0x9277, 4, 4, 8)
f('EACr', 0x9270, nil, 4, 4, 8) f('EACrs', 0x9271, nil, 4, 4, 8) f('EACrg', 0x9272, nil, 4, 4, 16) f('EACrgs', 0x9273, nil, 4, 4, 16)
local astc = { { 4, 4 }, { 5, 4 }, { 5, 5 }, { 6, 5 }, { 6, 6 }, { 8, 5 }, { 8, 6 }, { 8, 8 }, { 10, 5 }, { 10, 6 }, { 10, 8 }, { 10, 10 }, { 12, 10 }, { 12, 12 } }
for i, b in ipairs(astc) do f(('ASTC%dx%d'):format(b[1], b[2]), 0x93B0 + i - 1, 0x93D0 + i - 1, b[1], b[2], 16) end
M.formats, M.names = formats, names

local function reader(s, swapped)
	local p = ffi.cast('const uint8_t *', s)
	return function(at)
		local a, b, c, d = p[at], p[at + 1], p[at + 2], p[at + 3]
		if swapped then a, b, c, d = d, c, b, a end
		return a + b * 256 + c * 65536 + d * 16777216
	end
end
local function half(v, i) return max(floor(v / 2 ^ i), 1) end

-- DDS --------------------------------------------------------------------

local blocks = {
	[70] = 'DXT1', [71] = 'DXT1', [72] = 'DXT1', [73] = 'DXT3', [74] = 'DXT3', [75] = 'DXT3', [76] = 'DXT5', [77] = 'DXT5', [78] = 'DXT5',
	[79] = 'BC4', [80] = 'BC4', [81] = 'BC4s', [82] = 'BC5', [83] = 'BC5', [84] = 'BC5s', [94] = 'BC6h', [95] = 'BC6h', [96] = 'BC6hs', [97] = 'BC7', [98] = 'BC7', [99] = 'BC7',
}
local plain = {
	[1] = 'rgba32f', [2] = 'rgba32f', [9] = 'rgba16f', [10] = 'rgba16f', [11] = 'rgba16', [15] = 'rg32f', [16] = 'rg32f', [23] = 'rgb10a2', [24] = 'rgb10a2', [26] = 'rg11b10f',
	[27] = 'rgba8', [28] = 'rgba8', [29] = 'rgba8', [33] = 'rg16f', [34] = 'rg16f', [35] = 'rg16', [39] = 'r32f', [41] = 'r32f', [48] = 'rg8', [49] = 'rg8',
	[53] = 'r16f', [54] = 'r16f', [56] = 'r16', [60] = 'r8', [61] = 'r8', [65] = 'r8', [85] = 'rgb565', [86] = 'rgb5a1', [87] = 'rgba8', [90] = 'rgba8', [91] = 'rgba8',
}
local widths = { rgba32f = 16, rgba16f = 8, rgba16 = 8, rg32f = 8, rgb10a2 = 4, rg11b10f = 4, rgba8 = 4, rg16f = 4, rg16 = 4, r32f = 4, rg8 = 2, r16f = 2, r16 = 2, r8 = 1, rgb565 = 2, rgb5a1 = 2 }
local fourcc = {
	DXT1 = 71, DXT2 = 74, DXT3 = 74, DXT4 = 77, DXT5 = 77, ATI1 = 80, BC4U = 80, BC4S = 81, ATI2 = 83, BC5U = 83, BC5S = 84,
	['\36\0\0\0'] = 11, ['\111\0\0\0'] = 54, ['\112\0\0\0'] = 34, ['\113\0\0\0'] = 10, ['\114\0\0\0'] = 41, ['\115\0\0\0'] = 16, ['\116\0\0\0'] = 2,
}
-- Flag, bits, and the masks for red, green, blue and alpha.
local masks = {
	{ 0x40, 32, 0xff, 0xff00, 0xff0000, 0xff000000, 28 }, { 0x40, 32, 0xff0000, 0xff00, 0xff, 0xff000000, 87 }, { 0x40, 32, 0x3ff00000, 0xffc00, 0x3ff, 0xc0000000, 24 },
	{ 0x40, 32, 0xffff, 0xffff0000, 0, 0, 35 }, { 0x40, 32, 0xffffffff, 0, 0, 0, 41 }, { 0x40, 16, 0x7c00, 0x3e0, 0x1f, 0x8000, 86 }, { 0x40, 16, 0xf800, 0x7e0, 0x1f, 0, 85 },
	{ 0x20000, 8, 0xff, 0, 0, 0, 61 }, { 0x20000, 8, 0xff, 0, 0, 0xff00, 49 }, { 0x20000, 16, 0xffff, 0, 0, 0, 56 }, { 0x20000, 16, 0xff, 0, 0, 0xff00, 49 },
}
--- The DXGI number of a DDS file's pixels, and where they start.
local function dds_format(s)
	if #s < 128 or s:sub(1, 4) ~= 'DDS ' then return nil end
	local u = reader(s)
	if u(4) ~= 124 or u(76) ~= 32 then return nil end
	local flags, bits = u(80), u(88)
	if bit.band(flags, 0x40) == 0 and bit.band(flags, 0x20000) == 0 then
		if bit.band(flags, 2) ~= 0 then return bits == 8 and 65 or nil, 128, u end
		if bit.band(flags, 4) == 0 then return nil end
		local code = s:sub(85, 88)
		if code == 'DX10' then
			if #s < 148 then return nil end
			local kind = u(132)
			if kind ~= 0 and kind ~= 3 or u(140) > 1 then return nil end
			return u(128), 148, u
		end
		return fourcc[code], 128, u
	end
	local kind = bit.band(flags, 0x40) ~= 0 and 0x40 or 0x20000
	for _, m in ipairs(masks) do
		if m[1] == kind and m[2] == bits and m[3] == u(92) and m[4] == u(96) and m[5] == u(100) and m[6] == u(104) then return m[7], 128, u end
	end
end
--- An uncompressed DDS file's top level: format, width, height, offset, whether red and blue are swapped.
function M.plain_dds(s)
	local dx, at, u = dds_format(s)
	local name = dx and plain[dx]
	if not name then return nil end
	local w, h = u(16), u(12)
	if w * h * widths[name] > #s - at then error('Could not parse DDS pixel data: No readable texture data.', 0) end
	return name, w, h, at, dx == 87 or dx == 90 or dx == 91
end
local function read_dds(s)
	local dx, at, u = dds_format(s)
	local name = dx and blocks[dx]
	if not name then return nil end
	local k, levels = formats[name], {}
	for i = 0, max(u(28), 1) - 1 do
		local w, h = half(u(16), i), half(u(12), i)
		local n = max(1, floor((w + 3) / 4)) * max(1, floor((h + 3) / 4)) * k.bytes
		if at + n > #s then error('Could not parse compressed data: No readable texture data.', 0) end
		levels[i + 1] = { at, n }
		at = at + n
	end
	return name, dx == 72 or dx == 75 or dx == 78 or dx == 99, u(16), u(12), levels
end

-- The others -------------------------------------------------------------

local function read_ktx(s)
	if #s < 64 or s:sub(1, 12) ~= '\171KTX 11\187\r\n\26\n' then return nil end
	local mark = reader(s)(12)
	if mark ~= 0x04030201 and mark ~= 0x01020304 then return nil end
	local u = reader(s, mark == 0x01020304)
	local gl, name, srgb = u(28), nil, false
	-- The numbers differ from the ones to draw with for ETC1 and for DXT1 without alpha.
	if gl == 0x8D64 then name = 'ETC1' elseif gl == 0x83F0 then name = 'DXT1' elseif gl == 0x8C4C then name, srgb = 'DXT1', true
	else
		for _, n in ipairs(names) do
			local k = formats[n]
			if n ~= 'ETC1' and (k.gl == gl or k.srgb == gl) then name, srgb = n, k.gl ~= gl break end
		end
	end
	if not name then error('Unsupported image format in KTX file.', 0) end
	if u(48) > 0 then error('Texture arrays in KTX files are not supported.', 0) end
	if u(44) > 1 then error('3D textures in KTX files are not supported.', 0) end
	if u(52) > 1 then error('Cubemap textures in KTX files are not supported.', 0) end
	local at, levels = 64 + u(60), {}
	for i = 1, max(u(56), 1) do
		if at + 4 > #s then error('Could not parse KTX file: unexpected EOF.', 0) end
		local n = u(at)
		if at + 4 + n > #s then error('Could not parse KTX file: unexpected EOF.', 0) end
		levels[i] = { at + 4, n, floor((n + 3) / 4) * 4 }
		at = at + 4 + levels[i][3]
	end
	return name, srgb, u(36), u(40), levels
end

local pkm = { [0] = 'ETC1', 'ETC2rgb', 'ETC2rgba', 'ETC2rgba', 'ETC2rgba1', 'EACr', 'EACrg', 'EACrs', 'EACrgs' }
local function read_pkm(s)
	if #s <= 16 or not s:find '^PKM [12]0' then return nil end
	local function u(at) return s:byte(at + 1) * 256 + s:byte(at + 2) end
	local name = pkm[u(6)]
	if not name then error('Could not parse PKM file: unsupported texture format.', 0) end
	return name, false, u(12), u(14), { { 16, #s - 16 } }
end

local pvr = { [0] = 'PVR1rgb2', 'PVR1rgba2', 'PVR1rgb4', 'PVR1rgba4', [6] = 'ETC1', [7] = 'DXT1', [9] = 'DXT3', [11] = 'DXT5', [12] = 'BC4', [13] = 'BC5', [14] = 'BC6h', [15] = 'BC7', [22] = 'ETC2rgb', [23] = 'ETC2rgba', [24] = 'ETC2rgba1', [25] = 'EACr', [26] = 'EACrg' }
for i, b in ipairs(astc) do pvr[26 + i] = ('ASTC%dx%d'):format(b[1], b[2]) end
local pvr2 = { [0x18] = 1, [0x19] = 3, [0x20] = 7, [0x22] = 9, [0x24] = 11, [0x36] = 6 }
local function read_pvr(s)
	if #s < 52 then return nil end
	local mark, old = reader(s)(0), reader(s)(44)
	local code, w, h, count, at, srgb, signed
	if mark == 0x03525650 or mark == 0x50565203 then
		local u = reader(s, mark == 0x50565203)
		-- The format is a 64-bit number; its high half is not zero for uncompressed pixels.
		local lo, hi = u(8), u(12)
		if mark == 0x50565203 then lo, hi = hi, lo end
		if u(32) > 1 then error('Image depths greater than 1 in PVR files are unsupported.', 0) end
		local kind = u(20)
		code, h, w, count, at = hi == 0 and lo or -1, u(24), u(28), u(44), 52 + u(48)
		srgb, signed = u(16) == 1, kind == 1 or kind == 5 or kind == 9
	elseif old == 0x21525650 or old == 0x50565221 then
		local u = reader(s, old == 0x50565221)
		code, h, w, count, at, srgb = pvr2[bit.band(u(16), 255)] or -1, u(4), u(8), u(12), 52, false
	else
		return nil
	end
	local name = pvr[code]
	if not name then error('Could not parse PVR file: unsupported image format.', 0) end
	if signed and formats[name .. 's'] then name = name .. 's' end
	local k, levels = formats[name], {}
	-- PVRTC1 levels never get smaller than two blocks each way.
	local pw, ph = k.bw, k.bh
	if name:find '^PVR1' then pw, ph = k.bw * 2, k.bh * 2 end
	for i = 0, count - 1 do
		local n = math.ceil(half(w, i) / pw) * (pw / k.bw) * math.ceil(half(h, i) / ph) * (ph / k.bh) * k.bytes
		levels[i + 1] = { at, n }
		at = at + n
	end
	if at > #s then error('Could not parse PVR file: invalid size calculation.', 0) end
	return name, srgb, w, h, levels
end

local function read_astc(s)
	if #s <= 16 or s:sub(1, 4) ~= '\19\171\161\92' then return nil end
	local x, y, z = s:byte(5, 7)
	local name = ('ASTC%dx%d'):format(x, y)
	if z > 1 or not formats[name] then error(('Could not parse .astc file: unsupported ASTC format %dx%dx%d.'):format(x, y, z), 0) end
	local function u(at) local a, b, c = s:byte(at + 1, at + 3) return a + b * 256 + c * 65536 end
	local w, h = u(7), u(10)
	local n = math.ceil(w / x) * math.ceil(h / y) * math.ceil(u(13) / max(z, 1)) * 16
	if n + 16 > #s then error('Could not parse .astc file: file is too small.', 0) end
	return name, false, w, h, { { 16, n } }
end

local readers = { read_dds, read_pvr, read_ktx, read_pkm, read_astc }
--- Whether a file holds a compressed texture that LÖVE would read.
function M.is(s)
	for _, read in ipairs(readers) do
		local ok, name = pcall(read, s)
		if not ok or name then return true end
	end
	return false
end
--- Format, whether it is sRGB, width, height, and where each level lies.
function M.read(s)
	for _, read in ipairs(readers) do
		local name, srgb, w, h, levels = read(s)
		if name then return name, srgb, w, h, levels end
	end
end
return M
