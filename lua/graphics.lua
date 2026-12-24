-- love.graphics: names, defaults and checks. The work is done in src/
local N = ...
local ffi, api, E, class, enum, addr = N.ffi, N.api, N.E, N.class, N.enum, N.addr
local Shaders = N.load 'shader'
local g = {}
love.graphics = g

local st, m = E.st, E.m
local flush, set_color, draw_quad, draw_layer = api.flush, api.color, api.draw, api.draw_layer
local print_text, rect, ellipse = api.print, api.rect, api.ellipse
local type, tonumber, getmetatable, max, min, floor = type, tonumber, getmetatable, math.max, math.min, math.floor
local new = ffi.new

local formats = {
	r8 = 0, rg8 = 1, rgba8 = 2, srgba8 = 3, r16 = 4, rg16 = 5, rgba16 = 6, r16f = 7, rg16f = 8, rgba16f = 9, r32f = 10,
	rg32f = 11, rgba32f = 12, la8 = 13, rgba4 = 14, rgb5a1 = 15, rgb565 = 16, rgb10a2 = 17, rg11b10f = 18, depth24stencil8 = 19,
	depth16 = 20, depth24 = 21, depth32f = 22, depth32fstencil8 = 23, normal = 2, hdr = 9, stencil8 = 19,
}
local sizes = { [0] = 1, 2, 4, 4, 2, 4, 8, 2, 4, 8, 4, 8, 16, 2, 2, 2, 2, 4, 4, 4, 2, 4, 4, 8 }
N.formats, N.format_sizes = formats, sizes

local ORIGIN = new('b2d_Mat', { 1, 0, 0, 1, 0, 0, 1 })
local kinds = enum('texture type', { '2d', 'array', 'cube', 'volume' })
local filters = enum('filter mode', { 'nearest', 'linear' })
local wraps = { clamp = 0x812F, clampzero = 0x812D, ['repeat'] = 0x2901, mirroredrepeat = 0x8370 }
local compares = enum('compare mode', { 'always', 'equal', 'less', 'lequal', 'gequal', 'greater', 'notequal', 'never' })
local prims = { points = 0, strip = 5, triangles = 4, fan = 6 }
local fills = enum('draw mode', { 'fill', 'line' })
local aligns = enum('alignment', { 'left', 'center', 'right', 'justify' }, 1)

-- What is current, with its references, beside the numbers in the engine block.
local font, shader, target
local window_target = { fbo = 0, colors = {}, n = 0 }
target = window_target
local filter_min, filter_mag, filter_aniso = 'linear', 'linear', 1
local texture_bytes, n_images, n_canvases, n_fonts = 0, 0, 0, 0

local function broken() if E.count ~= 0 then flush(E) end E.dirty = 1 end

-- Transforms and state ---------------------------------------------------

local DEPTH = 128
-- A transform that is not flat (one with depth or perspective) is a 4x4 matrix that
-- the GPU applies after the flat `E.m`. It is `false` until a game uses one.
local deep, ever_deep, deep_serial, deeps = false, false, 0, {}
for i = 0, DEPTH do deeps[i] = false end
local function set_deep(d)
	if d == deep then return end
	broken()
	deep = d
	if d then
		ever_deep, deep_serial = true, deep_serial % 0x7FFFFFFF + 1
		ffi.copy(E.full, d, 64)
		E.deep = deep_serial
	else
		E.deep = 0
	end
end
--- The current transform as 16 numbers, column by column.
local function whole()
	local f = N.widen(m.a, m.b, m.c, m.d, m.x, m.y)
	return deep and N.times(deep, f) or f
end
local mats, saved = new('b2d_Mat[?]', DEPTH), new('b2d_State[?]', DEPTH)
local all, fonts, shaders, targets, top = {}, {}, {}, {}, 0

local use_target
function g.push(kind)
	if top >= DEPTH then error('Maximum stack depth reached! (more pushes than pops?)', 2) end
	mats[top] = m
	if ever_deep then deeps[top] = deep end
	if kind == 'all' then
		saved[top] = st
		all[top], fonts[top], shaders[top], targets[top] = true, font, shader, target
	elseif kind == nil or kind == 'transform' then
		all[top] = false
	else
		error("Invalid graphics stack type '" .. tostring(kind) .. "'", 2)
	end
	top = top + 1
end
function g.pop()
	if top == 0 then error('Minimum stack depth reached! (more pops than pushes?)', 2) end
	top = top - 1
	E.m = mats[top]
	if ever_deep then set_deep(deeps[top]) end
	if all[top] then
		if targets[top] ~= target then use_target(targets[top]) end
		if shaders[top] ~= shader then g.setShader(shaders[top]) end
		font = fonts[top]
		api.restore(E, saved[top])
	end
end
function g.getStackDepth() return top end
function g.origin()
	E.m = ORIGIN
	if deep then set_deep(false) end
end
function g.translate(x, y) api.translate(E, x, y) end
function g.scale(x, y) api.scale(E, x, y or x) end
function g.rotate(r) api.rotate(E, r) end
function g.shear(x, y) api.shear(E, x, y) end
function g.applyTransform(t)
	if t.full then
		set_deep(N.times(whole(), t.full))
		E.m = ORIGIN
	else
		api.apply(E, 1, t:_six())
	end
end
function g.replaceTransform(t)
	if t.full then
		set_deep(ffi.new('float[16]', t.full))
		E.m = ORIGIN
	else
		if deep then set_deep(false) end
		api.apply(E, 0, t:_six())
	end
end
local f2 = new 'float[2]'
function g.transformPoint(x, y)
	if deep then return N.project(whole(), x, y) end
	f2[0], f2[1] = m.a * x + m.c * y + m.x, m.b * x + m.d * y + m.y
	return f2[0], f2[1]
end
function g.inverseTransformPoint(x, y)
	if deep then return N.unproject(whole(), x, y) end
	local k = 1 / (m.a * m.d - m.b * m.c)
	x, y = x - m.x, y - m.y
	f2[0], f2[1] = (m.d * x - m.c * y) * k, (m.a * y - m.b * x) * k
	return f2[0], f2[1]
end

function g.setColor(r, green, b, a)
	if type(r) == 'table' then r, green, b, a = r[1], r[2], r[3], r[4] end
	set_color(E, r, green, b, a or 1)
end
function g.getColor() local c = st.color return c[0], c[1], c[2], c[3] end
function g.setBackgroundColor(r, green, b, a)
	if type(r) == 'table' then r, green, b, a = r[1], r[2], r[3], r[4] end
	local c = st.back
	c[0], c[1], c[2], c[3] = r, green, b, a or 1
end
function g.getBackgroundColor() local c = st.back return c[0], c[1], c[2], c[3] end

local blends = enum('blend mode', { 'alpha', 'add', 'subtract', 'multiply', 'lighten', 'darken', 'screen', 'replace', 'none' })
function g.setBlendMode(mode, alpha)
	local v = blends[mode]
	if alpha == 'premultiplied' then v = v + 256
	elseif alpha ~= nil and alpha ~= 'alphamultiply' then error("Invalid blend alpha mode '" .. tostring(alpha) .. "'", 2)
	elseif v >= 3 and v <= 5 then error(("The '%s' blend mode must be used with premultiplied alpha."):format(mode), 2) end
	if st.blend ~= v then broken() st.blend = v end
end
function g.getBlendMode()
	local v = st.blend
	return blends.names[v % 256], v >= 256 and 'premultiplied' or 'alphamultiply'
end
function g.setColorMask(r, green, b, a)
	local v = 15
	if r ~= nil then v = (r and 1 or 0) + (green and 2 or 0) + (b and 4 or 0) + (a and 8 or 0) end
	if st.mask ~= v then broken() st.mask = v end
end
function g.getColorMask()
	local v = st.mask
	return v % 2 >= 1, v % 4 >= 2, v % 8 >= 4, v >= 8
end
function g.setScissor(x, y, w, h)
	if x == nil then
		if st.scissor ~= 0 then broken() st.scissor = 0 end
		return
	end
	if w < 0 or h < 0 then error("Can't set scissor with negative width and/or height.", 2) end
	x, y, w, h = floor(x), floor(y), floor(w), floor(h)
	if st.scissor == 0 or st.sx ~= x or st.sy ~= y or st.sw ~= w or st.sh ~= h then
		broken()
		st.scissor, st.sx, st.sy, st.sw, st.sh = 1, x, y, w, h
	end
end
function g.getScissor()
	if st.scissor ~= 0 then return st.sx, st.sy, st.sw, st.sh end
end
function g.intersectScissor(x, y, w, h)
	if st.scissor ~= 0 then
		local x2, y2 = min(x + w, st.sx + st.sw), min(y + h, st.sy + st.sh)
		x, y = max(x, st.sx), max(y, st.sy)
		w, h = max(x2 - x, 0), max(y2 - y, 0)
	end
	g.setScissor(x, y, w, h)
end
function g.setDepthMode(compare, write)
	local v = compare and compares[compare] or 0
	local w = write and 1 or 0
	if st.depth ~= v or st.depth_write ~= w then broken() st.depth, st.depth_write = v, w end
end
function g.getDepthMode() return compares.names[st.depth], st.depth_write ~= 0 end
function g.setStencilTest(compare, value)
	local v, n = compare and compares[compare] or 0, value or 0
	if st.stencil ~= v or st.stencil_value ~= n then broken() st.stencil, st.stencil_value = v, n end
end
function g.getStencilTest() return compares.names[st.stencil], st.stencil_value end
local stencils = enum('stencil draw action', { 'replace', 'increment', 'decrement', 'incrementwrap', 'decrementwrap', 'invert' }, 1)
function g.stencil(fn, action, value, keep)
	if not (target.n == 0 and N.window_stencil or target.stencil) then
		error('Drawing to the stencil buffer needs a stencil buffer: set t.window.stencil in love.conf, or stencil=true in setCanvas.', 2)
	end
	if not keep then g.clear(false, true, false) elseif type(keep) == 'number' then g.clear(false, keep, false) end
	broken()
	E.stencil_draw, E.stencil_ref = stencils[action or 'replace'], value or 1
	fn()
	broken()
	E.stencil_draw = 0
end
function g.setMeshCullMode(mode)
	local v = mode == 'none' and 0 or mode == 'back' and 1 or mode == 'front' and 2 or error('Invalid cull mode', 2)
	st.cull = v
end
function g.getMeshCullMode() return ({ [0] = 'none', 'back', 'front' })[st.cull] end
function g.setFrontFaceWinding(w)
	local v = w == 'cw' and 1 or w == 'ccw' and 0 or error('Invalid vertex winding', 2)
	if st.winding ~= v then broken() st.winding = v end
end
function g.getFrontFaceWinding() return st.winding == 1 and 'cw' or 'ccw' end
function g.setWireframe(on)
	local v = on and 1 or 0
	if st.wire ~= v then broken() st.wire = v end
end
function g.isWireframe() return st.wire ~= 0 end
function g.setLineWidth(w) st.line_width = w end
function g.getLineWidth() return st.line_width end
local styles, joins = enum('line style', { 'smooth', 'rough' }), enum('line join', { 'miter', 'bevel', 'none' })
function g.setLineStyle(s) st.line_style = styles[s] end
function g.getLineStyle() return styles.names[st.line_style] end
function g.setLineJoin(s) st.line_join = joins[s] end
function g.getLineJoin() return joins.names[st.line_join] end
function g.setPointSize(s) if st.point ~= s then broken() st.point = s end end
function g.getPointSize() return st.point end
function g.setDefaultFilter(a, b, c)
	local _ = filters[a], filters[b or a]
	filter_min, filter_mag, filter_aniso = a, b or a, c or 1
end
local mip_default, mip_sharpness = 'linear', 0
function g.setDefaultMipmapFilter(f, sharpness)
	mip_default, mip_sharpness = f and filters.names[filters[f]], sharpness or 0
end
function g.getDefaultMipmapFilter() return mip_default or 'none', mip_sharpness end
function g.getDefaultFilter() return filter_min, filter_mag, filter_aniso end

local function defaults()
	ffi.fill(st, ffi.sizeof(st))
	st.color, st.rgba, st.mask, st.line_width, st.point = { 1, 1, 1, 1 }, 0xFFFFFFFF, 15, 1, 1
	st.back = { 0, 0, 0, 1 }
	E.dirty = 1
end
function g.reset()
	flush(E)
	use_target(window_target)
	g.setShader()
	defaults()
	font = nil
	g.origin()
end

-- Textures ---------------------------------------------------------------

local Drawable = class 'Drawable'
local Texture = class('Texture', Drawable)
local Image, Canvas = class('Image', Texture), class('Canvas', Texture)
local Quad = class 'Quad'
local serial = 0

