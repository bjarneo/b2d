-- Many random curves, polygons, packed values and channel messages. Only a checksum is
-- printed for each kind, and the first few in full.
return function(tests, say, try)
	local m, d, floor = love.math, love.data, math.floor
	local function hex(s) return d.encode('string', 'hex', s) end
	local function bits(...)
		local out = {}
		for i = 1, select('#', ...) do
			local v = select(i, ...)
			if type(v) == 'table' then for _, x in ipairs(v) do out[#out + 1] = bits(x) end
			elseif type(v) == 'number' then out[#out + 1] = v ~= v and 'nan' or ('%a'):format(v)
			else out[#out + 1] = tostring(v) end
		end
		return table.concat(out, ' ')
	end
	local function many(name, n, fn)
		m.setRandomSeed(5)
		local all = {}
		for i = 1, n do
			local r = { pcall(fn, i) }
			all[i] = r[1] and bits(unpack(r, 2, table.maxn(r))) or 'failed'
			if i <= 4 then say(name, all[i]:sub(1, 200)) end
		end
		for part = 1, n, 50 do say(name .. ' ' .. part, hex(d.hash('md5', table.concat(all, '\n', part, math.min(part + 49, n))))) end
	end
	local function some(n, size) local p = {} for i = 1, n * 2 do p[i] = m.random() * size - size / 2 end return p end

	function tests.curves()
		many('evaluate', 200, function(i) return m.newBezierCurve(some(i % 9 + 1, 300)):evaluate(m.random()) end)
		many('render', 100, function(i) return m.newBezierCurve(some(i % 7 + 2, 300)):render(i % 6) end)
		many('part', 100, function(i) local a, b = m.random(), m.random() return m.newBezierCurve(some(i % 7 + 1, 300)):renderSegment(a, b, i % 6) end)
		many('segment', 100, function(i) local a, b = m.random(), m.random() return m.newBezierCurve(some(i % 7 + 2, 300)):getSegment(a, b):render(2) end)
		many('derivative', 50, function(i) return m.newBezierCurve(some(i % 7 + 1, 300)):getDerivative():render(1) end)
		many('change', 300, function(i)
			local c, out = m.newBezierCurve(some(i % 5 + 1, 300)), {}
			for k = 1, 12 do
				local what, at = m.random(6), m.random(1, c:getControlPointCount())
				if what == 1 then c:insertControlPoint(m.random(), k, at) elseif what == 2 then c:insertControlPoint(k, m.random())
				elseif what == 3 and c:getControlPointCount() > 2 then c:removeControlPoint(at)
				elseif what == 4 then c:rotate(m.random() * 7, k, 3) elseif what == 5 then c:scale(m.random() * 2, 5, k) else c:translate(m.random(), 2) end
			end
			for k = 1, c:getControlPointCount() do out[#out + 1], out[#out + 2] = c:getControlPoint(k) end
			return c:getDegree(), out
		end)
	end
	function tests.polygons()
		many('star', 150, function(i)
			local p, n = {}, i % 40 + 3
			for k = 0, n - 1 do local a, r = (i % 2 == 0 and k or -k) / n * math.pi * 2, 20 + m.random() * 80 p[#p + 1] = math.cos(a) * r p[#p + 1] = math.sin(a) * r end
			return m.isConvex(p), m.triangulate(p)
		end)
		many('any', 150, function(i) local p = some(i % 8 + 3, 50) return m.isConvex(p), m.triangulate(p) end)
		many('grid', 100, function(i) local p = {} for k = 1, (i % 8 + 3) * 2 do p[k] = m.random(0, 3) end return m.isConvex(p), m.triangulate(p) end)
	end
	function tests.packing()
		local kinds = { 'b', 'B', 'h', 'H', 'i4', 'I4', 'l', 'j', 'T', 'i3', 'I5', 'i7', 'i8', 'I8', 'i12', 'I16', 'f', 'd', 'n', 's', 's1', 's2', 'z', 'c5', 'x', '<', '>', '=', '!', '!4', ' ', 'Xi4', 'Xd' }
		many('pack', 400, function(i)
			local fmt, v = '', {}
			for _ = 1, m.random(1, 9) do
				local k = kinds[m.random(#kinds)]
				local c, n = k:sub(1, 1), tonumber(k:match '%d+') or 4
				fmt = fmt .. k .. ' '
				if ('bh'):find(c) then v[#v + 1] = m.random(-140, 127) elseif c == 'B' or c == 'H' then v[#v + 1] = m.random(-3, 255)
				elseif c == 'i' or c == 'l' or c == 'j' then v[#v + 1] = m.random(-2 ^ (math.min(n, 6) * 8 - 1), 2 ^ (math.min(n, 6) * 8 - 1) - 1)
				elseif c == 'I' or c == 'T' then v[#v + 1] = m.random(0, 2 ^ (math.min(n, 6) * 8) - 1)
				elseif c == 'f' or c == 'd' or c == 'n' then v[#v + 1] = m.random() * 100 - 50
				elseif c == 's' or c == 'z' or c == 'c' then v[#v + 1] = ('abcdefgh'):sub(1, m.random(0, c == 'c' and 6 or 8)) end
			end
			local s = d.pack('string', fmt, unpack(v))
			return fmt, hex(s), d.unpack(fmt, s)
		end)
		many('size', 100, function() local f = '' for _ = 1, 5 do f = f .. kinds[m.random(#kinds)] end return f, d.getPackedSize(f) end)
		many('unpack', 200, function()
			local s = {} for i = 1, 24 do s[i] = string.char(m.random(0, 255)) end
			local f = '' for _ = 1, 4 do f = f .. kinds[m.random(#kinds)] end
			return f, hex(tostring(d.pack('string', 's', bits(d.unpack(f, table.concat(s), m.random(-5, 6))))))
		end)
		for _, c in ipairs { { 'b', 200 }, { 'B', -1 }, { 'i4' }, { 'i4', 'x' }, { 'i4', '12' }, { 'z', 'a\0b' }, { 's1', ('x'):rep(300) }, { 'c2', 'abc' }, { 'c', 'a' }, { 'i17', 1 }, { 'q', 1 }, { 'X' }, { '!8 i3', 1 }, { 'i4', 1.9 }, { 'i4', -1.9 }, { 'z', 12 }, { 'f', 1e40 } } do
			local ok, s = pcall(d.pack, 'string', c[1], c[2])
			say('pack ' .. c[1], ok, ok and hex(s) or s)
		end
		for _, c in ipairs { { 'i4', 'abc' }, { 's', 'abc' }, { 's1', '\9abc' }, { 'i4', 'abcdefgh', 9 }, { 'i4', 'abcdefgh', 10 }, { 'i4', 'abcdefgh', -4 }, { 'i9', ('\255'):rep(8) .. '\1' } } do say('unpack ' .. c[1], pcall(d.unpack, c[1], c[2], c[3])) end
		local all = {} for i = 1, 60 do all[i] = i end
		say('long', hex(d.pack('string', ('h'):rep(60), unpack(all))), d.unpack(('h'):rep(60), d.pack('string', ('h'):rep(60), unpack(all))))
		say('data', d.pack('data', '<i4', 5):getString(), d.unpack('<i4', d.newByteData '\1\2\3\4'))
		for _, s in ipairs { '', '0x', '0xff', '0XFfa', 'abc', 'zz1g', 'a' } do say('unhex ' .. s, hex(d.decode('string', 'hex', s))) end
		local s = {} for i = 0, 255 do s[i + 1] = string.char(i) end
		say('hex all', hex(table.concat(s)), d.decode('string', 'hex', hex(table.concat(s))) == table.concat(s), d.encode('string', 'hex', 'abcdef', 4))
	end
	function tests.messages()
		local c = love.thread.newChannel()
		local function sorted(v)
			if type(v) ~= 'table' then return tostring(v) end
			local out = {}
			for k, x in pairs(v) do out[#out + 1] = sorted(k) .. '=' .. (type(x) == 'userdata' and x:type() or type(x) == 'table' and x.typeOf and x:type() or sorted(x)) end
			table.sort(out)
			return '{' .. table.concat(out, ',') .. '}' .. tostring(getmetatable(v))
		end
		local class = { __index = { hello = 1 } }
		for i, v in ipairs { {}, { 1, 2, 3 }, { a = 1, b = 'two', 3, 4 }, { x = { y = { z = true } }, [false] = 1.5 }, setmetatable({ 5 }, class), { d.newByteData 'abc', n = 1 }, { deep = { { c } } }, 'text', 5, true } do
			c:push(v) say('message ' .. i, sorted(c:peek()), sorted(c:pop()), c:getCount())
		end
		try('function', c.push, c, { print }) try('in table', c.push, c, { a = { b = print } })
		local loop = {} loop.me = loop say('cycle', (pcall(c.push, c, loop)), c:getCount())
		say('one table twice', (function() local t = { 1 } c:push { t, t } return sorted(c:pop()) end)())
	end
end
