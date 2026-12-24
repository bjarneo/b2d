-- love.font, and fonts at other pixel densities.
return function(tests, say, try)
	local f = love.font
	local function sum(d) return love.data.encode('string', 'hex', love.data.hash('md5', d:getString())) end
	local fnt = 'info size=10 unicode=1\ncommon lineHeight=12 base=9\npage id=0 file="a.png"\nchar id=65 x=0 y=0 width=5 height=6 xoffset=1 yoffset=2 xadvance=7 page=0\n'
		.. 'char id=66 x=5 y=0 width=4 height=7 xoffset=0 yoffset=1 xadvance=5 page=0\nkerning first=65 second=66 amount=-2\n'
	function tests.font()
		local page = love.image.newImageData(32, 16)
		page:mapPixel(function(x, y) return (x % 5) / 5, y / 16, 1, 1 end)
		local strip = love.image.newImageData(20, 8)
		strip:mapPixel(function(x, y) if x % 6 == 0 then return 1, 0, 1, 1 end return x / 20, y / 8, 0, 1 end)
		local def = love.filesystem.newFileData(fnt, 'x.fnt')
		local list = { f.newRasterizer(), f.newRasterizer(20), f.newRasterizer(13, 'mono'), f.newTrueTypeRasterizer(15.7, 'light', 1.5), f.newTrueTypeRasterizer(9, 'none'),
			f.newBMFontRasterizer(def, page), f.newBMFontRasterizer(def, { page }, 2), f.newRasterizer(def, page), f.newImageRasterizer(strip, 'abc'), f.newImageRasterizer(strip, 'aé', 2, 2) }
		for i, r in ipairs(list) do
			say('raster ' .. i, r:type(), r:getHeight(), r:getAdvance(), r:getAscent(), r:getDescent(), r:getLineHeight(), r:getGlyphCount(), r:hasGlyphs 'AB', r:hasGlyphs 'ab', r:hasGlyphs(65, 66), r:hasGlyphs 'ÿ€')
			for _, c in ipairs { 'A', 'a', 'B', 233, ' ', 'g', '\t' } do
				local g = i % 2 == 0 and r:getGlyphData(c) or f.newGlyphData(r, c)
				say('glyph ' .. i .. ' ' .. c, g:type(), g:getWidth(), g:getHeight(), g:getGlyph(), g:getGlyphString(), g:getAdvance(), g:getFormat(), g:getSize())
				say('box', g:getBearing()) say('box', g:getBoundingBox()) say('box', g:getDimensions())
				if g:getSize() > 0 then say('pixels', sum(g), sum(g:clone())) end
			end
			-- The same font in love.graphics.
			local font = love.graphics.newFont(r)
			local canvas = love.graphics.newCanvas(160, 80)
			say('font ' .. i, font:getWidth 'AB ab', font:getHeight(), font:getAscent(), font:getDescent(), font:getBaseline(), font:getDPIScale(), font:getKerning('A', 'B'), font:getWrap('AB ab ba BA', 30))
			canvas:renderTo(function() love.graphics.setFont(font) love.graphics.print('AB ab\tgA', 3, 4) love.graphics.printf('AB ab ba', 3, 30, 60, 'justify') end)
			say('drawn ' .. i, sum(canvas:newImageData()))
		end
		for i, n in ipairs { 12.2, 12.7, 1.9 } do say('size ' .. i, love.graphics.newFont(n):getHeight()) end
		for _, a in ipairs { { 12, 'normal', 2 }, { 20, 'mono', 0.5 }, { 11, nil, 1.25 } } do local x = love.graphics.newFont(unpack(a, 1, 3)) say('dpi', x:getHeight(), x:getWidth 'Hello AV world', x:getAscent(), x:getDPIScale()) end
		try('font bad', love.graphics.newFont, 0) try('font bad', f.newRasterizer, 12, 'x') try('font bad', f.newRasterizer, love.data.newByteData 'nonsense') try('font bad', f.newBMFontRasterizer, love.filesystem.newFileData('info', 'x'))
	end
end