-- What each texture holds, for `getStats`; it goes when the texture does.
local held = {}
local function key(h) return tonumber(addr(h)) end
local function drop_texture(h)
	local k = key(h)
	texture_bytes, held[k] = texture_bytes - (held[k] or 0), nil
	api.tex_free(E, h)
end
local function image_gone(h) n_images = n_images - 1 drop_texture(h) end
local function hold(h, bytes)
	texture_bytes = texture_bytes + bytes
	held[key(h)] = bytes
end

local function setup(t, kind, w, h, layers, mips, format, scale)
	serial = serial + 1
	t.serial, t.kind, t.format, t.layers, t.mips, t.scale = serial, kind, format, layers, mips, scale or 1
	t.pw, t.ph, t.w, t.h2 = w, h, floor(w / t.scale + 0.5), floor(h / t.scale + 0.5)
	t.q = new('b2d_Quad', { 0, 0, t.w, t.h2, t.w, t.h2, 0, 0, 1, 1 })
	t.wrap_u, t.wrap_v, t.wrap_w = 'clamp', 'clamp', 'clamp'
	t.h = new 'b2d_Tex'
end
local function allocate(t)
	local code, bytes
	local srgb = E.gamma ~= 0 and t.linear == false
	if t.packed then
		local k = t.packed
		t.inner = srgb and k.srgb or k.gl
		code = api.tex_new_packed(E, t.h, kinds[t.kind], t.pw, t.ph, t.layers, t.mips, t.inner)
		bytes = k.bytes / (k.bw * k.bh)
	else
		local format = formats[t.format]
		code = api.tex_new(E, t.h, kinds[t.kind], t.pw, t.ph, t.layers, t.mips, format == 2 and srgb and 3 or format)
		bytes = sizes[format]
	end
	if code ~= 0 then error(('Cannot create texture (OpenGL error 0x%x)'):format(code), 3) end
	t.id = t.h.id
	hold(t.h, t.pw * t.ph * t.layers * bytes * (t.mips > 1 and 1.33334 or 1))
	t:setWrap 'clamp'
end

function Texture:setFilter(a, b, aniso)
	b = b or a
	local lo, hi = filters[a], filters[b]
	self.min, self.mag, self.aniso = a, b, aniso or 1
	local v = 0x2600 + lo
	if self.mips and self.mips > 1 and self.mip_filter then v = 0x2700 + lo + filters[self.mip_filter] * 2 end
	api.tex_param(E, self.h, 0x2801, v)
	api.tex_param(E, self.h, 0x2800, 0x2600 + hi)
	if self.aniso > 1 or self.had_aniso then
		self.had_aniso = true
		api.tex_paramf(E, self.h, 0x84FE, max(1, min(self.aniso, 16)))
	end
end
function Texture:getFilter() return self.min, self.mag, self.aniso end
function Texture:setMipmapFilter(f, sharpness)
	self.mip_filter, self.sharpness = f, sharpness or 0
	self:setFilter(self.min, self.mag, self.aniso)
	api.tex_paramf(E, self.h, 0x8501, -self.sharpness)
end
function Texture:getMipmapFilter() return self.mip_filter or 'none', self.sharpness or 0 end
function Texture:setWrap(a, b, c)
	b, c = b or a, c or a
	if not (wraps[a] and wraps[b] and wraps[c]) then error('Invalid wrap mode', 2) end
	self.wrap_u, self.wrap_v, self.wrap_w = a, b, c
	api.tex_param(E, self.h, 0x2802, wraps[a])
	api.tex_param(E, self.h, 0x2803, wraps[b])
	api.tex_param(E, self.h, 0x8072, wraps[c])
end
function Texture:getWrap() return self.wrap_u, self.wrap_v, self.wrap_w end
function Texture:getWidth(mip) return max(1, floor(self.w / 2 ^ ((mip or 1) - 1))) end
function Texture:getHeight(mip) return max(1, floor(self.h2 / 2 ^ ((mip or 1) - 1))) end
function Texture:getDimensions(mip) return self:getWidth(mip), self:getHeight(mip) end
function Texture:getPixelWidth(mip) return max(1, floor(self.pw / 2 ^ ((mip or 1) - 1))) end
function Texture:getPixelHeight(mip) return max(1, floor(self.ph / 2 ^ ((mip or 1) - 1))) end
function Texture:getPixelDimensions(mip) return self:getPixelWidth(mip), self:getPixelHeight(mip) end
function Texture:getDPIScale() return self.scale end
function Texture:getTextureType() return self.kind end
function Texture:getFormat() return self.format end
function Texture:getLayerCount() return self.kind == 'array' and self.layers or 1 end
function Texture:getDepth() return self.kind == 'volume' and self.layers or 1 end
function Texture:getMipmapCount() return self.mips end
function Texture:isReadable() return self.id ~= 0 end
function Texture:setDepthSampleMode(mode)
	self.depth_mode = mode
	api.tex_param(E, self.h, 0x884C, mode and 0x884E or 0)
	if mode then api.tex_param(E, self.h, 0x884D, ({ always = 0x207, equal = 0x202, less = 0x201, lequal = 0x203, gequal = 0x206, greater = 0x204, notequal = 0x205, never = 0x200 })[mode]) end
end
function Texture:getDepthSampleMode() return self.depth_mode end
function Texture:_draw(x, y, r, sx, sy, ox, oy, kx, ky)
	if self.kind == 'array' then
		return draw_layer(E, self.q, self.id, 0, x, y, r, sx, sy, ox, oy, kx, ky)
	end
	draw_quad(E, self.q, self.id, x, y, r, sx, sy, ox, oy, kx, ky)
end

-- One level of one slice: an ImageData, or a level of a CompressedImageData.
local packed, is_supported = N.compressed.formats, nil
local function piece(d, mip)
	if d.levels then
		local w, h = d:getDimensions(mip)
		local at, n = d:_level(mip)
		return { w = w, h = h, format = d.format, at = at, n = n, packed = packed[d.format] }
	end
	return { w = d.w, h = d.h, format = d.format, at = d.b.data }
end
local function scale_of(name)
	return type(name) == 'string' and tonumber(name:match '@(%d+)x%.[^.]*$') or 1
end
--- ImageData or CompressedImageData from one of those, a file name or a file; and the scale in its name.
local function pixels(v)
	if type(v) == 'table' and (v._name == 'ImageData' or v._name == 'CompressedImageData') then return v, 1 end
	local im = N.use 'image'
	local bytes, name = N.contents(v, 'newImage')
	if N.compressed.is(bytes) then return im.newCompressedData(v), scale_of(name) end
	return im.newImageData(v), scale_of(name)
end

--- LÖVE's checks on what makes up a texture. Returns whether every level is given.
local function validate(kind, slices)
	local count = #slices
	if count == 0 or #slices[1] == 0 then error('At least one ImageData or CompressedImageData is required!', 4) end
	if kind == 'cube' and count ~= 6 then error('Cube textures must have exactly 6 sides.', 4) end
	local first = slices[1][1]
	local w, h, mips = first.w, first.h, #slices[1]
	local want = floor(math.log(max(w, h, kind == 'volume' and count or 1)) / math.log(2) + 1e-9) + 1
	if mips ~= want and mips ~= 1 then error(('Image does not have all required mipmap levels (expected %d, got %d)'):format(want, mips), 4) end
	if kind == 'cube' and w ~= h then error('Cube images must have equal widths and heights for each cube face.', 4) end
	for i, levels in ipairs(slices) do
		if #levels ~= mips then error('All Image layers must have the same mipmap count.', 4) end
		for m, p in ipairs(levels) do
			local mw, mh = max(floor(w / 2 ^ (m - 1)), 1), max(floor(h / 2 ^ (m - 1)), 1)
			if p.w ~= mw then error(('Width of image data (slice %d, mipmap level %d) is incorrect (expected %d, got %d)'):format(i, m, mw, p.w), 4) end
			if p.h ~= mh then error(('Height of image data (slice %d, mipmap level %d) is incorrect (expected %d, got %d)'):format(i, m, mh, p.h), 4) end
			if p.format ~= first.format then error('All Image slices and mipmaps must have the same pixel format.', 4) end
		end
	end
	return mips == want
end
local function put(t, p, level, slice, x, y)
	if p.packed then
		api.tex_put_packed(E, t.h, t.inner, level, slice, p.w, p.h, p.n, p.at)
	else
		api.tex_put(E, t.h, formats[p.format], level, slice, x, y, p.w, p.h, p.at)
	end
end

