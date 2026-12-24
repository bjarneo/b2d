-- love.data, and the Data class that images and sounds build on.
local N = ...
local ffi, api, addr = N.ffi, N.api, N.addr
local d = {}
local tonumber, type, floor = tonumber, type, math.floor
local size = ffi.new 'uint64_t[1]'

-- `b` is the counted block that threads share. Kinds are fixed: other threads
-- and the engine know them.
local Data = N.class 'Data'
Data._data = true
local ByteData, DataView = N.class('ByteData', Data), N.class('DataView', Data)
local CompressedData, FileData = N.class('CompressedData', Data), N.class('FileData', Data)
N.Data, N.data_kinds = Data, { ByteData, [6] = FileData, [7] = CompressedData }

local Blob = ffi.typeof 'b2d_Blob *'
-- A C function as the finalizer: collecting many blocks does not run any Lua.
local drop = ffi.cast('void (*)(b2d_Blob *)', api.blob_drop)
--- Take over one reference to a block.
function N.adopt(address, class, fields)
	local o = fields or {}
	o.b = ffi.gc(ffi.cast(Blob, address), drop)
	return setmetatable(o, class)
end
local function fresh(kind, n)
	local b = api.blob_new(kind, n)
	if b == 0 then error('Out of memory.', 3) end
	return b
end
N.blob = fresh
--- The bytes that the engine handed over, as a string.
function N.taken(p)
	if p == 0 then return nil end
	local s = ffi.string(ffi.cast('const char *', p), tonumber(size[0]))
	api.free(p)
	return s
end
local taken = N.taken
N.size_out = size

function Data:_free() ffi.gc(self.b, nil) drop(self.b) self.b = nil end
function Data:getSize() return tonumber(self.b.size) end
function Data:getString() return ffi.string(ffi.cast('const char *', self.b.data), tonumber(self.b.size)) end
function Data:getPointer() return ffi.cast('void *', self.b.data) end
Data.getFFIPointer = Data.getPointer
function Data:clone()
	local n = tonumber(self.b.size)
	local o = N.adopt(fresh(self.b.kind, n), getmetatable(self))
	for k, v in pairs(self) do if k ~= 'b' then o[k] = v end end
	ffi.copy(ffi.cast('void *', o.b.data), ffi.cast('void *', self.b.data), n)
	for _, k in ipairs { 'w', 'h', 'format', 'rate', 'bits', 'channels' } do o.b[k] = self.b[k] end
	return o
end

