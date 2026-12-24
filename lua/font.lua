-- love.font: rasterizers and the pictures of glyphs. Each kind of font is read
-- into a function that fills in the engine's font, `fill(h, level)`. The fonts of
-- love.graphics are made by the same functions.
local N = ...
local ffi, api, addr = N.ffi, N.api, N.addr
local E, new, floor, max = N.E, ffi.new, math.floor, math.max
N.use 'data'
local fo = {}
local Rasterizer, GlyphData = N.class 'Rasterizer', N.class('GlyphData', N.Data)

local function utf8_error() error('UTF-8 decoding error: Invalid UTF-8', 3) end
function N.code_points(s)
	local out, i, n = {}, 1, #s
	while i <= n do
		local b = s:byte(i)
		local more = b >= 0xF0 and 3 or b >= 0xE0 and 2 or b >= 0xC0 and 1 or 0
		local c = more == 0 and b or b % 2 ^ (6 - more)
		for k = 1, more do c = c * 64 + (s:byte(i + k) or utf8_error()) % 64 end
		out[#out + 1], i = c, i + more + 1
	end
	return out
end
local function image_data(v)
	if type(v) == 'table' and v._name == 'ImageData' then return v end
	return N.use 'image'.newImageData(v)
end

function fo._image(src, glyphs, spacing, scale)
	local d = image_data(src)
	if d:getFormat() ~= 'rgba8' then error('Only 32-bit RGBA images are supported in Image Fonts!', 3) end
	local cps = N.code_points(glyphs)
	return function(h)
		h.dpi, h.count = scale or 1, #cps
		api.font_image(E, h, d.b.data, d.w, d.h, new('uint32_t[?]', #cps + 1, cps), #cps, spacing or 0)
	end, d
end

local hints = N.enum('TrueType font hinting mode', { 'normal', 'light', 'mono', 'none' })
--- A size is cut to a whole number, as LÖVE reads it.
local function whole(v) return v >= 0 and floor(v) or -floor(-v) end
function fo._truetype(bytes, size, hinting, scale)
	scale = scale or 1
	hinting = hints[hinting or 'normal']
	size = floor(whole(size or 12) * scale + 0.5)
	if size <= 0 then error('Invalid TrueType font size: ' .. size, 3) end
	return function(h, level)
		h.dpi = scale
		local code = api.font_open(E, ffi.cast('uint64_t *', N.root) + 5, h, addr(bytes), #bytes, size, hinting)
		if code ~= 0 then error('TrueType Font loading error: the file could not be opened as a font.', level + 1) end
	end
end

function fo._bmfont(text, name, images, scale)
	local folder, pages = name and name:match '^(.*)/' or nil, {}
	images = images and (images._data and { images } or type(images) == 'string' and { images } or images) or {}
	for i, d in ipairs(images) do pages[i - 1] = image_data(d) end
	local cells, pairs_, height, ascent, unicode = {}, {}, 0, 0, false
	for line in text:gmatch '[^\r\n]+' do
		local tag, v = line:match '^%S+', {}
		for k, s in line:gmatch '(%w+)="([^"]*)"' do v[k] = s end
		for k, s in line:gmatch '(%w+)=([^%s"]+)' do v[k] = v[k] or tonumber(s) or s end
		if tag == 'info' then unicode = (tonumber(v.unicode) or 0) > 0
		elseif tag == 'common' then height, ascent = v.lineHeight or 0, v.base or 0
		elseif tag == 'page' then
			local id = v.id or 0
			if not pages[id] then pages[id] = image_data((folder and folder .. '/' or '') .. v.file) end
		elseif tag == 'char' then cells[#cells + 1] = v
		elseif tag == 'kerning' then pairs_[#pairs_ + 1] = v end
	end
	if #cells == 0 then error('Invalid BMFont file (no character definitions?)', 3) end
	local list, some, guess = new('b2d_Cell[?]', #cells), new('b2d_Pair[?]', #pairs_ + 1), height == 0
	for i, v in ipairs(cells) do
		local id, page, x, y, w, h = v.id or 0, pages[v.page or 0], v.x or 0, v.y or 0, v.width or 0, v.height or 0
		if not unicode and id > 127 then error('Invalid BMFont character id (only unicode and ASCII are supported)', 3) end
		if not page then error(('Invalid BMFont character page id: %d'):format(v.page or 0), 3) end
		if page:getFormat() ~= 'rgba8' then error('Only 32-bit RGBA images are supported in BMFonts.', 3) end
		if x < 0 or y < 0 or x + max(w, 1) > page.w or y + max(h, 1) > page.h then error(('Invalid coordinates for BMFont character %d.'):format(id), 3) end
		if guess then height = max(height, h) end
		list[i - 1] = { id, page.w, page.b.data + (y * page.w + x) * 4, w, h, v.xoffset or 0, v.yoffset or 0, v.xadvance or 0 }
	end
	for i, v in ipairs(pairs_) do some[i - 1] = { v.first or 0, v.second or 0, v.amount or 0 } end
	return function(h)
		h.dpi, h.count = scale or 1, #cells
		api.font_cells(E, h, addr(list), #cells, addr(some), #pairs_, height, ascent)
	end, { pages, list, some }
end

--- Whatever `love.graphics.newFont` takes.
function fo._any(file, a, b, c)
	if type(file) == 'number' or file == nil then return fo._truetype(N.asset 'vera', file, a, b) end
	local bytes, name = N.contents(file, 'newFont')
	if type(a) == 'number' then return fo._truetype(bytes, a, b, c) end
	if a ~= nil or bytes:sub(1, 4) == 'info' then return fo._bmfont(bytes, name, a, b) end
	return fo._truetype(bytes, 12)
end

-- Rasterizers.
local function rasterizer(fill, keep)
	local h = new 'b2d_Font'
	h.bare = 1
	fill(h, 3)
	return setmetatable({ h = h, fill = fill, keep = keep, gc = ffi.gc(new 'char[1]', function() api.font_free(E, h) end) }, Rasterizer)
end
function fo.newRasterizer(...) return rasterizer(fo._any(...)) end
function fo.newTrueTypeRasterizer(file, size, hinting, scale)
	if type(file) == 'number' or file == nil then return rasterizer(fo._truetype(N.asset 'vera', file, size, hinting)) end
	return rasterizer(fo._truetype(N.contents(file, 'newTrueTypeRasterizer'), size, hinting, scale))
end
function fo.newBMFontRasterizer(file, images, scale)
	local bytes, name = N.contents(file, 'newBMFontRasterizer')
	return rasterizer(fo._bmfont(bytes, name, images, scale))
end
function fo.newImageRasterizer(...) return rasterizer(fo._image(...)) end

local out = new 'b2d_Raster'
function Rasterizer:getGlyphData(v)
	local h = self.h
	local cp = type(v) == 'string' and (N.code_points(v)[1] or utf8_error()) or tonumber(v) or N.bad(1, 'getGlyphData', 'number', v)
	api.font_glyph(h, cp, out)
	-- A strip of glyphs has one height, also for those that are not there.
	local high = h.kind == 0 and h.cells == 0 and h.ih or out.h
	local format = h.kind == 1 and 'la8' or 'rgba8'
	local n = out.w * out.h * (h.kind == 1 and 2 or 4)
	local d = N.adopt(N.blob(1, n), GlyphData, { cp = cp, w = out.w, h = high, x = out.x, y = out.y, advance = out.advance, format = format })
	if out.pixels ~= 0 then
		ffi.copy(ffi.cast('void *', d.b.data), ffi.cast('void *', out.pixels), n)
		api.free(out.pixels)
	end
	return d
end
function fo.newGlyphData(r, v)
	if type(r) ~= 'table' or r._name ~= 'Rasterizer' then N.bad(1, 'newGlyphData', 'Rasterizer', r) end
	return r:getGlyphData(v)
end
function Rasterizer:_free() ffi.gc(self.gc, nil) api.font_free(E, self.h) end
function Rasterizer:getHeight() return self.h.height end
function Rasterizer:getAdvance() return self.h.advance end
function Rasterizer:getAscent() return self.h.ascent end
function Rasterizer:getDescent() return self.h.descent end
function Rasterizer:getLineHeight() return self.h.kind == 1 and floor(self.h.height * 1.25) or self.h.height end
function Rasterizer:getGlyphCount() return self.h.count end
function Rasterizer:hasGlyphs(...)
	if select('#', ...) == 0 then N.bad(1, 'hasGlyphs', 'number', nil) end
	for i = 1, select('#', ...) do
		local v = select(i, ...)
		if v == '' then return false end
		for _, c in ipairs(type(v) == 'string' and N.code_points(v) or { v }) do
			if api.font_has(self.h, c) == 0 then return false end
		end
	end
	return true
end

function GlyphData:getWidth() return self.w end
function GlyphData:getHeight() return self.h end
function GlyphData:getDimensions() return self.w, self.h end
function GlyphData:getGlyph() return self.cp end
function GlyphData:getGlyphString() return require 'utf8'.char(self.cp) end
function GlyphData:getAdvance() return self.advance end
function GlyphData:getBearing() return self.x, self.y end
function GlyphData:getBoundingBox() return self.x, self.h - self.y, self.w, self.y - (self.h - self.y) end
function GlyphData:getFormat() return self.format end
return fo
