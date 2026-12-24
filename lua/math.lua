-- love.math. Triangulation and Bézier curves are in src/curve.blood.
local N = ...
local ffi, api, addr = N.ffi, N.api, N.addr
local mt = {}
local floor, sin, cos, max, min = math.floor, math.sin, math.cos, math.max, math.min

local Generator = N.class 'RandomGenerator'
local random = api.random
local function seed(r, low, high)
	if high == nil then
		-- A number is the whole seed as an integer, as in LÖVE.
		local v = ffi.cast('uint64_t', ffi.cast('int64_t', low))
		low, high = tonumber(v % 4294967296ULL), tonumber(v / 4294967296ULL)
	end
	api.seed(r, low, high)
end
function mt.newRandomGenerator(low, high)
	local g = setmetatable({ r = ffi.new 'b2d_Rng' }, Generator)
	if low then seed(g.r, low, high) else api.seed(g.r, 0xCBBF7A44, 0x0139408D) end
	return g
end
local function range(v, l, u)
	if u ~= nil then return floor(v * (u - l + 1)) + l end
	if l ~= nil then return floor(v * l) + 1 end
	return v
end
local normal_of = api.normal
local function normal(r, stddev, mean) return normal_of(r) * (stddev or 1) + (mean or 0) end
function Generator:random(l, u) return range(random(self.r), l, u) end
function Generator:randomNormal(s, m) return normal(self.r, s, m) end
function Generator:setSeed(low, high) seed(self.r, low, high) end
function Generator:getSeed() return tonumber(self.r.seed % 4294967296ULL), tonumber(self.r.seed / 4294967296ULL) end
function Generator:getState()
	local v = self.r.state
	return ('0x%08x%08x'):format(tonumber(v / 4294967296ULL), tonumber(v % 4294967296ULL))