local function make_image(kind, slices, settings, scale)
	-- slices[slice][mip] is a piece.
	local full = validate(kind, slices)
	settings = settings or {}
	local first = slices[1][1]
	local w, h = first.w, first.h
	local linear = settings.linear and true or false
	if not is_supported(first.format) then
		error(('Cannot create image: %s%s images are not supported on this system.'):format(E.gamma ~= 0 and not linear and 'sRGB ' or '', first.format), 3)
	end
	if kind == 'volume' and first.packed and not first.format:find '^BC[67]' then
		-- OpenGL has no 3D textures in the others.
		error('Cannot create image (OpenGL error: invalid operation)', 3)
	end
	local t = setmetatable({}, Image)
	t.given = full
	local mips = full and #slices[1] or settings.mipmaps and not first.packed and floor(math.log(max(w, h, kind == 'volume' and #slices or 1)) / math.log(2) + 1e-9) + 1 or 1
	setup(t, kind, w, h, #slices, mips, first.format, type(settings.dpiscale) == 'number' and settings.dpiscale or scale)
	t.linear, t.packed = linear, first.packed
	allocate(t)
	t.mip_filter = mips > 1 and mip_default or nil
	t:setFilter(filter_min, filter_mag, filter_aniso)
	for i, levels in ipairs(slices) do
		for level, p in ipairs(levels) do put(t, p, level - 1, i - 1, 0, 0) end
	end
	t.auto = mips > 1 and not full
	if t.auto then api.tex_mips(E, t.h) end
	n_images = n_images + 1
	ffi.gc(t.h, image_gone)
	return t
end
--- The usual case of the above: one picture without settings.
local QuadType, TexType, clamp = ffi.typeof 'b2d_Quad', ffi.typeof 'b2d_Tex', 0x812F
local function quick_image(d, scale)
	local w, h, format = d.w, d.h, d.format
	local code = formats[format]
	local inside = E.gamma ~= 0 and code == 2 and 3 or code
	local tex = TexType()
	local bad = api.tex_quick(E, tex, w, h, inside, code, 0x2600 + filters[filter_min], 0x2600 + filters[filter_mag], d.b.data)
	if bad ~= 0 then error(('Cannot create texture (OpenGL error 0x%x)'):format(bad), 3) end
	hold(tex, w * h * sizes[code])
	n_images, serial = n_images + 1, serial + 1
	local sw, sh = floor(w / scale + 0.5), floor(h / scale + 0.5)
	return setmetatable({
		serial = serial, kind = '2d', format = format, layers = 1, mips = 1, scale = scale,
		pw = w, ph = h, w = sw, h2 = sh, q = QuadType(0, 0, sw, sh, sw, sh, 0, 0, 1, 1),
		wrap_u = 'clamp', wrap_v = 'clamp', wrap_w = 'clamp', min = filter_min, mag = filter_mag, aniso = 1,
		h = ffi.gc(tex, image_gone), id = tex.id, linear = false, given = w == 1 and h == 1, auto = false,
	}, Image)
end
function Image:_free()
	ffi.gc(self.h, nil)
	image_gone(self.h)
	self.id = nil
end

--- Every level of compressed data, or only the first when mipmaps are not asked for.
local function levels_of(d, settings)
	local out = {}
	for i = 1, d.levels and settings and settings.mipmaps and d:getMipmapCount() or 1 do out[i] = piece(d, i) end
	return out
end
function g.newImage(src, settings)
	if type(src) == 'table' and not src._name then
		local levels, scale = {}, nil
		for i = 1, max(#src, 1) do
			local d, s = pixels(src[i])
			levels[i], scale = piece(d, 1), scale or s
		end
		return make_image('2d', { levels }, settings, scale)
	end
	local d, scale = pixels(src)
	if settings == nil and filter_aniso == 1 and d._name == 'ImageData' and is_supported(d.format) then return quick_image(d, scale) end
	return make_image('2d', { levels_of(d, settings) }, settings, scale)
end
local function many_images(kind)
	return function(list, settings)
		local slices, scale = {}, nil
		local im = N.use 'image'
		local function one(d) return { piece(d, 1) } end
		if type(list) == 'table' and not list._name then
			if type(list[1]) == 'table' and not list[1]._name then
				if kind == 'cube' and #list ~= 6 then error('Cubemap images must have 6 faces.', 2) end
				for i, v in ipairs(list) do
					for j, src in ipairs(v) do
						local d, s = pixels(src)
						scale = scale or s
						-- A volume is given level by level, the others slice by slice.
						local slice, mip = i, j
						if kind == 'volume' then slice, mip = j, i end
						slices[slice] = slices[slice] or {}
						slices[slice][mip] = piece(d, 1)
					end
				end
			else
				local crosses = false
				for i, v in ipairs(list) do
					local d, s = pixels(v)
					scale = scale or s
					if kind == 'cube' and not d.levels and (crosses or d.w ~= d.h) then
						crosses = true
						for face, f in ipairs { im.newCubeFaces(d) } do
							slices[face] = slices[face] or {}
							slices[face][i] = piece(f, 1)
						end
					else slices[i] = levels_of(d, settings) end
				end
			end
		else
			-- A single picture holds the slices side by side.
			local d
			d, scale = pixels(list)
			if d.levels or kind == 'array' then slices[1] = levels_of(d, settings)
			else
				for i, f in ipairs(kind == 'cube' and { im.newCubeFaces(d) } or im._layers(d)) do slices[i] = one(f) end
			end
		end
		return make_image(kind, slices, settings, scale)
	end
end
g.newArrayImage, g.newCubeImage, g.newVolumeImage = many_images 'array', many_images 'cube', many_images 'volume'

function Image:replacePixels(data, slice, mip, x, y, reload)
	x, y, mip, slice = x or 0, y or 0, mip or 1, slice or 1
	local p = piece(data, 1)
	if p.format ~= self.format then error('Pixel formats must match.', 2) end
	if mip < 1 or mip > self.mips or mip > 1 and not self.given then error(('Invalid image mipmap index %d.'):format(mip), 2) end
	if self.kind ~= '2d' and (slice < 1 or slice > self.layers) then error(('Invalid image slice index %d.'):format(slice), 2) end
	local tw, th = self:getPixelDimensions(mip)
	if x < 0 or y < 0 or p.w <= 0 or p.h <= 0 or x + p.w > tw or y + p.h > th then
		error(('Invalid rectangle dimensions (x=%d, y=%d, w=%d, h=%d) for %dx%d Image.'):format(x, y, p.w, p.h, tw, th), 2)
	end
	if p.packed and (p.w ~= tw or p.h ~= th) then error('Compressed textures only support replacing the entire Image.', 2) end
	put(self, p, mip - 1, slice - 1, x, y)
	if reload ~= false and mip == 1 and self.mips > 1 and not p.packed then api.tex_mips(E, self.h) end
end
function Image:isFormatLinear() return E.gamma ~= 0 and self.linear == true end
function Image:isCompressed() return self.packed ~= nil end

function Quad:setViewport(x, y, w, h, sw, sh)
	local q = self.q
	q.x, q.y, q.w, q.h = x, y, w, h
	if sw then q.sw, q.sh = sw, sh end
	sw, sh = q.sw, q.sh
	q.u0, q.v0, q.u1, q.v1 = x / sw, y / sh, (x + w) / sw, (y + h) / sh
end
function Quad:getViewport() local q = self.q return q.x, q.y, q.w, q.h end
function Quad:getTextureDimensions() return self.q.sw, self.q.sh end
function Quad:setLayer(i) self.q.layer = i - 1 end
function Quad:getLayer() return self.q.layer + 1 end
function g.newQuad(x, y, w, h, sw, sh)
	if type(sw) == 'table' then sw, sh = sw:getDimensions() end
	local q = setmetatable({ q = new 'b2d_Quad' }, Quad)
	q:setViewport(x, y, w, h, sw, sh)
	return q
end

-- Canvases ---------------------------------------------------------------

function g.newCanvas(w, h, layers, settings)
	if type(layers) == 'table' then layers, settings = nil, layers end
	settings = settings or {}
	w, h = w or g.getWidth(), h or g.getHeight()
	local kind = settings.type or layers and 'array' or '2d'
	local scale = settings.dpiscale or 1
	local format = settings.format or 'normal'
	if format == 'normal' then format = E.gamma ~= 0 and 'srgba8' or 'rgba8' elseif format == 'hdr' then format = 'rgba16f' end
	if not formats[format] then error(("Invalid pixel format '%s'"):format(tostring(format)), 2) end
	local c = setmetatable({}, Canvas)
	local pw, ph = floor(w * scale + 0.5), floor(h * scale + 0.5)
	local mode = settings.mipmaps or 'none'
	local mips = mode ~= 'none' and floor(math.log(max(pw, ph)) / math.log(2) + 1e-9) + 1 or 1
	setup(c, kind, pw, ph, kind == 'cube' and 6 or layers or 1, mips, format, scale)
	c.mip_mode, c.fbos = mode, {}
	c.mip_filter = mips > 1 and mip_default or nil
	c.deep = formats[format] >= 19
	c.stencil = format == 'depth24stencil8' or format == 'stencil8' or format == 'depth32fstencil8'
	c.msaa = settings.msaa and settings.msaa > 1 and settings.msaa or 0
	local readable = settings.readable
	if readable == nil then readable = not c.deep end
	c.readable = readable
	if readable then
		allocate(c)
		c:setFilter(filter_min, filter_mag, filter_aniso)
	end
	if c.msaa > 0 or not readable then
		c.ms = new 'b2d_Tex'
		api.rb_new(c.ms, pw, ph, c.msaa, formats[format])
	end
	if readable then
		for slice = 1, c.layers do
			for mip = c.deep and mips or 1, 1, -1 do
				local f = api.fbo_new()
				c.fbos[#c.fbos + 1] = f
				api.fbo_attach(f, c.h, 0, mip - 1, slice - 1)
				if api.fbo_ready(f, c.deep and 0 or 1) == 0 then error('Cannot create Canvas: the format cannot be drawn to.', 2) end
				api.wipe(E, f)
				if slice == 1 and mip == 1 then c.plain = f end
			end
		end
		if mips > 1 and not c.deep then api.tex_mips(E, c.h) end
	end
	n_canvases = n_canvases + 1
	local fbos, ms = c.fbos, c.ms
	function c.gone(h)
		n_canvases = n_canvases - 1
		for _, f in ipairs(fbos) do api.fbo_free(E, f) end
		if ms then api.tex_free(E, ms) end
		drop_texture(h)
	end
	ffi.gc(c.h, c.gone)
	return c
end
function Canvas:_free()
	ffi.gc(self.h, nil)
	self.gone(self.h)
	self.fbos, self.id = {}, nil
end
function Canvas:getMSAA() return self.msaa end
function Canvas:getMipmapMode() return self.mip_mode end
function Canvas:generateMipmaps() flush(E) api.tex_mips(E, self.h) end
function Canvas:isReadable() return self.readable end
function Canvas:renderTo(fn, ...)
	local old = target
	g.setCanvas(self)
	local ok, err = pcall(fn, ...)
	use_target(old)
	if not ok then error(err, 0) end
end
function Canvas:newImageData(slice, mip, x, y, w, h)
	if target.n > 0 then
		for i = 1, target.n do
			if target.colors[i] == self then error('Canvas:newImageData cannot be called while that Canvas is currently active.', 2) end
		end
	end
	mip = mip or 1
	x, y, w, h = x or 0, y or 0, w or self:getPixelWidth(mip), h or self:getPixelHeight(mip)
	local format = self.format
	if format == 'srgba8' then format = 'rgba8' end
	local out = N.use 'image'.newImageData(w, h, format)
	local f = self.plain
	if (slice or 1) > 1 or mip > 1 then
		f = api.fbo_new()
		api.fbo_attach(f, self.h, 0, mip - 1, (slice or 1) - 1)
		api.fbo_ready(f, 1)
	end
	api.read(E, f, x, y, w, h, formats[format], out.b.data)
	if f ~= self.plain then api.fbo_free(E, f) end
	return out
end

local spare = {}
--- Depth and stencil buffers that setCanvas makes for itself, one for each size.
local function temporary(format, w, h, msaa)
	local key = format + w * 32 + h * 2 ^ 21 + msaa * 2 ^ 37
	local rb = spare[key]
	if not rb then
		rb = new 'b2d_Tex'
		api.rb_new(rb, w, h, msaa, format)
		spare[key] = rb
	end
	return rb
end

local function finish(t)
	flush(E)
	for i = 1, t.n do
		local c = t.colors[i]
		if t.resolve and c.readable and not c._gone then api.blit(E, t.reads[i], c.plain, t.w, t.h, 0x4000) end
		if c.mip_mode == 'auto' and (t.mips[i] or 1) == 1 and not c._gone then api.tex_mips(E, c.h) end
	end
end
function use_target(t)
	if t == target then return end
	if target.busy then finish(target) end
	target = t
	if t.fbo == 0 then api.target(E, 0, E.ww, E.wh, E.gamma) else api.target(E, t.fbo, t.w, t.h, t.srgb) end
end

-- Framebuffers are remembered by their first canvas, then by what else is in them.
local known = setmetatable({}, { __mode = 'k' })
local none = {}
local function build(colors, mips, slices, ds, ds_mip, ds_slice, want)
	local first = colors[1] or ds
	local mip = mips[1] or 1
	local w, h = first:getPixelDimensions(mip)
	local n = #colors
	if n > 8 then error(("This system can't simultaneously render to %d canvases."):format(n), 4) end
	local t = { colors = {}, mips = {}, reads = {}, n = n, w = w, h = h, ds = ds, resolve = first.msaa > 0, srgb = 0 }
	local f = api.fbo_new()
	for i, c in ipairs(colors) do
		if c._gone then error('Cannot use object after it has been released.', 4) end
		local cw, ch = c:getPixelDimensions(mips[i] or 1)
		if cw ~= w or ch ~= h then error('All canvases must have the same pixel dimensions.', 4) end
		if c.msaa ~= first.msaa then error('All Canvases must have the same MSAA value.', 4) end
		if c.deep then error("Depth/stencil format Canvases must be used with the 'depthstencil' field of the table passed into setCanvas.", 4) end
		t.colors[i], t.mips[i] = c, mips[i] or 1
		if c.format == 'srgba8' then t.srgb = 1 end
		if c.mip_mode == 'auto' or t.resolve then t.busy = true end
		api.fbo_attach(f, c.ms or c.h, i - 1, t.mips[i] - 1, (slices[i] or 1) - 1)
	end
	if t.resolve then
		for i, c in ipairs(colors) do
			t.reads[i] = api.fbo_new()
			api.fbo_attach(t.reads[i], c.ms, 0, 0, 0)
			api.fbo_ready(t.reads[i], 1)
		end
	end
	if ds then
		api.fbo_attach(f, ds.ms or ds.h, 0, (ds_mip or 1) - 1, (ds_slice or 1) - 1)
		t.stencil = ds.stencil
	elseif want > 0 then
		api.fbo_attach(f, temporary(want == 1 and 21 or 19, w, h, first.msaa), 0, 0, 0)
		t.stencil = want ~= 1
	end
	if api.fbo_ready(f, n) == 0 then error('Cannot set canvas: the framebuffer is not complete.', 4) end
	t.fbo = f
	first.fbos[#first.fbos + 1] = f
	return t
end
local function look_up(colors, mips, slices, ds, ds_mip, ds_slice, want)
	local first = colors[1] or ds
	if not first then return window_target end
	local at = known[first]
	if not at then at = {} known[first] = at end
	local function step(k) local n = at[k] if not n then n = {} at[k] = n end at = n end
	step(want + 4 * #colors)
	for i = 1, #colors do step(colors[i].serial) step((mips[i] or 1) + 64 * (slices[i] or 1)) end
	if ds then step(ds.serial) step((ds_mip or 1) + 64 * (ds_slice or 1)) end
	if not at.target then at.target = build(colors, mips, slices, ds, ds_mip, ds_slice, want) end
	return at.target
end

local one = {}
local list, list_mips, list_slices = {}, {}, {}
function g.setCanvas(a, b, ...)
	if a == nil then
		if target ~= window_target then use_target(window_target) end
		return
	end
	if a._name then
		if b == nil or type(b) == 'number' then
			local t = b == nil and a.alone
			if not t then
				one[1] = a
				t = look_up(one, none, b and { b } or none, nil, nil, nil, 0)
				if b == nil then a.alone = t end
			end
			if t ~= target then use_target(t) end
			return
		end
		return use_target(look_up({ a, b, ... }, none, none, nil, nil, nil, 0))
	end
	local n = #a
	for i = 1, max(n, #list) do
		local c = a[i]
		if c == nil then list[i] = nil
		elseif c._name then list[i], list_mips[i], list_slices[i] = c, 1, 1
		else list[i], list_mips[i], list_slices[i] = c[1], c.mipmap or 1, c.layer or c.face or 1 end
	end
	local ds, ds_mip, ds_slice = a.depthstencil, nil, nil
	local want = 0
	if type(ds) == 'table' and not ds._name then ds, ds_mip, ds_slice = ds[1], ds.mipmap, ds.layer or ds.face end
	if ds == true then want, ds = 3, nil
	elseif not ds then ds = nil want = (a.depth and 1 or 0) + (a.stencil and 2 or 0) end
	use_target(look_up(list, list_mips, list_slices, ds, ds_mip, ds_slice, want))
end
function g.getCanvas()
	if target.n == 0 then return nil end
	return unpack(target.colors, 1, target.n)
end

local function clear_values(stencil, depth)
	local what, s, d = 0, 0, 1
	if depth ~= false then what = what + 2 if type(depth) == 'number' then d = depth end end
	if stencil ~= false then what = what + 4 if type(stencil) == 'number' then s = stencil end end
	return what, s, d
end
function g.clear(r, green, b, a, stencil, depth)
	local kind = type(r)
	if kind == 'number' then
		local what, s, d = clear_values(stencil, depth)
		return api.clear(E, 1 + what, r, green, b, a or 1, d, s)
	elseif r == nil then
		return api.clear(E, 7, 0, 0, 0, 0, 1, 0)
	elseif kind == 'boolean' then
		local what, s, d = clear_values(green, b)
		return api.clear(E, (r and 1 or 0) + what, 0, 0, 0, 0, d, s)
	end
	-- One table (or false) for each canvas, then the stencil and the depth.
	local args = { r, green, b, a, stencil, depth, n = 6 }
	local n = 0
	while type(args[n + 1]) == 'table' do n = n + 1 end
	-- `clear(color, false, ...)` skips canvases only while colours are still expected.
	local what, s, d = clear_values(args[n + 1], args[n + 2])
	if target.n <= 1 then
		local c = r
		return api.clear(E, (c[1] and 1 or 0) + what, c[1] or 0, c[2] or 0, c[3] or 0, c[4] or 1, d, s)
	end
	for i = 1, min(n, target.n) do
		local c = args[i]
		if c[1] then api.clear_one(E, i - 1, c[1], c[2], c[3], c[4] or 1) end
	end
	if what > 0 then api.clear(E, what, 0, 0, 0, 0, d, s) end
end
function g.discard() end
function g.flushBatch() flush(E) end

-- Shaders ----------------------------------------------------------------

local Shader = class 'Shader'
local uniform_kinds = {
	[0x1406] = { 1, 1 }, [0x8B50] = { 2, 2 }, [0x8B51] = { 3, 3 }, [0x8B52] = { 4, 4 },
	[0x1404] = { 5, 1 }, [0x8B53] = { 6, 2 }, [0x8B54] = { 7, 3 }, [0x8B55] = { 8, 4 },
	[0x8B56] = { 5, 1, true }, [0x8B57] = { 6, 2, true }, [0x8B58] = { 7, 3, true }, [0x8B59] = { 8, 4, true },
	[0x8B5A] = { 9, 2, matrix = true }, [0x8B5B] = { 10, 3, matrix = true }, [0x8B5C] = { 11, 4, matrix = true },
	[0x1405] = { 12, 1 }, [0x8DC6] = { 13, 2 }, [0x8DC7] = { 14, 3 }, [0x8DC8] = { 15, 4 },
}
local samplers = { [0x8B5E] = '2d', [0x8B62] = '2d', [0x8DC1] = 'array', [0x8DC4] = 'array', [0x8B60] = 'cube', [0x8DC5] = 'cube', [0x8B5F] = 'volume' }
local built_in = {}
for _, n in ipairs { 'ViewSpaceFromLocal', 'ClipSpaceFromView', 'ClipSpaceFromLocal', 'ViewNormalFromLocal', 'love_ScreenSize' } do built_in[n] = true end

local stage = new 'uint32_t[1]'
local function program(vertex, pixel)
	local p = api.prog(E, addr(vertex), #vertex, addr(pixel), #pixel, stage)
	if p == 0 then
		local what = ({ 'Cannot compile vertex shader code', 'Cannot compile pixel shader code', 'Cannot link shader program object' })[stage[0]]
		return nil, what .. ':\n' .. N.failure()
	end
	return p
end
local function source(s)
	if type(s) == 'table' and s.getString then return s:getString() end
	if s and not s:find '\n' and #s < 256 and love.filesystem and love.filesystem.getInfo(s, 'file') then return (love.filesystem.read(s)) end
	return s
end
local blanks = {}
--- What a sampler that was not sent anything reads: white, in a texture of its kind.
local function blank(kind)
	local t = blanks[kind]
	if not t then
		t = ffi.new 'b2d_Tex'
		api.tex_new(E, t, kinds[kind], 1, 1, kind == 'cube' and 6 or 1, 1, 2)
		local white = ffi.new('uint32_t[1]', 0xFFFFFFFF)
		for i = 0, kind == 'cube' and 5 or 0 do api.tex_put(E, t, 2, 0, i, 0, 0, 1, 1, ffi.cast('uintptr_t', white)) end
		blanks[kind] = t
	end
	return t.id
end
function g.newShader(a, b)
	local vertex, pixel, placed = Shaders.glsl(source(a), source(b))
	local p, err = program(vertex, pixel)
	if not p then error(err, 2) end
	local s = setmetatable({ at = p, placed = placed and 1 or 0, h = ffi.cast('b2d_Prog *', p), uniforms = {}, refs = {}, serial = 0 }, Shader)
	serial = serial + 1
	s.serial, s.id = serial, s.h.id
	local name, size, kind = new 'char[256]', new 'int32_t[1]', new 'uint32_t[1]'
	for i = 0, api.uniforms(s.h, 0) - 1 do
		local loc = api.uniform(s.h, i, addr(name), size, kind)
		local n = ffi.string(name):gsub('%[0%]$', '')
		if loc >= 0 and not built_in[n] then
			local u = { name = n, loc = loc, count = size[0] }
			local sampler = samplers[kind[0]]
			if sampler then
				u.sampler, u.units = sampler, {}
				if n == 'MainTex' then s.main = sampler else
					for k = 1, u.count do
						u.units[k] = api.sampler(s.h, loc + k - 1)
						if sampler ~= '2d' then s.h.tex[u.units[k]] = blank(sampler) end
					end
				end
			else
				local k = uniform_kinds[kind[0]]
				if k then
					u.kind, u.size, u.bool, u.matrix = k[1], k[2], k[3], k.matrix
					local cells = u.size * (u.matrix and u.size or 1) * u.count
					u.buf = new((k[1] >= 5 and k[1] <= 8) and 'int32_t[?]' or k[1] >= 12 and 'uint32_t[?]' or 'float[?]', cells)
					u.at, u.cells = addr(u.buf), cells
					u.known = new('uint32_t[?]', cells + 1)
					u.kept = addr(u.known)
				end
			end
			s.uniforms[n] = u
		end
	end
	s.gc = ffi.gc(new 'char[1]', function() api.prog_free(E, p) end)
	return s
end
function Shader:_free() if shader == self then g.setShader() end ffi.gc(self.gc, nil) api.prog_free(E, self.at) end
function Shader:hasUniform(n) return self.uniforms[n] ~= nil end
function Shader:getWarnings() return '' end
function Shader:getExternVariable(n)
	local u = self.uniforms[n]
	if u then return u.sampler and 'image' or u.bool and 'bool' or u.kind >= 5 and u.kind <= 8 and 'int' or 'float', u.size or 1, u.count end
end

local function missing(n)
	error(("Shader uniform '%s' does not exist.\nA common error is to define but not use the variable."):format(tostring(n)), 3)
end
local function send_textures(s, u, ...)
	local on = s == shader and 1 or 0
	for i = 1, min(select('#', ...), u.count) do
		local t = select(i, ...)
		if type(t) ~= 'table' or not t.id then N.bad(i + 1, 'send', 'Texture', t) end
		if t.kind ~= u.sampler then error(("Texture's type (%s) must match the type of %s (%s)."):format(t.kind, u.name, u.sampler), 3) end
		if u.units[i] then
			api.send_tex(E, s.h, u.units[i], t.id, on)
			if s.refs[u] ~= t then s.refs[i == 1 and u or u.units[i]] = t end
		end
	end
end
local function send_matrix(s, u, first, ...)
	local list, by_column = { first, ... }, false
	if type(first) == 'string' then by_column = first == 'column' table.remove(list, 1) end
	local n = u.size
	for i = 1, min(#list, u.count) do
		local v, base = list[i], (i - 1) * n * n
		if v._matrix then
			local e = v:_matrix()
			for c = 0, n - 1 do for r = 0, n - 1 do u.buf[base + c * n + r] = e[c * 4 + r] end end
		elseif type(v[1]) == 'table' then
			for r = 0, n - 1 do for c = 0, n - 1 do
				u.buf[base + (by_column and r * n + c or c * n + r)] = v[r + 1][c + 1]
			end end
		else
			for r = 0, n - 1 do for c = 0, n - 1 do
				u.buf[base + (by_column and r * n + c or c * n + r)] = v[r * n + c + 1]
			end end
		end
	end
	api.send(E, s.id, s == shader and 1 or 0, u.loc, u.kind, min(#list, u.count), u.at, u.kept)
end
local function number(v) if v == true then return 1 elseif v == false then return 0 end return v end
function Shader:send(name, v, ...)
	local u = self.uniforms[name]
	if not u then missing(name) end
	if u.sampler then return send_textures(self, u, v, ...) end
	local on = self == shader and 1 or 0
	if type(v) == 'table' and v._data then
		local offset, size = ...
		return api.send(E, self.id, on, u.loc, u.kind, u.count, v.b.data + (offset or 0), u.kept)
	end
	if u.matrix then return send_matrix(self, u, v, ...) end
	local buf, n, count = u.buf, u.size, 1
	if u.count == 1 then
		if n == 1 then buf[0] = number(v)
		else
			if type(v) ~= 'table' then N.bad(2, 'send', 'table', v) end
			buf[0], buf[1] = number(v[1]), number(v[2])
			if n > 2 then buf[2] = number(v[3]) end
			if n > 3 then buf[3] = number(v[4]) end
		end
	else
		count = min(select('#', ...) + 1, u.count)
		for k = 0, count - 1 do
			local x = k == 0 and v or (select(k, ...))
			if n == 1 then buf[k] = number(x) else for i = 1, n do buf[k * n + i - 1] = number(x[i]) end end
		end
	end
	api.send(E, self.id, on, u.loc, u.kind, count, u.at, u.kept)
end
local function light(c) return c <= 0.04045 and c / 12.92 or ((c + 0.055) / 1.055) ^ 2.4 end
--- Like send, for colours: with gamma-correct rendering their first three parts are made linear.
function Shader:sendColor(name, ...)
	if E.gamma == 0 or not self.uniforms[name] then return self:send(name, ...) end
	local list = { ... }
	for i, c in ipairs(list) do list[i] = { light(c[1]), light(c[2]), light(c[3]), c[4] } end
	return self:send(name, unpack(list))
end

-- Videos -----------------------------------------------------------------

local Video, video_shader = class('Video', Drawable), nil
local channels = { 'love_VideoYChannel', 'love_VideoCbChannel', 'love_VideoCrChannel' }
function g.newVideo(file, settings)
	settings = settings or {}
	if type(settings) ~= 'table' then error('bad argument #2 to newVideo (expected table)', 2) end
	local stream = file
	if type(file) ~= 'table' or file._name ~= 'VideoStream' then stream = N.use 'video'.newVideoStream(file) end
	local v, s = stream.v, settings.dpiscale or 1
	local o = setmetatable({ stream = stream, w = floor(v.w / s), h2 = floor(v.h / s), pw = v.w, ph = v.h, planes = {} }, Video)
	o.q = new('b2d_Quad', { 0, 0, o.w, o.h2, o.w, o.h2, 0, 0, 1, 1 })
	for i = 1, 3 do
		local w, h = i == 1 and v.w or v.cw, i == 1 and v.h or v.ch
		o.planes[i] = make_image('2d', { { { w = w, h = h, format = 'r8', at = v.front + (i > 1 and v.w * v.h or 0) + (i > 2 and v.cw * v.ch or 0) } } })
		o.planes[i]:setMipmapFilter()
	end
	-- The sound of the same file keeps the time, if it has any.
	local want = settings.audio
	if want ~= false and love.audio then
		local ok, source = pcall(love.audio.newSource, stream:getFilename(), 'stream')
		if ok then o:setSource(source) elseif want then error('Video had no audio track', 2) end
	elseif want then error('Video had no audio track', 2) end
	if not o.source then stream:setSync() end
	return o
end
function Video:_free() if self.source then self.source:stop() end end
function Video:getStream() return self.stream end
function Video:getSource() return self.source end
function Video:setSource(source) self.source = source self.stream:setSync(source) end
for _, n in ipairs { 'play', 'pause', 'seek', 'rewind', 'tell', 'isPlaying' } do Video[n] = function(self, ...) return self.stream[n](self.stream, ...) end end
function Video:getWidth() return self.w end
function Video:getHeight() return self.h2 end
function Video:getDimensions() return self.w, self.h2 end
function Video:getPixelWidth() return self.pw end
function Video:getPixelHeight() return self.ph end
function Video:getPixelDimensions() return self.pw, self.ph end
function Video:setFilter(a, b, aniso) for i = 1, 3 do self.planes[i]:setFilter(a, b, aniso) end end
function Video:getFilter() return self.planes[1]:getFilter() end
function Video:_draw(x, y, r, sx, sy, ox, oy, kx, ky)
	local v, planes = self.stream.v, self.planes
	if self.stream:_sync() and api.video_take(self.stream.at) ~= 0 then
		-- Pixels that are still to be drawn may be from the last picture.
		flush(E)
		local at = v.front
		api.tex_put(E, planes[1].h, 0, 0, 0, 0, 0, v.w, v.h, at)
		api.tex_put(E, planes[2].h, 0, 0, 0, 0, 0, v.cw, v.ch, at + v.w * v.h)
		api.tex_put(E, planes[3].h, 0, 0, 0, 0, 0, v.cw, v.ch, at + v.w * v.h + v.cw * v.ch)
	end
	local own = shader
	if not own then
		video_shader = video_shader or g.newShader(Shaders.video_pixel)
		g.setShader(video_shader)
	end
	for i = 1, 3 do if shader.uniforms[channels[i]] then shader:send(channels[i], planes[i]) end end
	draw_quad(E, self.q, 0, x, y, r, sx, sy, ox, oy, kx, ky)
	flush(E)
	if not own then g.setShader() end
end

function g.setShader(s)
	if s == shader then return end
	if E.count ~= 0 then flush(E) end
	shader = s
	E.prog = s and s.at or E.plain
	E.placed = s and s.placed or 0
end
function g.getShader() return shader end
function g.validateShader(_, a, b)
	local ok, vertex, pixel = pcall(Shaders.glsl, source(a), source(b))
	if not ok then return false, vertex end
	local p, err = program(vertex, pixel)
	if not p then return false, err end
	api.prog_free(E, p)
	return true
end

-- Meshes -----------------------------------------------------------------

local Mesh = class('Mesh', Drawable)
local attribute_types = { float = { 0, 4 }, byte = { 1, 1 }, unorm8 = { 1, 1 }, unorm16 = { 2, 2 } }
local standard = { { 'VertexPosition', 'float', 2 }, { 'VertexTexCoord', 'float', 2 }, { 'VertexColor', 'byte', 4 } }
local usages = { stream = 1, dynamic = 0, static = 0 }
local cell_types = { [0] = 'float *', 'uint8_t *', 'uint16_t *' }
local unit_size = { [0] = 1, 255, 65535 }

--- Two functions that write a vertex of this format, from numbers and from a table. They
--- are made as source, so that LuaJIT sees no loop.
local writers = {}
local function writer(format)
	local names, cells, body = {}, {}, {}
	for _, f in ipairs(format) do
		for j = 0, f.n - 1 do
			local v = 'v' .. #names + 1
			names[#names + 1], cells[#cells + 1] = v, 't[' .. #cells + 1 .. ']'
			body[#body + 1] = f.unit == 1 and ("cast('float *', at + %d)[0] = %s or 0"):format(f.at + j * 4, v)
				or ("cast('%s', at + %d)[0] = max(0, min(1, %s or 1)) * %d"):format(f.ptr, f.at + j * (f.unit == 255 and 1 or 2), v, f.unit)
		end
	end
	local code = ("local cast, max, min = ...\nlocal function put(at, %s)\n\t%s\nend\nreturn put, function(at, t) put(at, %s) end")
		:format(table.concat(names, ', '), table.concat(body, '\n\t'), table.concat(cells, ', '))
	local pair = writers[code]
	if not pair then
		pair = { loadstring(code, '=mesh')(ffi.cast, max, min) }
		writers[code] = pair
	end
	return pair[1], pair[2]
end
function g.newMesh(...)
	local format, verts, mode, usage = ...
	if type(format) == 'number' or type(verts) == 'string' or verts == nil or type(format[1]) == 'table' and type(format[1][1]) ~= 'string' then
		format, verts, mode, usage = standard, ...
	end
	mode, usage = mode or 'fan', usage or 'dynamic'
	local t = setmetatable({ format = {}, attrs = {}, vaos = {}, mode = prims[mode] or error('Invalid mesh draw mode', 2), refs = {} }, Mesh)
	local stride = 0
	for i, a in ipairs(format) do
		local kind = attribute_types[a[2]] or error("Invalid Mesh vertex data type name: '" .. tostring(a[2]) .. "'", 2)
		local f = { name = a[1], type = a[2], n = a[3], kind = kind[1], at = stride, ptr = cell_types[kind[1]], unit = unit_size[kind[1]] }
		stride = stride + math.ceil(kind[2] * a[3] / 4) * 4
		t.format[i] = f
		t.attrs[a[1]] = { mesh = t, f = f, on = true, each = 0 }
	end
	local count
	if type(verts) == 'number' then count = verts
	elseif verts._data then count = floor(verts:getSize() / stride)
	else count = #verts end
	if count <= 0 then error('Invalid number of vertices (' .. count .. ').', 2) end
	t.count, t.stride, t.h = count, stride, new 'b2d_Mesh'
	t.put, t.put_table = writer(t.format)
	if not usages[usage] then error('Invalid usage hint: ' .. tostring(usage), 2) end
	t.usage = usage
	api.mesh_new(E, t.h, count, stride, usages[usage])
	t.data = ffi.cast('uint8_t *', t.h.data)
	t.simple = format == standard
	if format == standard and type(verts) == 'number' then
		-- Vertices start out white.
		for i = 0, count - 1 do ffi.cast('uint32_t *', t.data + i * stride + 16)[0] = 0xFFFFFFFF end
	end
	local h, vaos = t.h, t.vaos
	t.gc = ffi.gc(new 'char[1]', function()
		for _, v in pairs(vaos) do api.vao_free(E, v) end
		api.mesh_free(E, h)
	end)
	if type(verts) ~= 'number' then t:setVertices(verts) end
	return t
end
function Mesh:_free()
	ffi.gc(self.gc, nil)
	flush(E)
	for k, v in pairs(self.vaos) do api.vao_free(E, v) self.vaos[k] = nil end
	api.mesh_free(E, self.h)
end
function Mesh:setVertices(v, start, count)
	start = (start or 1) - 1
	if start < 0 or start >= self.count then error('Invalid vertex start index (must be between 1 and ' .. self.count .. ')', 2) end
	if v._data then
		local bytes = min(v:getSize(), (self.count - start) * self.stride)
		if count then bytes = min(bytes, count * self.stride) end
		return api.mesh_set(self.h, start, v.b.data, bytes)
	end
	local n = min(count or #v, #v)
	if start + n > self.count then error('Too many vertices (expected at most ' .. self.count - start .. ', got ' .. n .. ')', 2) end
	local put, at, stride = self.put_table, self.data + start * self.stride, self.stride
	for i = 1, n do
		put(at, v[i])
		at = at + stride
	end
	api.mesh_touch(self.h, start * stride, (start + n) * stride)
end
function Mesh:setVertex(i, v, ...)
	if i < 1 or i > self.count then error('Invalid vertex index: ' .. i, 2) end
	local at = (i - 1) * self.stride
	if type(v) == 'table' then self.put_table(self.data + at, v) else self.put(self.data + at, v, ...) end
	api.mesh_touch(self.h, at, at + self.stride)
end
local function attribute_values(t, i, f, out)
	local p = ffi.cast(f.ptr, t.data + (i - 1) * t.stride + f.at)
	for j = 0, f.n - 1 do out[#out + 1] = p[j] / f.unit end
	return out
end
function Mesh:getVertex(i)
	local out = {}
	for _, f in ipairs(self.format) do attribute_values(self, i, f, out) end
	return unpack(out)
end
function Mesh:setVertexAttribute(i, a, ...)
	local f = self.format[a] or error('Invalid vertex attribute index: ' .. tostring(a), 2)
	local p = ffi.cast(f.ptr, self.data + (i - 1) * self.stride + f.at)
	for j = 0, f.n - 1 do
		local x = select(j + 1, ...) or 0
		if f.unit ~= 1 then x = max(0, min(1, x)) * f.unit end
		p[j] = x
	end
	api.mesh_touch(self.h, (i - 1) * self.stride + f.at, i * self.stride)
end
function Mesh:getVertexAttribute(i, a) return unpack(attribute_values(self, i, self.format[a], {})) end
function Mesh:getVertexCount() return self.count end
function Mesh:getVertexFormat()
	local out = {}
	for i, f in ipairs(self.format) do out[i] = { f.name, f.type, f.n } end
	return out
end
function Mesh:setVertexMap(v, ...)
	if E.count ~= 0 then flush(E) end
	if v == nil then self.map = nil return api.mesh_map(self.h, 0, 0, 0) end
	if type(v) == 'table' and v._data then
		local wide = ({ uint16 = 0, uint32 = 1 })[(...)] or error('Invalid index data type', 2)
		local n = floor(v:getSize() / (wide == 1 and 4 or 2))
		self.map = { data = ffi.string(ffi.cast('const char *', v.b.data), v:getSize()), wide = wide, n = n }
		return api.mesh_map(self.h, v.b.data, n, wide)
	end
	local list = type(v) == 'table' and v or { v, ... }
	local n, wide = #list, self.count > 65535 and 1 or 0
	local buf = new(wide == 1 and 'uint32_t[?]' or 'uint16_t[?]', max(n, 1))
	for i = 1, n do
		if list[i] < 1 or list[i] > self.count then error('Invalid vertex map value: ' .. list[i], 2) end
		buf[i - 1] = list[i] - 1
	end
	self.map = { data = ffi.string(buf, n * (wide == 1 and 4 or 2)), wide = wide, n = n }
	api.mesh_map(self.h, addr(buf), n, wide)
end
function Mesh:getVertexMap()
	if not self.map then return nil end
	local p, out = ffi.cast(self.map.wide == 1 and 'const uint32_t *' or 'const uint16_t *', self.map.data), {}
	for i = 1, self.map.n do out[i] = p[i - 1] + 1 end
	return out
end
local function forget_vaos(t) for k, v in pairs(t.vaos) do api.vao_free(E, v) t.vaos[k] = nil end end
function Mesh:attachAttribute(name, other, step, as)
	flush(E)
	forget_vaos(self)
	local a = other.attrs[as or name]
	if not a or a.mesh ~= other then error("The specified mesh does not have a vertex attribute named '" .. tostring(as or name) .. "'", 2) end
	if other ~= self then
		for _, b in pairs(other.attrs) do if b.mesh ~= other then error('Cannot attach a Mesh which has attached Meshes of its own.', 2) end end
	end
	self.attrs[name] = { mesh = other, f = a.f, on = true, each = step == 'perinstance' and 1 or 0 }
end
function Mesh:detachAttribute(name)
	local a = self.attrs[name]
	if not a or a.mesh == self then return false end
	flush(E)
	forget_vaos(self)
	self.attrs[name] = nil
	for _, f in ipairs(self.format) do if f.name == name then self.attrs[name] = { mesh = self, f = f, on = true, each = 0 } end end
	return true
end
function Mesh:setAttributeEnabled(name, on)
	local a = self.attrs[name] or error("Mesh does not have an attached vertex attribute named '" .. tostring(name) .. "'", 2)
	flush(E)
	forget_vaos(self)
	a.on = on
end
function Mesh:isAttributeEnabled(name) return self.attrs[name].on end
function Mesh:setTexture(t) self.texture = t end
function Mesh:getTexture() return self.texture end
function Mesh:setDrawMode(mode) self.mode = prims[mode] or error('Invalid mesh draw mode', 2) end
function Mesh:getDrawMode() for k, v in pairs(prims) do if v == self.mode then return k end end end
function Mesh:setDrawRange(start, count) if start then self.first, self.many = start - 1, count else self.first, self.many = nil, nil end end
function Mesh:getDrawRange() if self.first then return self.first + 1, self.many end end
function Mesh:flush() end

local places = { VertexPosition = 0, VertexTexCoord = 1, VertexColor = 2, ConstantColor = 3 }
local function make_vao(t)
	local v = new 'b2d_Vao'
	api.vao_new(v)
	local slots, placed = {}, false
	for name, a in pairs(t.attrs) do
		if a.on then
			local loc = places[name] or shader and api.attrib(shader.h, addr(name)) or -1
			if loc >= 0 then
				local key = a.mesh.count .. ':' .. tostring(a.mesh.h) .. a.each
				local slot = slots[key]
				if not slot then
					slot = v.n
					if slot >= 8 then error('A Mesh can draw from at most 8 meshes at once.', 4) end
					slots[key] = slot
					v.mesh[slot], v.each[slot], v.buf[slot] = addr(a.mesh.h), a.each, 0
					v.n = slot + 1
				end
				api.vao_attr(v, loc, slot, a.f.n, a.f.kind, a.f.at)
				if loc == 0 then placed = true end
			end
		end
	end
	local on = 0
	for _, a in pairs(t.attrs) do if a.on then on = on + 1 end end
	v.simple = t.simple and v.n == 1 and on == 3 and 1 or 0
	if not placed then
		api.vao_free(E, v)
		error('Mesh must have an enabled VertexPosition attribute to be drawn.', 4)
	end
	return v
end
--- Draw with a Transform in place of the numbers. No closures here or in the
--- functions that call it: LuaJIT does not compile a function that makes one.
local function under(transform, fn, ...)
	local old, before = new('b2d_Mat', m), deep
	g.applyTransform(transform)
	fn(...)
	E.m = old
	if deep ~= before then set_deep(before) end
end

local mesh_draw = api.mesh_draw
local function draw_mesh(t, times, x, y, r, sx, sy, ox, oy, kx, ky)
	local key = shader and shader.serial or 0
	local v = t.vaos[key]
	if not v then v = make_vao(t) t.vaos[key] = v end
	local tex = t.texture
	mesh_draw(E, t.at, v, tex and tex.id or 0, t.mode, t.first or 0, t.many or 0, times, x, y, r, sx, sy, ox, oy, kx, ky)
end
do
	local make = g.newMesh
	function g.newMesh(...)
		local t = make(...)
		t.at = addr(t.h)
		return t
	end
end
function Mesh:_draw(...) draw_mesh(self, 1, ...) end
function g.drawInstanced(t, times, x, y, r, sx, sy, ox, oy, kx, ky)
	if type(x) == 'table' then
		return under(x, draw_mesh, t, times, 0, 0, 0, 1, 1, 0, 0, 0, 0)
	end
	sx = sx or 1
	draw_mesh(t, times, x or 0, y or 0, r or 0, sx, sy or sx, ox or 0, oy or 0, kx or 0, ky or 0)
end

-- Drawing ----------------------------------------------------------------

function g.draw(d, q, x, y, r, sx, sy, ox, oy, kx, ky)
	if type(q) == 'table' then
		if q._name == 'Quad' then
			if type(x) == 'table' then return under(x, g.draw, d, q) end
			sx = sx or 1
			if d.kind == 'array' then
				return draw_layer(E, q.q, d.id, q.q.layer, x or 0, y or 0, r or 0, sx, sy or sx, ox or 0, oy or 0, kx or 0, ky or 0)
			end
			return draw_quad(E, q.q, d.id, x or 0, y or 0, r or 0, sx, sy or sx, ox or 0, oy or 0, kx or 0, ky or 0)
		end
		return under(q, g.draw, d)
	end
	-- Without a quad, every argument is one place to the left.
	r = r or 1
	if d == nil then N.bad(1, 'draw', 'Drawable', d) end
	d:_draw(q or 0, x or 0, y or 0, r, sx or r, sy or 0, ox or 0, oy or 0, kx or 0)
end
function g.drawLayer(d, layer, q, x, y, r, sx, sy, ox, oy, kx, ky)
	local view = d.q
	if type(q) == 'table' and q._name == 'Quad' then view = q.q
	else x, y, r, sx, sy, ox, oy, kx, ky = q, x, y, r, sx, sy, ox, oy, kx end
	if layer < 1 or layer > d.layers then error(('Invalid layer: %d (Texture has %d layers)'):format(layer, d.layers), 2) end
	if type(x) == 'table' then return under(x, draw_layer, E, view, d.id, layer - 1, 0, 0, 0, 1, 1, 0, 0, 0, 0) end
	sx = sx or 1
	draw_layer(E, view, d.id, layer - 1, x or 0, y or 0, r or 0, sx, sy or sx, ox or 0, oy or 0, kx or 0, ky or 0)
end

function g.rectangle(mode, x, y, w, h, rx, ry, points)
	if rx == nil then return rect(E, fills[mode], x, y, w, h) end
	ry = ry or rx
	if rx <= 0 or ry <= 0 then return rect(E, fills[mode], x, y, w, h) end
	api.round(E, fills[mode], x, y, w, h, rx, ry, points or -1)
end
function g.circle(mode, x, y, r, points) ellipse(E, fills[mode], x, y, r, r, points or -1) end
function g.ellipse(mode, x, y, rx, ry, points) ellipse(E, fills[mode], x, y, rx, ry or rx, points or -1) end
local arcs = { pie = 0, open = 1, closed = 2 }
function g.arc(mode, kind, x, y, r, a1, a2, points)
	if type(kind) == 'number' then kind, x, y, r, a1, a2, points = 'pie', kind, x, y, r, a1, a2 end
	api.arc(E, fills[mode], arcs[kind] or error("Invalid arc mode '" .. tostring(kind) .. "'", 2), x, y, r, a1, a2, points or -1)
end
local function coordinates(first, ...)
	local n, p
	if type(first) == 'table' then
		if type(first[1]) == 'table' then
			n = #first
			p = ffi.cast('float *', api.pts(E, n))
			for i = 1, n do p[i * 2 - 2], p[i * 2 - 1] = first[i][1], first[i][2] end
			return n, p, first
		end
		n = floor(#first / 2)
		p = ffi.cast('float *', api.pts(E, n))
		for i = 0, n * 2 - 1 do p[i] = first[i + 1] end
		return n, p
	end
	local all = { first, ... }
	n = floor(select('#', first, ...) / 2)
	p = ffi.cast('float *', api.pts(E, n))
	for i = 0, n * 2 - 1 do p[i] = all[i + 1] end
	return n, p
end
--- The place for a few points, which is always there.
local function few() return ffi.cast('float *', E.pts) end
function g.line(a, b, c, d, e, ...)
	if e == nil and d ~= nil then return api.segment(E, a, b, c, d) end
	local n
	if type(a) == 'table' then n = coordinates(a) else n = coordinates(a, b, c, d, e, ...) end
	if n < 2 then error('Need at least two vertices to draw a line', 2) end
	api.poly(E, 2, n)
end
function g.polygon(mode, a, b, c, d, e, f, h, i, j, k, l, m, o, q, r, s, ...)
	local fill = fills[mode]
	if f ~= nil and select('#', ...) == 0 then
		-- Up to eight points need no loop.
		local p, n = few(), 3
		p[0], p[1], p[2], p[3], p[4], p[5] = a, b, c, d, e, f
		if i ~= nil then
			p[6], p[7], n = h, i, 4
			if k ~= nil then
				p[8], p[9], n = j, k, 5
				if m ~= nil then
					p[10], p[11], n = l, m, 6
					if q ~= nil then
						p[12], p[13], n = o, q, 7
						if s ~= nil then p[14], p[15], n = r, s, 8 end
					end
				end
			end
		end
		return api.poly(E, fill, n)
	end
	local n
	if type(a) == 'table' then n = coordinates(a) else n = coordinates(a, b, c, d, e, f, h, i, j, k, l, m, o, q, r, s, ...) end
	if n < 3 then error('Need at least three vertices to draw a polygon', 2) end
	api.poly(E, fill, n)
end
function g.points(x, y, z, ...)
	if y ~= nil and z == nil and type(x) == 'number' then return api.point(E, x, y) end
	local n, p, tinted
	if type(x) == 'table' then n, p, tinted = coordinates(x) else n, p, tinted = coordinates(x, y, z, ...) end
	if tinted and tinted[1][3] then
		local c = ffi.cast('uint32_t *', p + n * 2)
		for i = 1, n do
			local v = tinted[i]
			c[i - 1] = api.pack_tinted(E, v[3] or 1, v[4] or 1, v[5] or 1, v[6] or 1)
		end
		return api.points(E, n, 1)
	end
	api.points(E, n, 0)
end

-- Fonts and text ---------------------------------------------------------

local Font, Text = class 'Font', class('Text', Drawable)
local block_draw = api.block_draw
local function utf8_error() error('UTF-8 decoding error: Invalid UTF-8', 3) end
local function finish_font(f)
	n_fonts = n_fonts + 1
	local h = f.h
	f.gc = ffi.gc(new 'char[1]', function() n_fonts = n_fonts - 1 api.font_free(E, h) end)
	return f
end
local function blank_font(scale)
	local f = setmetatable({ h = new 'b2d_Font', refs = {} }, Font)
	f.h.filter_min, f.h.filter_mag = 0x2600 + filters[filter_min], 0x2600 + filters[filter_mag]
	f.min, f.mag, f.aniso = filter_min, filter_mag, 1
	return f
end
--- A font from what `love.font` read: a function that fills in the engine's font.
local function font_from(fill, keep)
	local f = blank_font()
	f.kept = keep
	fill(f.h, 3)
	return finish_font(f)
end
function g.newImageFont(src, glyphs, spacing, scale)
	if type(src) == 'table' and src._name == 'Rasterizer' then return font_from(src.fill, src.keep) end
	return font_from(N.use 'font'._image(src, glyphs, spacing, scale))
end
function g.newFont(...)
	local r = ...
	if type(r) == 'table' and r._name == 'Rasterizer' then return font_from(r.fill, r.keep) end
	return font_from(N.use 'font'._any(...))
end
function g.setNewFont(...) local f = g.newFont(...) g.setFont(f) return f end
function g.setFont(f) if type(f) ~= 'table' or f._name ~= 'Font' then N.bad(1, 'setFont', 'Font', f) end font = f end
function g.getFont() if not font then font = N.default_font or g.newFont(12) N.default_font = font end return font end
local current_font = g.getFont

function Font:_free() ffi.gc(self.gc, nil) n_fonts = n_fonts - 1 api.font_free(E, self.h) end
function Font:getWidth(s)
	s = tostring(s)
	local w = api.text_width(E, self.h, s, #s)
	if w < 0 then utf8_error() end
	return w
end
function Font:getHeight() return self.h.height end
function Font:setLineHeight(h) self.h.line_height = h end
function Font:getLineHeight() return self.h.line_height end
function Font:getAscent() return self.h.ascent end
function Font:getDescent() return self.h.descent end
function Font:getBaseline()
	if self.h.ascent ~= 0 then return self.h.ascent end
	return self.h.kind == 0 and 0 or floor(self.h.height / 1.25 + 0.5)
end
function Font:getDPIScale() return self.h.dpi end
function Font:setFilter(a, b)
	b = b or a
	self.h.filter_min, self.h.filter_mag = 0x2600 + filters[a], 0x2600 + filters[b]
	self.min, self.mag = a, b
	api.tex_param(E, self.h.tex, 0x2801, self.h.filter_min)
	api.tex_param(E, self.h.tex, 0x2800, self.h.filter_mag)
end
function Font:getFilter() return self.min, self.mag, self.aniso end
function Font:getKerning(a, b)
	a = type(a) == 'number' and a or N.code_points(a)[1]
	b = type(b) == 'number' and b or N.code_points(b)[1]
	return api.font_kern(self.h, a, b)
end
function Font:hasGlyphs(...)
	local any = false
	for i = 1, select('#', ...) do
		local v = select(i, ...)
		for _, c in ipairs(type(v) == 'number' and { v } or N.code_points(tostring(v))) do
			any = true
			if api.font_has(self.h, c) == 0 then return false end
		end
	end
	return any
end
function Font:setFallbacks(...)
	api.font_fall(self.h, 0)
	self.refs = { ... }
	for _, f in ipairs(self.refs) do
		if f.h.kind ~= self.h.kind then error('Font fallbacks must be of the same font type.', 2) end
		api.font_fall(self.h, addr(f.h))
	end
end

local function add_piece(f, c, s)
	s = tostring(s)
	if api.text_add(E, f.h, s, #s, c[1], c[2], c[3], c[4] or 1) == 0 then utf8_error() end
	return #s
end
local WHITE = { 1, 1, 1, 1 }
local function add_pieces(f, text, from, c)
	local bytes = 0
	for i = from, #text do
		local v = text[i]
		if type(v) == 'table' then c = v else bytes = bytes + add_piece(f, c, v) end
	end
	return bytes
end
local function in_pairs(t, i) return type(t[i]) == 'table' and type(t[i + 1]) ~= 'table' end
--- Hand a string, or a table of colours and strings, to the engine.
local function add_text(f, text)
	api.text_begin(E)
	if type(text) ~= 'table' then
		text = tostring(text)
		if api.text_add(E, f.h, text, #text, 1, 1, 1, 1) == 0 then utf8_error() end
		E.runs_len = 0
		return #text
	end
	-- A few colours, each with one string, need no loop. LuaJIT does badly with short ones.
	local n, bytes = #text, 0
	if (n == 2 or n == 4 or n == 6) and in_pairs(text, 1) then
		bytes = add_piece(f, text[1], text[2])
		if n == 2 then return bytes end
		if in_pairs(text, 3) then
			bytes = bytes + add_piece(f, text[3], text[4])
			if n == 4 then return bytes end
			return bytes + add_pieces(f, text, 5, text[3])
		end
		return bytes + add_pieces(f, text, 3, text[1])
	end
	return add_pieces(f, text, 1, WHITE)
end
function Font:getWrap(text, limit)
	local bytes = add_text(self, text)
	local n = api.text_wrap(E, self.h, limit)
	local buf, lines, widest = new('char[?]', bytes + 1), {}, 0
	local info = ffi.cast('b2d_Line *', E.lines)
	for i = 0, n - 1 do
		lines[i + 1] = ffi.string(buf, api.text_line(E, i, addr(buf)))
		widest = max(widest, info[i].width)
	end
	return widest, lines
end

local put_text
function put_text(f, text, limit, align, x, y, r, sx, sy, ox, oy, kx, ky)
	if type(x) == 'table' then
		return under(x, put_text, f, text, limit, align)
	end
	sx = sx or 1
	x, y, r, sy, ox, oy, kx, ky = x or 0, y or 0, r or 0, sy or sx, ox or 0, oy or 0, kx or 0, ky or 0
	if type(text) == 'table' then
		add_text(f, text)
		return api.text_draw(E, f.h, limit, align, x, y, r, sx, sy, ox, oy, kx, ky)
	end
	if type(text) ~= 'string' then
		if text == nil then N.bad(1, 'print', 'string', text) end
		text = tostring(text)
	end
	if print_text(E, f.h, text, #text, limit, align, x, y, r, sx, sy, ox, oy, kx, ky) == 0 then utf8_error() end
end
function g.print(text, f, x, y, r, sx, sy, ox, oy, kx, ky)
	if type(f) == 'table' and f._name == 'Font' then
		return put_text(f, text, 0, 0, x, y, r, sx, sy, ox, oy, kx, ky)
	end
	put_text(font or current_font(), text, 0, 0, f, x, y, r, sx, sy, ox, oy, kx)
end
function g.printf(text, f, x, y, limit, align, r, sx, sy, ox, oy, kx, ky)
	if type(f) ~= 'table' or f._name ~= 'Font' then
		f, x, y, limit, align, r, sx, sy, ox, oy, kx, ky = font or current_font(), f, x, y, limit, align, r, sx, sy, ox, oy, kx
	end
	if type(x) == 'table' then
		return under(x, g.printf, text, f, 0, 0, y, limit)
	end
	put_text(f, text, limit, aligns[align or 'left'], x, y, r, sx, sy, ox, oy, kx, ky)
end

function g.newText(f, text)
	if type(f) ~= 'table' or f._name ~= 'Font' then N.bad(1, 'newText', 'Font', f) end
	local t = setmetatable({ font = f, h = new 'b2d_Block', parts = {} }, Text)
	local h = t.h
	t.gc = ffi.gc(new 'char[1]', function() api.block_free(E, h) end)
	t.gen = f.h.gen
	if text then t:set(text) end
	return t
end
local function keep(t, p)
	add_text(t.font, p[1])
	if type(p[1]) == 'table' and #p[1] == 2 then
		local c = p[1][1]
		if type(c) == 'table' and c[1] == 1 and c[2] == 1 and c[3] == 1 and (c[4] or 1) == 1 then E.runs_len = 0 end
	end
	api.text_keep(E, t.font.h, t.h, p[2], p[3], unpack(p, 4, 12))
	p.w, p.h = t.h.w, t.h.h
end
local function refresh(t)
	-- A bigger atlas moved the glyphs, so every part is set again.
	for _ = 1, 4 do
		if t.gen == t.font.h.gen then return end
		t.gen = t.font.h.gen
		t.h.n = 0
		for _, p in ipairs(t.parts) do keep(t, p) end
	end
end
local function add_part(t, text, limit, align, x, y, r, sx, sy, ox, oy, kx, ky)
	sx = sx or 1
	if type(text) == 'table' then
		local copy = {}
		for i, v in ipairs(text) do copy[i] = type(v) == 'table' and { v[1], v[2], v[3], v[4] } or v end
		text = copy
	end
	local p = { text, limit, align, x or 0, y or 0, r or 0, sx, sy or sx, ox or 0, oy or 0, kx or 0, ky or 0 }
	t.parts[#t.parts + 1] = p
	keep(t, p)
	refresh(t)
	return #t.parts
end
function Text:clear() self.parts = {} self.h.n = 0 self.gen = self.font.h.gen end
function Text:set(text) self:clear() if text ~= nil and text ~= '' then add_part(self, text, 0, 0) end end
function Text:setf(text, limit, align) self:clear() if text ~= '' then add_part(self, text, limit, aligns[align or 'left']) end end
function Text:add(text, ...) return add_part(self, text, 0, 0, ...) end
function Text:addf(text, limit, align, ...) return add_part(self, text, limit, aligns[align or 'left'], ...) end
function Text:getFont() return self.font end
function Text:setFont(f) self.font = f self.gen = -1 refresh(self) end
function Text:getWidth(i) local p = self.parts[i or #self.parts] return p and p.w or 0 end
function Text:getHeight(i) local p = self.parts[i or #self.parts] return p and p.h or 0 end
function Text:getDimensions(i) return self:getWidth(i), self:getHeight(i) end
function Text:_free() ffi.gc(self.gc, nil) api.block_free(E, self.h) end
function Text:_draw(...)
	refresh(self)
	if self.h.n > 0 then block_draw(E, self.h, 0, self.h.n, self.font.h.tex.id, -1, ...) end
end

-- Sprite batches ---------------------------------------------------------

local Batch = class('SpriteBatch', Drawable)
function g.newSpriteBatch(texture, size)
	local b = setmetatable({ texture = texture, h = new 'b2d_Block', n = 0, size = size or 1000, tint = 0xFFFFFFFF }, Batch)
	local h = b.h
	b.gc = ffi.gc(new 'char[1]', function() api.block_free(E, h) end)
	return b
end
local function set_sprite(b, i, q, x, y, r, sx, sy, ox, oy, kx, ky)
	local view = b.texture.q
	if type(q) == 'table' and q._name == 'Quad' then view = q.q
	else x, y, r, sx, sy, ox, oy, kx, ky = q, x, y, r, sx, sy, ox, oy, kx end
	sx = sx or 1
	api.batch_set(b.h, i, view, b.tint, x or 0, y or 0, r or 0, sx, sy or sx, ox or 0, oy or 0, kx or 0, ky or 0)
end
--- Remember which layer a sprite shows. Only batches that need it keep a list.
local function set_layer(b, i, layer)
	if not b.layers then
		b.layers = {}
		for k = 0, b.n - 1 do b.layers[k] = 0 end
	end
	b.layers[i] = layer
end
function Batch:addLayer(layer, ...)
	if self.texture.kind ~= 'array' then error('addLayer can only be called on a SpriteBatch that uses an Array Texture!', 2) end
	if layer < 1 or layer > self.texture.layers then error(('Invalid layer: %d (Texture has %d layers)'):format(layer, self.texture.layers), 2) end
	set_layer(self, self.n, layer - 1)
	set_sprite(self, self.n, ...)
	self.n = self.n + 1
	self.h.n = self.n * 4
	return self.n
end
function Batch:setLayer(i, layer, ...)
	if i < 1 or i > self.n then error('Invalid sprite index: ' .. tostring(i), 2) end
	set_layer(self, i - 1, layer - 1)
	set_sprite(self, i - 1, ...)
end
function Batch:attachAttribute(name, mesh)
	if not mesh.attrs[name] then error("The specified mesh does not have a vertex attribute named '" .. tostring(name) .. "'", 2) end
	if mesh.count < max(self.size, self.n) * 4 then error('Mesh has too few vertices to be attached to this SpriteBatch (at least ' .. max(self.size, self.n) * 4 .. ' vertices are required)', 2) end
	self.extra = self.extra or {}
	self.extra[name] = mesh
	self.mesh = nil
end
--- With attached attributes, the sprites are drawn as a mesh.
local function draw_attached(b, first, n, ...)
	local t = b.mesh
	if not t or t.count < b.n * 4 then
		local most = max(b.size, b.n)
		t = g.newMesh(most * 4, 'triangles', 'stream')
		local map = new('uint32_t[?]', most * 6)
		for i = 0, most - 1 do
			for k, v in ipairs { 0, 1, 2, 2, 1, 3 } do map[i * 6 + k - 1] = i * 4 + v end
		end
		t:setVertexMap(love.data.newByteData(ffi.string(map, most * 24)), 'uint32')
		for name, other in pairs(b.extra) do t:attachAttribute(name, other) end
		b.mesh = t
	end
	t:setVertices(love.data.newByteData(ffi.string(ffi.cast('const char *', b.h.data), b.n * 80)))
	t:setTexture(b.texture)
	t:setDrawRange(first * 6 + 1, n * 6)
	draw_mesh(t, 1, ...)
end
function Batch:add(...)
	if self.texture.kind == 'array' then
		local q = ...
		set_layer(self, self.n, type(q) == 'table' and q._name == 'Quad' and q.q.layer or 0)
	end
	set_sprite(self, self.n, ...)
	self.n = self.n + 1
	self.h.n = self.n * 4
	return self.n
end
function Batch:set(i, ...)
	if i < 1 or i > self.n then error('Invalid sprite index: ' .. tostring(i), 2) end
	set_sprite(self, i - 1, ...)
end
function Batch:clear() self.n, self.h.n = 0, 0 end
function Batch:flush() end
function Batch:setTexture(t) self.texture = t end
function Batch:getTexture() return self.texture end
function Batch:setColor(r, green, b, a)
	if type(r) == 'table' then r, green, b, a = r[1], r[2], r[3], r[4] end
	if r == nil then self.color, self.tint = nil, 0xFFFFFFFF return end
	local c = api.pack(r, green, b, a or 1)
	self.tint = c
	-- The colour is kept as bytes, and read back as such.
	self.color = { bit.band(c, 255) / 255, bit.band(bit.rshift(c, 8), 255) / 255, bit.band(bit.rshift(c, 16), 255) / 255, bit.rshift(c, 24) / 255 }
end
function Batch:getColor() if self.color then return unpack(self.color) end end
function Batch:getCount() return self.n end
function Batch:getBufferSize() return max(self.size, self.n) end
function Batch:setDrawRange(start, count) self.first, self.many = start, count end
function Batch:getDrawRange() if self.first then return self.first, self.many end end
function Batch:_free() ffi.gc(self.gc, nil) api.block_free(E, self.h) end
function Batch:_draw(...)
	local first, n = 0, self.n
	if self.first then first, n = self.first - 1, min(self.many, self.n - self.first + 1) end
	if n <= 0 then return end
	if self.extra then return draw_attached(self, first, n, ...) end
	local layers = self.layers
	if not layers then return block_draw(E, self.h, first * 4, n * 4, self.texture.id, -1, ...) end
	local i, stop = first, first + n
	while i < stop do
		local k, layer = i + 1, layers[i]
		while k < stop and layers[k] == layer do k = k + 1 end
		block_draw(E, self.h, i * 4, (k - i) * 4, self.texture.id, layer, ...)
		i = k
	end
end

-- Particle systems -------------------------------------------------------

local Particles = class('ParticleSystem', Drawable)
local inserts = enum('insert mode', { 'top', 'bottom', 'random' })
local areas = enum('particle distribution', { 'none', 'uniform', 'normal', 'ellipse', 'borderellipse', 'borderrectangle' })
-- All systems share one generator, so that equal systems do not look the same.
local chance = new 'b2d_Rng'
api.seed(chance, 0xCBBF7A44, 0x0139408D)
local MOST = 2147483647 / 4
local function particles(texture)
	if texture.kind ~= '2d' then error('Only 2D textures can be used with ParticleSystems.', 3) end
	local p = setmetatable({ texture = texture, h = new 'b2d_Particles', quads = {}, centred = true }, Particles)
	local h = p.h
	p.gc = ffi.gc(new 'char[1]', function() api.particles_room(h, 0) end)
	return p
end
local function centre(p)
	local q = p.quads[1] and p.quads[1].q or p.texture.q
	p.h.ox, p.h.oy = q.w * 0.5, q.h * 0.5
end
function g.newParticleSystem(texture, size)
	size = size or 1000
	if size < 1 or size > MOST then error('Invalid ParticleSystem size', 2) end
	local p = particles(texture)
	local h = p.h
	h.active, h.lifetime = 1, -1
	h.n_sizes, h.sizes[0] = 1, 1
	h.n_colors = 1
	for i = 0, 3 do h.colors[i] = 1 end
	centre(p)
	api.particles_room(h, size)
	return p
end
function Particles:clone()
	local p = particles(self.texture)
	local h = p.h
	ffi.copy(h, self.h, ffi.sizeof 'b2d_Particles')
	h.data, h.base = 0, 0
	p.centred = self.centred
	if self.quads[1] then p:setQuads(self.quads) end
	h.ox, h.oy = self.h.ox, self.h.oy
	api.particles_room(h, self.h.cap)
	return p
end
function Particles:setTexture(t)
	if t.kind ~= '2d' then error('Only 2D textures can be used with ParticleSystems.', 2) end
	self.texture = t
	if self.centred then centre(self) end
end
function Particles:getTexture() return self.texture end
function Particles:setBufferSize(n)
	if n < 1 or n > MOST then error('Invalid buffer size', 2) end
	api.particles_room(self.h, n)
end
function Particles:getBufferSize() return self.h.cap end
function Particles:setInsertMode(mode) self.h.insert = inserts[mode] end
function Particles:getInsertMode() return inserts.names[self.h.insert] end
function Particles:setEmissionRate(rate)
	if rate < 0 then error('Invalid emission rate', 2) end
	self.h.rate = rate
	self.h.counter = min(self.h.counter, 1 / rate)
end
function Particles:getEmissionRate() return self.h.rate end
function Particles:setEmitterLifetime(t) self.h.life, self.h.lifetime = t, t end
function Particles:getEmitterLifetime() return self.h.lifetime end
function Particles:setParticleLifetime(low, high)
	high = high or low
	if low < 0 or high < 0 then error('Invalid particle lifetime (must be >= 0)', 2) end
	self.h.life_min, self.h.life_max = low, high == 0 and low or high
end
function Particles:getParticleLifetime() return self.h.life_min, self.h.life_max end
function Particles:setPosition(x, y)
	local h = self.h
	h.x, h.y, h.old_x, h.old_y = x, y, x, y
end
function Particles:getPosition() return self.h.x, self.h.y end
function Particles:moveTo(x, y) self.h.x, self.h.y = x, y end
function Particles:setEmissionArea(kind, x, y, angle, relative)
	local h = self.h
	local k = areas[kind or 'none']
	if k == 0 then x, y, angle, relative = 0, 0, 0, false end
	if x < 0 or y < 0 then error('Invalid area spread parameters (must be >= 0)', 2) end
	h.area, h.area_x, h.area_y, h.area_angle, h.area_relative = k, x, y, angle or 0, relative and 1 or 0
end
function Particles:getEmissionArea()
	local h = self.h
	return areas.names[h.area], h.area_x, h.area_y, h.area_angle, h.area_relative ~= 0
end
function Particles:setAreaSpread(kind, x, y) self:setEmissionArea(kind, x, y) end
function Particles:getAreaSpread() return areas.names[self.h.area], self.h.area_x, self.h.area_y end
for name, field in pairs { Direction = 'direction', Spread = 'spread', SpinVariation = 'spin_variation', SizeVariation = 'size_variation' } do
	Particles['set' .. name] = function(self, v)
		if name == 'SizeVariation' and (v < 0 or v > 1) then error('Size variation has to be between 0 and 1, inclusive.', 2) end
		self.h[field] = v
	end
	Particles['get' .. name] = function(self) return self.h[field] end
end
for name, field in pairs { Speed = 'speed', RadialAcceleration = 'radial', TangentialAcceleration = 'tangent', LinearDamping = 'damping', Rotation = 'rotation', Spin = 'spin' } do
	local from, to = field .. (name == 'Spin' and '_start' or '_min'), field .. (name == 'Spin' and '_end' or '_max')
	Particles['set' .. name] = function(self, low, high) self.h[from], self.h[to] = low, high or low end
	Particles['get' .. name] = function(self) return self.h[from], self.h[to] end
end
function Particles:setLinearAcceleration(x, y, x2, y2)
	local h = self.h
	h.ax_min, h.ay_min, h.ax_max, h.ay_max = x, y, x2 or x, y2 or y
end
function Particles:getLinearAcceleration()
	local h = self.h
	return h.ax_min, h.ay_min, h.ax_max, h.ay_max
end
function Particles:setSizes(...)
	local n = select('#', ...)
	if n > 8 then error('At most eight (8) sizes may be used.', 2) end
	if type((...)) ~= 'number' then N.bad(1, 'setSizes', 'number', (...)) end
	for i = 1, n do self.h.sizes[i - 1] = (select(i, ...)) end
	self.h.n_sizes = n
end
function Particles:getSizes()
	local out = {}
	for i = 1, self.h.n_sizes do out[i] = self.h.sizes[i - 1] end
	return unpack(out)
end
function Particles:setColors(...)
	local list = { ... }
	if type(list[1]) ~= 'table' then
		local n = select('#', ...)
		if n ~= 3 and (n % 4 ~= 0 or n == 0) then error(('Expected red, green, blue, and alpha. Only got %d of 4 components.'):format(n % 4), 2) end
		local flat = list
		list = {}
		for i = 1, n, 4 do list[#list + 1] = { flat[i], flat[i + 1], flat[i + 2], flat[i + 3] } end
	end
	if #list > 8 then error('At most eight (8) colors may be used.', 2) end
	for i, c in ipairs(list) do
		for k = 1, 4 do self.h.colors[(i - 1) * 4 + k - 1] = min(max(c[k] or 1, 0), 1) end
	end
	self.h.n_colors = #list
end
function Particles:getColors()
	local out = {}
	for i = 0, self.h.n_colors - 1 do
		local c = self.h.colors
		out[i + 1] = { c[i * 4], c[i * 4 + 1], c[i * 4 + 2], c[i * 4 + 3] }
	end
	return unpack(out)
end
function Particles:setQuads(first, ...)
	local list = {}
	if type(first) == 'table' and first._name ~= 'Quad' then for i, q in ipairs(first) do list[i] = q end
	else list = { first, ... } end
	local n = #list
	self.quads = list
	self.views = n > 0 and new('b2d_Quad[?]', n) or nil
	for i, q in ipairs(list) do self.views[i - 1] = q.q end
	self.h.quads, self.h.n_quads = n > 0 and addr(self.views) or 0, n
	if self.centred then centre(self) end
end
function Particles:getQuads() return { unpack(self.quads) } end
function Particles:setOffset(x, y) self.h.ox, self.h.oy, self.centred = x, y, false end
function Particles:getOffset() return self.h.ox, self.h.oy end
function Particles:setRelativeRotation(on) self.h.turned = on and 1 or 0 end
function Particles:hasRelativeRotation() return self.h.turned ~= 0 end
function Particles:getCount() return self.h.n end
function Particles:start() self.h.active = 1 end
function Particles:stop() self.h.active, self.h.life, self.h.counter = 0, self.h.lifetime, 0 end
function Particles:pause() self.h.active = 0 end
function Particles:reset() api.particles_reset(self.h) end
function Particles:emit(n) if n > 0 then api.particles_emit(self.h, chance, n) end end
function Particles:isActive() return self.h.active ~= 0 end
function Particles:isPaused() return self.h.active == 0 and self.h.life < self.h.lifetime end
function Particles:isStopped() return self.h.active == 0 and self.h.life >= self.h.lifetime end
function Particles:update(dt) api.particles_update(self.h, chance, dt) end
function Particles:_free() ffi.gc(self.gc, nil) api.particles_room(self.h, 0) end
function Particles:_draw(...) api.particles_draw(E, self.h, self.texture.q, self.texture.id, ...) end

-- The window -------------------------------------------------------------

function g.getWidth() return E.ww end
function g.getHeight() return E.wh end
function g.getDimensions() return E.ww, E.wh end
g.getPixelWidth, g.getPixelHeight, g.getPixelDimensions = g.getWidth, g.getHeight, g.getDimensions
function g.getDPIScale() return 1 end
function g.isCreated() return E.window ~= 0 end
function g.isActive() return E.window ~= 0 and E.visible ~= 0 end
function g.isGammaCorrect() return E.gamma ~= 0 end
function g.getStats(out)
	out = out or {}
	out.drawcalls = E.draws + (E.count > 0 and 1 or 0)
	out.drawcallsbatched, out.canvasswitches, out.shaderswitches = E.batched, E.canvas_switches, E.switches
	out.canvases, out.images, out.fonts, out.texturememory = n_canvases, n_images, n_fonts, texture_bytes
	return out
end
local strings = {}
function g.getRendererInfo() return 'OpenGL', strings.version, strings.vendor, strings.renderer end
function g.getSupported(out)
	out = out or {}
	for _, k in ipairs { 'clampzero', 'lighten', 'glsl3', 'instancing', 'fullnpot', 'pixelshaderhighp', 'shaderderivatives', 'multicanvasformats' } do out[k] = true end
	return out
end
function g.getSystemLimits(out)
	out = out or {}
	out.pointsize, out.texturesize, out.multicanvas, out.canvasmsaa = 2047, E.max_texture, 8, 32
	out.texturelayers, out.volumetexturesize, out.cubetexturesize, out.anisotropy = 2048, 16384, E.max_texture, 16
	return out
end
function g.getCanvasFormats(readable)
	local out = {}
	for k, v in pairs(formats) do out[k] = v ~= 13 end
	out.stencil8 = readable ~= true
	return out
end
local extensions = {}
local function has(name)
	if extensions[name] == nil then extensions[name] = ffi.C.b2d_sdl_gl_has(name) end
	return extensions[name]
end
function is_supported(name)
	if packed[name] then
		if name:find '^DXT' then return has 'GL_EXT_texture_compression_s3tc' end
		if name:find '^PVR' then return has 'GL_IMG_texture_compression_pvrtc' end
		if name:find '^ASTC' then return has 'GL_KHR_texture_compression_astc_ldr' end
		return true
	end
	return formats[name] ~= nil and formats[name] < 19 and formats[name] ~= 3
end
function g.getImageFormats()
	local out = {}
	for k, v in pairs(formats) do if v < 13 and v ~= 3 or v > 13 and v < 19 then out[k] = true end end
	out.normal, out.hdr = nil, nil
	for k in pairs(packed) do out[k] = is_supported(k) end
	return out
end
function g.getTextureTypes() return { ['2d'] = true, array = true, cube = true, volume = true } end

local shots = {}
function g.captureScreenshot(what) shots[#shots + 1] = what end
function g.present()
	if target ~= window_target then error('present cannot be called while a Canvas is active.', 2) end
	if #shots > 0 then
		local list = shots
		shots = {}
		for _, what in ipairs(list) do
			local data = N.use 'image'.newImageData(E.ww, E.wh)
			api.shot(E, data.b.data)
			if type(what) == 'function' then what(data)
			elseif type(what) == 'string' then data:encode(what:match '%.(%w+)$' or 'png', what)
			else what:push(data) end
		end
	end
	api.present(E)
end

--- Called by love.window once there is a context.
function N.graphics_open(gl)
	strings = gl
	local _, pixel = Shaders.glsl(Shaders.default_pixel)
	local vertex = (Shaders.glsl(Shaders.default_vertex))
	local p, err = program(vertex, pixel)
	if not p then error(err, 0) end
	E.plain, E.prog = p, p
	vertex, pixel = Shaders.glsl(Shaders.default_layers)
	E.arrays = program(vertex, pixel) or error(N.failure(), 0)
	E.many = program(Shaders.slots()) or error(N.failure(), 0)
	local many = ffi.cast('b2d_Prog *', E.many)
	many.units = 0
	for i = 0, 15 do api.sampler(many, api.uniform_at(many, addr('slot' .. i))) end
	many.units = 1
	defaults()
	g.origin()
end

E.m = ORIGIN
N.prims, N.standard_format, N.Drawable = prims, standard, Drawable
g._class = { Image = Image, Canvas = Canvas, Mesh = Mesh, Shader = Shader, Font = Font, Text = Text, SpriteBatch = Batch, ParticleSystem = Particles, Quad = Quad }
return g
