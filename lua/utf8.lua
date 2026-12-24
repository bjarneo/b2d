-- The utf8 library of Lua 5.3, for LuaJIT.
local u = { charpattern = '[%z\1-\x7F\xC2-\xF4][\x80-\xBF]*' }
local char, byte, floor = string.char, string.byte, math.floor

local function encode(c)
	if c < 0x80 then return char(c)
	elseif c < 0x800 then return char(0xC0 + floor(c / 64), 0x80 + c % 64)
	elseif c < 0x10000 then return char(0xE0 + floor(c / 4096), 0x80 + floor(c / 64) % 64, 0x80 + c % 64)
	elseif c < 0x110000 then return char(0xF0 + floor(c / 262144), 0x80 + floor(c / 4096) % 64, 0x80 + floor(c / 64) % 64, 0x80 + c % 64) end
	error('value out of range', 3)
end
function u.char(...)
	local out = {}
	for i = 1, select('#', ...) do out[i] = encode((select(i, ...))) end
	return table.concat(out)
end
--- The code point at byte `i` and its length, or nil.
local function decode(s, i)
	local b = byte(s, i)
	if not b then return nil end
	if b < 0x80 then return b, 1 end
	if b < 0xC2 or b > 0xF4 then return nil end
	local n = b < 0xE0 and 2 or b < 0xF0 and 3 or 4
	local c = b % 2 ^ (7 - n)
	for k = 1, n - 1 do
		local x = byte(s, i + k)
		if not x or x < 0x80 or x > 0xBF then return nil end
		c = c * 64 + x - 0x80
	end
	if c > 0x10FFFF or c >= 0xD800 and c <= 0xDFFF or n == 3 and c < 0x800 or n == 4 and c < 0x10000 then return nil end
	return c, n
end
local function from(s, i) return i < 0 and #s + i + 1 or i end
function u.codepoint(s, i, j)
	i = from(s, i or 1)
	j = from(s, j or i)
	if i < 1 then error("bad argument #2 to 'codepoint' (out of range)", 2) end
	if j > #s then error("bad argument #3 to 'codepoint' (out of range)", 2) end
	local out = {}
	while i <= j do
		local c, n = decode(s, i)
		if not c then error('invalid UTF-8 code', 2) end
		out[#out + 1], i = c, i + n
	end
	return unpack(out)
end
function u.len(s, i, j)
	i, j = from(s, i or 1), from(s, j or -1)
	local count = 0
	while i <= j do
		local c, n = decode(s, i)
		if not c then return nil, i end
		count, i = count + 1, i + n
	end
	return count
end
local function inside(s, i) local b = byte(s, i) return b and b >= 0x80 and b < 0xC0 end
function u.offset(s, n, i)
	i = from(s, i or (n > 0 and 1 or #s + 1))
	if i < 1 or i > #s + 1 then error("bad argument #3 to 'offset' (position out of range)", 2) end
	if n == 0 then
		while i > 1 and inside(s, i) do i = i - 1 end
		return i
	end
	if inside(s, i) then error('initial position is a continuation byte', 2) end
	if n < 0 then
		while n < 0 and i > 1 do
			repeat i = i - 1 until i <= 1 or not inside(s, i)
			n = n + 1
		end
	else
		n = n - 1
		while n > 0 and i <= #s do
			repeat i = i + 1 until not inside(s, i)
			n = n - 1
		end
	end
	if n == 0 then return i end
end
function u.codes(s)
	local i = 1
	return function()
		if i > #s then return nil end
		local at = i
		local c, n = decode(s, i)
		if not c then error('invalid UTF-8 code', 2) end
		i = i + n
		return at, c
	end
end
return u
