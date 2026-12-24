-- Make a .b2d file (a zip archive with main.lua at its top) or a program that runs by itself.
--   b2d --pack <folder> [out.b2d]
--   b2d --fuse <folder> [program]
local N = ...
local fs, data = N.use 'filesystem', N.use 'data'
local bit, ffi = require 'bit', N.ffi
local band, bxor, shift, char = bit.band, bit.bxor, bit.rshift, string.char
ffi.cdef 'int b2d_chmod(const char *, unsigned) __asm__("chmod");'

local crcs = ffi.new 'uint32_t[256]'
for i = 0, 255 do
	local c = i
	for _ = 1, 8 do c = band(c, 1) ~= 0 and bxor(shift(c, 1), 0xEDB88320) or shift(c, 1) end
	crcs[i] = c
end
local function crc(s)
	local p, c = ffi.cast('const uint8_t *', s), -1
	for i = 0, #s - 1 do c = bxor(crcs[band(bxor(c, p[i]), 255)], shift(c, 8)) end
	return bit.bnot(c)
end
local function u16(v) return char(band(v, 255), band(shift(v, 8), 255)) end
local function u32(v) v = bit.tobit(v) return u16(band(v, 0xFFFF)) .. u16(shift(v, 16)) end

-- These are compressed already: they load faster if they are stored as they are.
local small = {}
for e in ('png jpg jpeg ogg oga ogv mp3 flac zip love b2d woff2 dds ktx pkm astc'):gmatch '%S+' do small[e] = true end

-- Every file of the game in a fixed order, without hidden ones.
local function files(dir, out, deep)
	if deep > 64 then error('Too many folders inside each other at ' .. dir .. '. Is there a link to a folder above it?', 0) end
	for _, name in ipairs(fs.getDirectoryItems(dir)) do
		if name:sub(1, 1) ~= '.' then
			local p = dir == '' and name or dir .. '/' .. name
			local info = fs.getInfo(p)
			if info and info.type == 'directory' then files(p, out, deep + 1)
			elseif info and info.type == 'file' then out[#out + 1] = p end
		end
	end
	return out
end

-- The same files always give the same archive: there are no dates in it.
local function archive(list, base, put)
	local at, index = base, {}
	for _, p in ipairs(list) do
		local s, err = fs.read(p)
		if not s then error('Could not read ' .. p .. ': ' .. tostring(err), 0) end
		local body, method = s, 0
		if not small[(p:match '%.([^./]+)$' or ''):lower()] and #s > 0 then
			local c = data.compress('string', 'deflate', s, 9)
			if #c < #s then body, method = c, 8 end
		end
		-- 0x800: the name is UTF-8. 0x21 is 1 January 1980, the first day zip knows.
		local head = u16(20) .. u16(0x800) .. u16(method) .. u16(0) .. u16(0x21) .. u32(crc(s)) .. u32(#body) .. u32(#s) .. u16(#p) .. u16(0)
		index[#index + 1] = 'PK\1\2' .. u16(20) .. head .. u16(0) .. u16(0) .. u16(0) .. u32(0) .. u32(at) .. p
		put('PK\3\4' .. head .. p)
		put(body)
		at = at + 30 + #p + #body
		if at > 0xFFFFFFFF then error('The game is larger than 4 GB, which a zip archive cannot hold.', 0) end
	end
	if #index > 65535 then error('The game has more than 65535 files, which a zip archive cannot hold.', 0) end
	local all = table.concat(index)
	put(all)
	put('PK\5\6' .. u16(0) .. u16(0) .. u16(#index) .. u16(#index) .. u32(#all) .. u32(at) .. u16(0))
	return at + #all + 22
end

local function size(n) return n < 1e6 and ('%.1f KB'):format(n / 1e3) or ('%.1f MB'):format(n / 1e6) end

return function(what, from, to)
	if not from then error('Say which game: b2d --' .. what .. ' <folder>', 0) end
	if not pcall(fs.setSource, from) then error("There is no game at '" .. from .. "'.", 0) end
	if not fs.getInfo 'main.lua' then error("There is no main.lua at the top of '" .. from .. "'.", 0) end
	local source = fs.getSource()
	to = to or (source:match '[^/]+$'):gsub('%.love$', ''):gsub('%.b2d$', '') .. (what == 'pack' and '.b2d' or '.run')
	local part = to .. '.part'
	local out, err = io.open(part, 'wb')
	if not out then error('Could not write ' .. err, 0) end
	local ok, n, count = pcall(function()
		-- The result may be inside the game's own folder: leave it out.
		local mine = { [fs._real(part) or 0] = true, [fs._real(to) or 0] = true }
		if mine[source] then error('The result would replace the game itself. Give it another name.', 0) end
		local list = {}
		for _, p in ipairs(files('', {}, 0)) do if not mine[source .. '/' .. p] then list[#list + 1] = p end end
		local base = 0
		local function put(s) assert(out:write(s)) end
		if what == 'fuse' then
			local f = assert(io.open(fs.getExecutablePath(), 'rb'))
			local program = f:read '*a'
			f:close()
			put(program)
			base = #program
		end
		local n = archive(list, base, put)
		assert(out:close())
		out = nil
		assert(os.rename(part, to))
		return n, #list
	end)
	if not ok then
		if out then out:close() end
		os.remove(part)
		error(n, 0)
	end
	if what == 'fuse' then ffi.C.b2d_chmod(to, 493) end
	print(('%s: %d files, %s'):format(to, count, size(n)))
end