end
function Generator:setState(s)
	local hex = s:match '^0[xX](%x+)$'
	if not hex then error('Invalid random state: ' .. s, 2) end
	hex = ('0'):rep(16 - #hex) .. hex
	self.r.state = tonumber(hex:sub(1, 8), 16) * 4294967296ULL + tonumber(hex:sub(9), 16)
	self.r.spare = 0
end
local main = mt.newRandomGenerator(os.time())
local r = main.r
function mt.random(l, u) return range(random(r), l, u) end
function mt.randomNormal(s, m) return normal(r, s, m) end
function mt.setRandomSeed(low, high) seed(r, low, high) end
function mt.getRandomSeed() return main:getSeed() end
function mt.getRandomState() return main:getState() end
function mt.setRandomState(s) main:setState(s) end
function mt._getRandomGenerator() return main end

function mt.noise(x, y, z, w)
	if w ~= nil then return api.noise4(x, y, z, w) end
	if z ~= nil then return api.noise3(x, y, z) end
	if y ~= nil then return api.noise2(x, y) end
	return api.noise1(x)
end

local function gamma(convert)
	return function(a, b, c, d)
		if type(a) == 'table' then a, b, c, d = a[1], a[2], a[3], a[4] end
		if b == nil then return convert(a) end
		return convert(a), convert(b), convert(c), d
	end
end
mt.gammaToLinear = gamma(function(c) return c <= 0.04045 and c / 12.92 or ((c + 0.055) / 1.055) ^ 2.4 end)
mt.linearToGamma = gamma(function(c) return c <= 0.0031308 and c * 12.92 or 1.055 * c ^ (1 / 2.4) - 0.055 end)

local function clamp(v) return math.min(math.max(v, 0), 1) end
function mt.colorToBytes(r, g, b, a)
	if type(r) == 'table' then r, g, b, a = r[1], r[2], r[3], r[4] end
	local floor = math.floor
	return floor(clamp(r) * 255 + 0.5), floor(clamp(g) * 255 + 0.5), floor(clamp(b) * 255 + 0.5), a and floor(clamp(a) * 255 + 0.5)
end
function mt.colorFromBytes(r, g, b, a)
	if type(r) == 'table' then r, g, b, a = r[1], r[2], r[3], r[4] end
	local floor = math.floor
	return clamp(floor(r + 0.5) / 255), clamp(floor(g + 0.5) / 255), clamp(floor(b + 0.5) / 255), a and clamp(floor(a + 0.5) / 255)
end

-- Points go to the engine as floats. `work` is scratch space for them.
local new_table = require 'table.new'
local room, work, work_at = 0, nil, 0
local floats = ffi.typeof 'float[?]'
local function scratch(n)
	if n > room then
		room = max(n, room * 2, 1024)
		work = floats(room)
		work_at = addr(work)
	end
	return work
end
--- Put points, given in any of the usual ways, into the scratch space. It gets room for
--- `times` as many. Returns the number of points.
local function points(times, a, ...)
	local v = type(a) == 'table' and a or { a, ... }
	if type(v[1]) == 'table' then
		local f = scratch(#v * 2 * times)
		for i = 1, #v do f[i * 2 - 2], f[i * 2 - 1] = v[i][1], v[i][2] end
		return #v
	end
	local n = floor(#v / 2)
	local f = scratch(n * 2 * times)
	for i = 1, n * 2 do f[i - 1] = v[i] end
	return n
end
function mt.triangulate(...)
	local n = points(7, ...)
	if n < 3 then error('Need at least 3 vertices to triangulate', 2) end
	local from = n * 2
	local made = tonumber(api.triangulate(work_at, n, work_at + n * 8, work_at + n * 32))
	if made == 0 then error('Cannot triangulate polygon.', 2) end
	local out, f = new_table(made, 0), work
	for i = 1, made do
		out[i] = { f[from], f[from + 1], f[from + 2], f[from + 3], f[from + 4], f[from + 5] }
		from = from + 6
	end
	return out
end
function mt.isConvex(...)
	local n = points(1, ...)
	return n >= 3 and api.convex(work_at, n) ~= 0
end

-- Transforms hold a, b, c, d, x, y: a point goes to (a*px + c*py + x, b*px + d*py + y).
-- One that is not flat holds `full` instead: 4x4 numbers, column by column.
local Transform = N.class 'Transform'
local identity = { 1, 0, 0, 1, 0, 0 }
local abs = math.abs
function N.widen(a, b, c, d, x, y) return ffi.new('float[16]', a, b, 0, 0, c, d, 0, 0, 0, 0, 1, 0, x, y, 0, 1) end
function N.times(a, b)
	local o = ffi.new 'float[16]'
	for c = 0, 12, 4 do for r = 0, 3 do o[c + r] = a[r] * b[c] + a[r + 4] * b[c + 1] + a[r + 8] * b[c + 2] + a[r + 12] * b[c + 3] end end
	return o
end
--- Where a point of the flat world shows up.
function N.project(f, x, y)
	local w = f[3] * x + f[7] * y + f[15]
	return (f[0] * x + f[4] * y + f[12]) / w, (f[1] * x + f[5] * y + f[13]) / w
end
--- The point of the flat world that shows up at (x, y).
function N.unproject(f, x, y)
	local a, b, c = f[0] - x * f[3], f[4] - x * f[7], f[12] - x * f[15]
	local d, e, h = f[1] - y * f[3], f[5] - y * f[7], f[13] - y * f[15]
	local k = a * e - b * d
	return (b * h - c * e) / k, (c * d - a * h) / k
end
local function invert(m)
	local a, o = {}, ffi.new 'float[16]'
	for r = 0, 3 do a[r] = {} for c = 0, 3 do a[r][c], a[r][c + 4] = m[c * 4 + r], r == c and 1 or 0 end end
	for c = 0, 3 do
		local best = c
		for r = c + 1, 3 do if abs(a[r][c]) > abs(a[best][c]) then best = r end end
		a[c], a[best] = a[best], a[c]
		local k = 1 / a[c][c]
		for i = 0, 7 do a[c][i] = a[c][i] * k end
		for r = 0, 3 do if r ~= c then
			local f = a[r][c]
			for i = 0, 7 do a[r][i] = a[r][i] - f * a[c][i] end
		end end
	end
	for r = 0, 3 do for c = 0, 3 do o[c * 4 + r] = a[r][c + 4] end end
	return o
end
--- Take 4x4 numbers, and hold them as a flat transform if they are one.
local function hold(t, f)
	if abs(f[2]) + abs(f[3]) + abs(f[6]) + abs(f[7]) + abs(f[8]) + abs(f[9]) + abs(f[11]) + abs(f[14]) < 0.00001 and abs(f[10] - 1) + abs(f[15] - 1) < 0.00001 then
		local m = t.m
		m[0], m[1], m[2], m[3], m[4], m[5], t.full = f[0], f[1], f[4], f[5], f[12], f[13], nil
	else
		t.full = f
	end
	return t
end
local function multiply(t, a, b, c, d, x, y)
	if t.full then return hold(t, N.times(t.full, N.widen(a, b, c, d, x, y))) end
	local m = t.m
	m[0], m[1], m[2], m[3], m[4], m[5] = m[0] * a + m[2] * b, m[1] * a + m[3] * b, m[0] * c + m[2] * d, m[1] * c + m[3] * d,
		m[0] * x + m[2] * y + m[4], m[1] * x + m[3] * y + m[5]
	return t
end
function mt.newTransform(...)
	local t = setmetatable({ m = ffi.new('float[6]', identity) }, Transform)
	if select('#', ...) > 0 then t:setTransformation(...) end
	return t
end
--- The flat part.
function Transform:_six()
	local f = self.full
	if f then return f[0], f[1], f[4], f[5], f[12], f[13] end
	local m = self.m
	return m[0], m[1], m[2], m[3], m[4], m[5]
end
function Transform:_matrix() return self.full or N.widen(self:_six()) end
function Transform:clone()
	local t = mt.newTransform()
	ffi.copy(t.m, self.m, 24)
	t.full = self.full and ffi.new('float[16]', self.full)
	return t
end
function Transform:reset() ffi.copy(self.m, ffi.new('float[6]', identity), 24) self.full = nil return self end
function Transform:translate(x, y) return multiply(self, 1, 0, 0, 1, x, y) end
function Transform:rotate(r) local c, s = cos(r), sin(r) return multiply(self, c, s, -s, c, 0, 0) end
function Transform:scale(x, y) return multiply(self, x, 0, 0, y or x, 0, 0) end
function Transform:shear(x, y) return multiply(self, 1, y, x, 1, 0, 0) end
function Transform:apply(t)
	if t.full then return hold(self, N.times(self:_matrix(), t.full)) end
	return multiply(self, t:_six())
end
function Transform:setTransformation(x, y, r, sx, sy, ox, oy, kx, ky)
	x, y, r, sx, ox, oy, kx, ky = x or 0, y or 0, r or 0, sx or 1, ox or 0, oy or 0, kx or 0, ky or 0
	sy = sy or sx
	local c, s, m = cos(r), sin(r), self.m
	m[0], m[1], m[2], m[3] = c * sx - ky * s * sy, s * sx + ky * c * sy, kx * c * sx - s * sy, kx * s * sx + c * sy
	m[4], m[5] = x - ox * m[0] - oy * m[2], y - ox * m[1] - oy * m[3]
	self.full = nil
	return self
end
function Transform:inverse()
	local m, t = self.m, mt.newTransform()
	if self.full then return hold(t, invert(self.full)) end
	local k = 1 / (m[0] * m[3] - m[1] * m[2])
	local o = t.m
	o[0], o[1], o[2], o[3] = m[3] * k, -m[1] * k, -m[2] * k, m[0] * k
	o[4], o[5] = (m[2] * m[5] - m[3] * m[4]) * k, (m[1] * m[4] - m[0] * m[5]) * k
	return t
end
function Transform:transformPoint(x, y)
	if self.full then return N.project(self.full, x, y) end
	local m = self.m
	return m[0] * x + m[2] * y + m[4], m[1] * x + m[3] * y + m[5]
end
function Transform:inverseTransformPoint(x, y)
	if self.full then return N.unproject(self.full, x, y) end
	return self:inverse():transformPoint(x, y)
end
function Transform:isAffine2DTransform() return self.full == nil end
function Transform:getMatrix()
	local f = self:_matrix()
	return f[0], f[4], f[8], f[12], f[1], f[5], f[9], f[13], f[2], f[6], f[10], f[14], f[3], f[7], f[11], f[15]
end
local layouts = N.enum('matrix layout', { 'row', 'column' })
function Transform:setMatrix(layout, ...)
	local v = { layout, ... }
	local by_column = false
	if type(layout) == 'string' then by_column = layouts[layout] == 1 table.remove(v, 1) end
	if type(v[1]) == 'table' then
		v = v[1]
		if type(v[1]) == 'table' then local f = {} for _, row in ipairs(v) do for _, x in ipairs(row) do f[#f + 1] = x end end v = f end
	end
	local f = ffi.new 'float[16]'
	for i = 1, 16 do
		local x = v[i]
		if type(x) ~= 'number' then N.bad(i + 1, 'setMatrix', 'number', x) end
		if by_column then f[i - 1] = x else f[(i - 1) % 4 * 4 + math.floor((i - 1) / 4)] = x end
	end
	return hold(self, f)
end
Transform.__mul = function(a, b) return a:clone():apply(b) end

-- A curve holds its `n` points as floats in `p`, at address `at`.
local Curve = N.class 'BezierCurve'
local function curve(n, from)
	local size = max(n, 4) * 2
	local p = floats(size)
	ffi.copy(p, from, n * 8)
	return setmetatable({ p = p, at = addr(p), n = n, size = size }, Curve)
end
function mt.newBezierCurve(...)
	local n = points(1, ...)
	return curve(n, work)
end
local function index(c, i)
	if c.n == 0 then error('Curve contains no control points.', 3) end
	return (i > 0 and i - 1 or i) % c.n * 2
end
local function enough(c) if c.n < 2 then error('Invalid Bezier curve: Not enough control points.', 3) end end
function Curve:getDegree() return self.n - 1 end
function Curve:getControlPointCount() return self.n end
function Curve:getControlPoint(i) i = index(self, i) return self.p[i], self.p[i + 1] end
function Curve:setControlPoint(i, x, y) i = index(self, i) self.p[i], self.p[i + 1] = x, y end
function Curve:insertControlPoint(x, y, i)
	i = i or -1
	if i > 0 then i = i - 1 end
	if self.n == 0 then i = 0 elseif i < 0 then i = i % self.n elseif i > self.n then i = (i - 1) % self.n + 1 end
	if (self.n + 1) * 2 > self.size then
		self.size = self.size * 2
		local p = floats(self.size)
		ffi.copy(p, self.p, self.n * 8)
		self.p, self.at = p, addr(p)
	end
	local p = self.p
	for k = self.n * 2 - 1, i * 2, -1 do p[k + 2] = p[k] end
	p[i * 2], p[i * 2 + 1] = x, y
	self.n = self.n + 1
end
function Curve:removeControlPoint(i)
	i = index(self, i)
	local p = self.p
	self.n = self.n - 1
	for k = i, self.n * 2 - 1 do p[k] = p[k + 2] end
end
function Curve:translate(x, y)
	local f = scratch(2)
	f[0], f[1] = x, y
	x, y = f[0], f[1]
	for i = 0, self.n * 2 - 1, 2 do self.p[i], self.p[i + 1] = self.p[i] + x, self.p[i + 1] + y end
end
function Curve:rotate(a, ox, oy) api.curve_turn(self.at, self.n, cos(a), sin(a), ox or 0, oy or 0) end
function Curve:scale(k, ox, oy) api.curve_turn(self.at, self.n, k, 0, ox or 0, oy or 0) end
function Curve:getDerivative()
	local p, n = self.p, self.n - 1
	if n < 1 then error('Cannot derive a curve of degree < 1.', 2) end
	local f = scratch(n * 2)
	-- In two steps, as each one rounds to a float.
	for i = 0, n * 2 - 1 do f[i] = p[i + 2] - p[i] f[i] = f[i] * n end
	return curve(n, f)
end
local dot = ffi.new 'b2d_Dot'
function Curve:evaluate(t)
	if t < 0 or t > 1 then error('Invalid evaluation parameter: must be between 0 and 1', 2) end
	enough(self)
	local n = self.n
	ffi.copy(scratch(n * 2), self.p, n * 8)
	api.curve_at(work_at, n, t, dot)
	return dot.x, dot.y
end
function Curve:getSegment(a, b)
	if a < 0 or b > 1 then error('Invalid segment parameters: must be between 0 and 1', 2) end
	if b <= a then error('Invalid segment parameters: t1 must be smaller than t2', 2) end
	local c = curve(self.n, self.p)
	scratch(c.n * 2)
	api.curve_part(c.at, c.n, a, b, work_at)
	return c
end
--- Draw the whole curve into the scratch space; returns the number of points, and where
--- they start.
local function render(c, depth)
	depth = max(floor(depth or 5), 0)
	local n = c.n
	scratch(n * 2 + ((n - 1) * 2 ^ depth + 1) * 2)
	return tonumber(api.curve_render(c.at, n, depth, work_at, work_at + n * 8)), n * 2
end
local function list(from, to)
	local out, f = new_table(max(to - from, 0), 0), work
	from = from - 1
	for i = 1, to - from - 1 do out[i] = f[from + i] end
	return out
end
function Curve:render(depth)
	enough(self)
	local n, at = render(self, depth)
	return list(at, at + n * 2)
end
function Curve:renderSegment(a, b, depth)
	enough(self)
	if a == b then return {} end
	local n, at = render(self, depth)
	if a > b then return list(at, at + n * 2) end
	return list(at + floor(a * n) * 2, at + floor(b * n + 0.5) * 2)
end
function mt.compress(raw, format, level) return N.use 'data'.compress('data', format or 'lz4', raw, level) end
function mt.decompress(a, format) if type(a) == 'table' and a.format then return love.data.decompress('string', a) end return N.use 'data'.decompress('string', format, a) end
return mt