function N.bytes(s, class, fields, kind)
	local o = N.adopt(fresh(kind or 1, #s), class or ByteData, fields)
	ffi.copy(ffi.cast('void *', o.b.data), s, #s)
	return o
end
--- Text or Data as a string.
local function text(v, i, fn)
	if type(v) == 'string' then return v end
	if type(v) == 'table' and v._data then return v:getString() end
	if type(v) == 'number' then return tostring(v) end
	N.bad(i, fn, 'string or Data', v)
end

function d.newByteData(a, offset, n)
	if type(a) == 'number' then
		if a <= 0 then error('Data size must be a positive number.', 2) end
		return N.adopt(fresh(1, a), ByteData)
	end
	if type(a) == 'string' then return N.bytes(a:sub((offset or 0) + 1, n and (offset or 0) + n)) end
	if type(a) ~= 'table' or not a._data then N.bad(1, 'newByteData', 'Data', a) end
	offset = offset or 0
	n = n or a:getSize() - offset
	if offset < 0 or n <= 0 or offset + n > a:getSize() then error('Offset and size arguments must fit within the given Data\'s size.', 2) end
	local o = N.adopt(fresh(1, n), ByteData)
	ffi.copy(ffi.cast('void *', o.b.data), ffi.cast('void *', a.b.data + offset), n)
	return o
end
function d.newDataView(a, offset, n)
	if offset < 0 or n <= 0 then error('DataView offset and size must be positive.', 2) end
	if offset + n > a:getSize() then error('Offset and size of Data View must fit within the original Data\'s size.', 2) end
	return N.adopt(api.blob_view(addr(a.b), offset, n), DataView)
end

function N.file_data(s, name)
	return N.bytes(s, FileData, { name = name }, 6)
end
function FileData:getFilename() return self.name end
function FileData:getExtension() return self.name:match '%.([^.]*)$' or '' end

local formats = N.enum('compressed data format', { 'lz4', 'zlib', 'gzip', 'deflate' })
local containers = N.enum('container type', { 'data', 'string' })
local function wrap(container, s) if containers[container] == 0 then return N.bytes(s) end return s end
function d.compress(container, format, raw, level)
	raw = text(raw, 3, 'compress')
	local s = taken(api.compress(formats[format], raw, #raw, level or -1, size))
	if not s then error('Could not compress the data.', 2) end
	if containers[container] == 1 then return s end
	local o = N.bytes(s, CompressedData, { format = format, whole = #raw }, 7)
	return o
end
function CompressedData:getFormat() return self.format end
function CompressedData:getDecompressedSize() return self.whole end
function d.decompress(container, a, b)
	local format, raw = a, b
	if type(a) == 'table' then format, raw = a.format, a end
	raw = text(raw, 3, 'decompress')
	local s = taken(api.decompress(formats[format], raw, #raw, size))
	if not s then error(('Could not decompress %s-compressed data.'):format(format == 'lz4' and 'LZ4' or 'zlib/gzip'), 2) end
	return wrap(container, s)
end

-- Where results are put together before they become a string.
local bytes_of = ffi.typeof 'uint8_t[?]'
local room, out = 256, bytes_of(256)
--- Room for `n` bytes, and a little more than that. Keeps the first `at`.
local function space(n, at)
	if n + 16 > room then
		room = math.max(n + 16, room * 2)
		local bigger = bytes_of(room)
		if at then ffi.copy(bigger, out, at) end
		-- A big result should not hold on to its memory for ever.
		if room > 4194304 then room = 256 local once = bigger out = bytes_of(256) return once end
		out = bigger
	end
	return out
end

local encodings = N.enum('encode format', { 'base64', 'hex' })
function d.encode(container, format, raw, line)
	raw = text(raw, 3, 'encode')
	local s
	if encodings[format] == 1 then
		local p = space(#raw * 2)
		api.hex(raw, #raw, addr(p))
		return wrap(container, ffi.string(p, #raw * 2))
	end
	s = taken(api.base64(raw, #raw, size))
	if line and line > 0 then s = s:gsub(('.'):rep(line), '%0\n') end
	return wrap(container, s)
end
function d.decode(container, format, raw)
	raw = text(raw, 3, 'decode')
	local s
	if encodings[format] == 1 then
		local skip = raw:find '^0[xX]' and 2 or 0
		local p, from = space(#raw), ffi.cast('const uint8_t *', raw)
		s = ffi.string(p, tonumber(api.unhex(addr(from) + skip, #raw - skip, addr(p))))
	else
		raw = raw:gsub('%s', '')
		s = taken(api.base64_decode(raw, #raw, size)) or ''
	end
	return wrap(container, s)
end

local hashes = N.enum('hash function', { 'md5', 'sha1', 'sha224', 'sha256', 'sha384', 'sha512' })
local digest = ffi.new 'uint8_t[64]'
function d.hash(kind, raw)
	raw = text(raw, 2, 'hash')
	local n = api.hash(hashes[kind], raw, #raw, addr(digest))
	if n == 0 then error("b2d does not have the hash function '" .. kind .. "'.", 2) end
	return ffi.string(digest, n)
end

-- Lua 5.3's string.pack. Each format becomes a Lua function of its own, which is then
-- kept: LuaJIT turns that into a few moves.
local sizes = { b = 1, B = 1, h = 2, H = 2, l = 8, L = 8, j = 8, J = 8, T = 8 }
local function bad_format(why, fn) error(("bad argument #1 to '%s' (%s)"):format(fn, why), 0) end
--- Read a format: a list of { kind, size, align, big, signed }.
local function parse(fmt, fn)
	local items, i, big, most = {}, 1, false, 1
	local function number(default)
		local digits = fmt:match('^%d+', i)
		if not digits then return default end
		i = i + #digits
		return tonumber(digits)
	end
	local function limited(default)
		local n = number(default)
		if n > 16 or n <= 0 then error(('integral size (%d) out of limits [1,16]'):format(n), 0) end
		return n
	end
	local function option()
		local c = fmt:sub(i, i)
		i = i + 1
		if sizes[c] then return 'int', sizes[c], c:lower() == c
		elseif c == 'i' or c == 'I' then return 'int', limited(4), c == 'i'
		elseif c == 'f' then return 'float', 4
		elseif c == 'd' or c == 'n' then return 'float', 8
		elseif c == 's' then return 'string', limited(8)
		elseif c == 'z' then return 'zero', 0
		elseif c == 'x' then return 'skip', 1
		elseif c == 'X' then return 'align', 0
		elseif c == 'c' then return 'chars', number() or error("missing size for format option 'c'", 0)
		elseif c == '<' or c == '=' then big = false
		elseif c == '>' then big = true
		elseif c == '!' then most = limited(8)
		elseif c ~= ' ' then error(("invalid format option '%s'"):format(c), 0) end
	end
	while i <= #fmt do
		local kind, n, signed = option()
		if kind then
			local align = n
			if kind == 'align' then
				local next
				if i <= #fmt then next, align = option() end
				if not next or next == 'chars' or align == 0 then bad_format("invalid next option for option 'X'", fn) end
			end
			align = kind ~= 'chars' and align > 1 and math.min(align, most) or 1
			if bit.band(align, align - 1) ~= 0 then bad_format('format asks for alignment not power of 2', fn) end
			items[#items + 1] = { kind, n, align, big, signed }
		end
	end
	return items
end
local function compile(build)
	local known, count = {}, 0
	return function(fmt)
		local f = known[fmt]
		if f then return f end
		if type(fmt) ~= 'string' then N.bad(1, 'pack', 'string', fmt) end
		if count == 256 then known, count = {}, 0 end
		local ok
		ok, f = pcall(build, fmt)
		if not ok then error(f, 3) end
		count = count + 1
		known[fmt] = f
		return f
	end
end
-- More values than this go through a table, as a function can only have so many locals.
local MANY = 40
local function swapped(code, n)
	for i = 0, floor(n / 2) - 1 do code[#code + 1] = ('p[at + %d], p[at + %d] = p[at + %d], p[at + %d]'):format(i, n - 1 - i, n - 1 - i, i) end
end
local help = { ffi = ffi, space = space, tonumber = tonumber, type = type, error = error }
for _, k in ipairs { 'int8_t', 'int16_t', 'int32_t', 'int64_t', 'uint8_t', 'uint16_t', 'uint32_t', 'float', 'double' } do help[k] = ffi.typeof(k .. ' *') end
function help.number(v, i, whole)
	if type(v) == 'cdata' and tonumber(v) then return whole and v or tonumber(v) end
	return type(v) == 'string' and tonumber(v) or error(help.wanted(i + 2, 'number', v), 4)
end
function help.wanted(i, want, v) return ("bad argument #%d to 'pack' (%s expected, got %s)"):format(i, want, v == nil and 'no value' or type(v)) end
function help.text(v, i) return type(v) == 'number' and tostring(v) or error(help.wanted(i + 2, 'string', v), 4) end
function help.fail(i, why, fn) error(("bad argument #%d to '%s' (%s)"):format(i, fn or 'pack', why), fn and 3 or 4) end
local names = {}
for k in pairs(help) do names[#names + 1] = k end
local PROLOGUE = 'local h = ... local ' .. table.concat(names, ', ') .. ' = h.' .. table.concat(names, ', h.') .. '\n'
local function build(code) return assert(loadstring(PROLOGUE .. table.concat(code, '\n'), '=pack'))(help) end

local packer = compile(function(fmt)
	local items, code, k, fixed = parse(fmt, 'pack'), {}, 0, 0
	local function add(s, ...) code[#code + 1] = select('#', ...) > 0 and s:format(...) or s end
	for _, it in ipairs(items) do
		local kind, n, align, big, signed = unpack(it, 1, 5)
		fixed = fixed + n + align
		if align > 1 then add('for i = 1, -at %% %d do p[at] = 0 at = at + 1 end', align) end
		if kind == 'skip' then add 'p[at] = 0 at = at + 1'
		elseif kind ~= 'align' then
			k = k + 1
			add('do local v = @%d', k)
			if kind == 'int' or kind == 'float' then add("if type(v) ~= 'number' then v = number(v, %d, %s) end", k, tostring(kind == 'int' and n >= 8))
			else add("if type(v) ~= 'string' then v = text(v, %d) end local n = #v", k) end
			if kind == 'int' then
				if n < 8 then
					if signed then add('if not (v > %.17g and v < %.17g) then fail(%d, "integer overflow") end', -2 ^ (n * 8 - 1) - 1, 2 ^ (n * 8 - 1), k + 2)
					else add('if not (v > -1 and v < %.17g) then fail(%d, "unsigned overflow") end', 2 ^ (n * 8), k + 2) end
				end
				local ty = (n == 1 or n == 2 or n == 4) and (signed and 'int%d_t' or 'uint%d_t'):format(n * 8) or 'int64_t'
				add('ffi.cast(%s, p + at)[0] = v', ty)
				if n > 8 then add('ffi.cast(int64_t, p + at + 8)[0] = %s', signed and 'v < 0 and -1 or 0' or '0') end
				if big then swapped(code, n) end
				add('at = at + %d', n)
			elseif kind == 'float' then
				add('ffi.cast(%s, p + at)[0] = v', n == 4 and 'float' or 'double')
				if big then swapped(code, n) end
				add('at = at + %d', n)
			elseif kind == 'chars' then
				add('if n > %d then fail(%d, "string longer than given size") end', n, k + 2)
				add('ffi.copy(p + at, v, n) ffi.fill(p + at + n, %d - n) at = at + %d', n, n)
			else
				if kind == 'string' then
					if n < 8 then add('if n >= %.17g then fail(%d, "string length does not fit in given size") end', 2 ^ (n * 8), k + 2) end
					add('p = space(at + n + FIXED, at) ffi.cast(int64_t, p + at)[0] = n')
					if n > 8 then add 'ffi.cast(int64_t, p + at + 8)[0] = 0' end
					if big then swapped(code, n) end
					add('at = at + %d ffi.copy(p + at, v, n) at = at + n', n)
				else
					add("if v:find('%%z') then fail(%d, 'string contains zeros') end p = space(at + n + FIXED, at) ffi.copy(p + at, v, n) p[at + n] = 0 at = at + n + 1", k + 2)
				end
			end
			add 'end'
		end
	end
	local many, args = k > MANY, {}
	for i = 1, k do args[i] = 'a' .. i end
	table.insert(code, 1, ('return function(%s) local at, p = 0, space(FIXED)'):format(many and 't' or table.concat(args, ', ')))
	add 'return ffi.string(p, at) end'
	for i, line in ipairs(code) do code[i] = line:gsub('FIXED', fixed + 16):gsub('@(%d+)', many and 't[%1]' or 'a%1') end
	local f = build(code)
	return many and function(...) return f { ... } end or f
end)

local unpacker = compile(function(fmt)
	local items, code, k = parse(fmt, 'unpack'), {}, 0
	local function add(s, ...) code[#code + 1] = select('#', ...) > 0 and s:format(...) or s end
	local count = 0
	for _, it in ipairs(items) do if it[1] ~= 'skip' and it[1] ~= 'align' then count = count + 1 end end
	local many, names = count > MANY, {}
	for i = 1, count do names[i] = many and ('o[%d]'):format(i) or 'a' .. i end
	add('return function(p, size, at)')
	if many then add 'local o = {}' elseif count > 0 then add('local %s', table.concat(names, ', ')) end
	local short = 'if at + %d > size then fail(2, "data string too short", "unpack") end'
	for _, it in ipairs(items) do
		local kind, n, align, big, signed = unpack(it, 1, 5)
		if align > 1 then add('at = at + -at %% %d', align) end
		add(short, n)
		if kind == 'skip' then add 'at = at + 1'
		elseif kind ~= 'align' then
			k = k + 1
			local to = names[k]
			if kind == 'int' or kind == 'string' then
				if not big and (n == 1 or n == 2 or n == 4) then add('do local v = ffi.cast(%s, p + at)[0]', (signed and 'int%d_t' or 'uint%d_t'):format(n * 8))
				elseif not big and n == 8 then add 'do local v = tonumber(ffi.cast(int64_t, p + at)[0])'
				else
					-- Collect the bytes in order, and fill up with the sign.
					add 'do local w = ints'
					for i = 0, math.min(n, 8) - 1 do add('w[%d] = p[at + %d]', i, big and n - 1 - i or i) end
					if n < 8 then
						add('local s = %s', signed and ('w[%d] > 127 and 255 or 0'):format(n - 1) or '0')
						for i = n, 7 do add('w[%d] = s', i) end
					end
					add 'local v = tonumber(ffi.cast(int64_t, w)[0])'
					if n > 8 then
						add('local s = %s', signed and 'v < 0 and 255 or 0' or '0')
						for i = 8, n - 1 do add('if p[at + %d] ~= s then error("%d-byte integer does not fit into Lua Integer", 0) end', big and n - 1 - i or i, n) end
					end
				end
				add('at = at + %d', n)
				if kind == 'int' then add('%s = v end', to)
				else
					add 'if v < 0 or at + v > size then fail(2, "data string too short", "unpack") end'
					add('%s = ffi.string(p + at, v) at = at + v end', to)
				end
			elseif kind == 'float' then
				if big then
					add 'do local w = ints'
					for i = 0, n - 1 do add('w[%d] = p[at + %d]', i, n - 1 - i) end
					add('%s = ffi.cast(%s, w)[0] end', to, n == 4 and 'float' or 'double')
				else add('%s = ffi.cast(%s, p + at)[0]', to, n == 4 and 'float' or 'double') end
				add('at = at + %d', n)
			elseif kind == 'chars' then add('%s = ffi.string(p + at, %d) at = at + %d', to, n, n)
			else
				add 'do local e = at while e < size and p[e] ~= 0 do e = e + 1 end'
				-- Like LÖVE's, this takes the end of the data for the end of the string too.
				add('%s = ffi.string(p + at, e - at) at = e + 1 end', to)
			end
		end
	end
	if many then add('o[%d] = at + 1 return unpack(o, 1, %d) end', count + 1, count + 1)
	else names[#names + 1] = 'at + 1' add('return %s end', table.concat(names, ', ')) end
	code[1] = "local ints = ffi.new 'uint8_t[8]' " .. code[1]
	return build(code)
end)

function d.pack(container, fmt, ...)
	local s = packer(fmt)(...)
	if containers[container] == 0 then return N.bytes(s) end
	return s
end
local constant = ffi.typeof 'const uint8_t *'
function d.unpack(fmt, raw, pos)
	local f, p, n = unpacker(fmt), nil, 0
	if type(raw) == 'table' and raw._data then p, n = ffi.cast(constant, raw.b.data), tonumber(raw.b.size)
	else
		raw = text(raw, 2, 'unpack')
		p, n = ffi.cast(constant, raw), #raw
	end
	pos = pos or 1
	if pos < 0 then pos = -pos > n and 0 or n + pos + 1 end
	if pos < 1 or pos > n + 1 then help.fail(3, 'initial position out of string', 'unpack') end
	-- `raw` is held until the bytes have been read.
	return f(p, n, pos - 1, raw)
end
function d.getPackedSize(fmt)
	local at = 0
	for _, it in ipairs(parse(fmt, 'getPackedSize')) do
		if it[1] == 'string' or it[1] == 'zero' then error("bad argument #1 to 'getPackedSize' (variable-length format)", 2) end
		at = at + -at % it[3] + it[2]
	end
	return at
end
return d
