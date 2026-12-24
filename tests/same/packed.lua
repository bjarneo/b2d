-- Compressed textures: makes a file of each kind, reads it and draws it.
return function(tests, say, try, drawn)
	local g, floor = love.graphics, math.floor
	local char, rep = string.char, string.rep
	local function u32(...) local out = {} for i, v in ipairs { ... } do out[i] = char(v % 256, floor(v / 256) % 256, floor(v / 65536) % 256, floor(v / 16777216) % 256) end return table.concat(out) end
	local function big(...) return (u32(...):gsub('(.)(.)(.)(.)', '%4%3%2%1')) end
	local function noise(n, seed)
		local r, out = seed or 7, {}
		for i = 1, n do r = (r * 1103 + 12345) % 65536 out[i] = char(floor(r / 7) % 256) end
		return table.concat(out)
	end
	local function levels(w, h, bw, bh, bytes)
		local out, i = {}, 1
		while true do
			out[i] = noise(math.ceil(w / bw) * math.ceil(h / bh) * bytes, i * 31)
			if w == 1 and h == 1 then return out end
			w, h, i = math.max(floor(w / 2), 1), math.max(floor(h / 2), 1), i + 1
		end
	end
	local function dds(w, h, mips, flags, code, bits, r, green, b, a, data, extra)
		return 'DDS ' .. u32(124, 0x1007, h, w, 0, 0, mips) .. rep('\0', 44) .. u32(32, flags) .. code .. u32(bits, r, green, b, a, 0x1000, 0, 0, 0, 0) .. (extra or '') .. data
	end
	local function dx10(w, h, mips, n, data) return dds(w, h, mips, 4, 'DX10', 0, 0, 0, 0, 0, data, u32(n, 3, 0, 1, 0)) end
	local function fourcc(w, h, mips, code, data) return dds(w, h, mips, 4, code, 0, 0, 0, 0, 0, data) end
	local function ktx(w, h, gl, list, e)
		local f, out = e or u32, {}
		for i, l in ipairs(list) do out[i] = f(#l) .. l .. rep('\0', -#l % 4) end
		return '\171KTX 11\187\r\n\26\n' .. f(0x04030201, 0, 1, 0, gl, 0x1907, w, h, 0, 0, 1, #list, 8) .. 'abcdefgh' .. table.concat(out)
	end
	local function pvr(w, h, code, count, data, space, kind) return u32(0x03525650, 0, code, 0, space or 0, kind or 0, h, w, 1, 1, 1, count, 4) .. 'meta' .. data end
	local function short(v) return char(floor(v / 256), v % 256) end
	local function pkm(w, h, version, code, data) return 'PKM ' .. version .. short(code) .. short(math.ceil(w / 4) * 4) .. short(math.ceil(h / 4) * 4) .. short(w) .. short(h) .. data end
	local function astc(x, y, w, h, data) local function s(v) return char(v % 256, floor(v / 256), 0) end return '\19\171\161\92' .. char(x, y, 1) .. s(w) .. s(h) .. s(1) .. data end

	local all = table.concat
	local files = {
		dxt1 = fourcc(32, 16, 6, 'DXT1', all(levels(32, 16, 4, 4, 8))), dxt3 = fourcc(30, 18, 1, 'DXT3', noise(8 * 5 * 16)), dxt5 = fourcc(16, 16, 5, 'DXT5', all(levels(16, 16, 4, 4, 16))),
		ati1 = fourcc(16, 16, 1, 'ATI1', noise(128)), bc4s = fourcc(16, 16, 1, 'BC4S', noise(128)), ati2 = fourcc(16, 16, 1, 'ATI2', noise(256)), bc5s = fourcc(16, 16, 1, 'BC5S', noise(256)),
		bc7 = dx10(16, 16, 5, 98, all(levels(16, 16, 4, 4, 16))), bc7s = dx10(16, 16, 1, 99, noise(256)), bc6 = dx10(16, 16, 1, 95, noise(256)), bc6s = dx10(16, 16, 1, 96, noise(256)),
		short = fourcc(16, 16, 1, 'DXT1', noise(100)), cut = fourcc(32, 16, 6, 'DXT1', noise(300)),
		ktx_dxt1 = ktx(16, 16, 0x83F0, levels(16, 16, 4, 4, 8)), ktx_etc1 = ktx(16, 16, 0x8D64, { noise(128) }), ktx_etc2 = ktx(16, 16, 0x9274, levels(16, 16, 4, 4, 8)), ktx_big = ktx(16, 16, 0x9278, levels(16, 16, 4, 4, 16), big),
		ktx_bc7 = ktx(16, 8, 0x8E8D, { noise(128) }), ktx_eac = ktx(16, 16, 0x9272, { noise(256) }), ktx_eacs = ktx(16, 16, 0x9271, { noise(128) }), ktx_a1 = ktx(16, 16, 0x9276, { noise(128) }), ktx_bad = ktx(16, 16, 0x1234, { noise(128) }),
		pvr_dxt5 = pvr(16, 16, 11, 5, all(levels(16, 16, 4, 4, 16))), pvr_bc5s = pvr(16, 16, 13, 1, noise(256), 0, 1), pvr_bc7 = pvr(16, 16, 15, 1, noise(256), 1), pvr_etc2 = pvr(16, 16, 23, 1, noise(256)), pvr_pvrtc = pvr(16, 16, 3, 2, noise(128 + 32)), pvr_2bpp = pvr(8, 8, 1, 1, noise(32)), pvr_astc = pvr(16, 16, 31, 1, noise(144)), pvr_bad = pvr(16, 16, 99, 1, noise(256)),
		pvr2 = u32(52, 16, 16, 1, 0x20, 128, 4, 0, 0, 0, 0, 0x21525650, 1) .. noise(128),
		pkm1 = pkm(14, 15, '10', 0, noise(128)), pkm2 = pkm(16, 16, '20', 3, noise(256)), pkm_r = pkm(16, 16, '20', 7, noise(128)), pkm_bad = pkm(16, 16, '20', 77, noise(128)),
		astc = astc(4, 4, 16, 16, noise(256)), astc2 = astc(8, 6, 20, 13, noise(144)), astc_short = astc(4, 4, 16, 16, noise(200)), astc_bad = astc(7, 7, 16, 16, noise(256)),
		rgba = dds(8, 8, 1, 0x41, '\0\0\0\0', 32, 0xff, 0xff00, 0xff0000, 0xff000000, noise(256)), bgra = dds(8, 8, 1, 0x41, '\0\0\0\0', 32, 0xff0000, 0xff00, 0xff, 0xff000000, noise(256)),
		rgb565 = dds(8, 8, 1, 0x40, '\0\0\0\0', 16, 0xf800, 0x7e0, 0x1f, 0, noise(128)), grey = dds(8, 8, 1, 0x20000, '\0\0\0\0', 8, 0xff, 0, 0, 0, noise(64)), half = fourcc(4, 4, 1, 'q\0\0\0', noise(128)), float = dx10(4, 4, 1, 2, rep('\0\0\0\63\0\0\128\62\0\0\64\63\0\0\128\63', 16)), odd = dx10(8, 8, 1, 3, noise(1024)),
		nothing = 'just some text that is not a picture, and long enough to hold any of the headers that are looked for in here, all of them, really',
	}
	local names = {}
	for k in pairs(files) do names[#names + 1] = k end
	table.sort(names)

	function tests.packed()
		say('formats', g.getImageFormats()) say('canvas formats', g.getCanvasFormats()) say('readable', g.getCanvasFormats(true)) say('not readable', g.getCanvasFormats(false))
		for _, k in ipairs(names) do
			local file = love.filesystem.newFileData(files[k], k)
			say(k, love.image.isCompressed(file))
			try(k .. ' data', function()
				local c = love.image.newCompressedData(file)
				local out = {}
				for i = 1, c:getMipmapCount() do out[i] = { c:getDimensions(i) } end
				local d = c:clone()
				return c:type(), c:getFormat(), c:getSize(), out, c:getString() == d:getString(), d:getFormat(), d:getWidth(), d:getHeight(1), love.data.encode('string', 'hex', love.data.hash('md5', c))
			end)
			try(k .. ' pixels', function() local d = love.image.newImageData(file) return d:getFormat(), d:getWidth(), d:getHeight(), love.data.encode('string', 'hex', love.data.hash('md5', d)) end)
		end
		drawn('packed', function()
			for i, k in ipairs(names) do
				local x, y = (i - 1) % 8 * 32, floor((i - 1) / 8) * 32
				for j = 0, 1 do
					local ok, img = pcall(g.newImage, love.filesystem.newFileData(files[k], k), { mipmaps = j == 1 })
					say(k .. ' image', ok, ok and { img:getMipmapCount(), img:getFormat(), img:isCompressed(), img:isFormatLinear(), img:getWidth(), img:getHeight(), img:getMipmapFilter() })
					if ok then img:setFilter('nearest', 'nearest') g.draw(img, x + j * 17, y, 0, j == 1 and .3 or .8) end
				end
			end
		end)
		drawn('packed layers', function()
			local function d(k) return love.image.newCompressedData(love.filesystem.newFileData(files[k], k)) end
			local a = g.newArrayImage({ d 'dxt5', d 'pvr_dxt5' }, { mipmaps = true })
			g.drawLayer(a, 1, 0, 0, 0, 4) g.drawLayer(a, 2, 70, 0, .1, 4) g.drawLayer(a, 2, 150, 0, 0, .4)
			g.draw(g.newImage(d 'pvr_dxt5'), 0, 80, 0, 4)
			local s = d 'dxt5' try('volume', g.newVolumeImage, { s, s, s }) local b = d 'bc7' local v = g.newVolumeImage { b, b, b } say('volume bc7', v:getDepth(), v:getFormat(), v:getMipmapCount())
			local c = g.newCubeImage { s, s, s, s, s, s } say('cube', c:getWidth(), c:getTextureType())
			try('mips', g.newImage, { d 'dxt5', d 'dxt1' })
		end)
	end
	function tests.pictures()
		-- Pictures cut into the sides of a cube and the layers of a volume.
		local function p(w, h) local d = love.image.newImageData(w, h) d:mapPixel(function(x, y) return x / w, y / h, (x + y) % 2, 1 end) return d end
		local look = g.newShader('extern CubeImage c; extern VolumeImage v; vec4 effect(vec4 k, Image t, vec2 u, vec2 q) { return u.x < 0.5 ? Texel(c, vec3(u * 4.0 - vec2(1.0, 2.0), 0.7)) : Texel(v, vec3(u.x * 2.0 - 1.0, u.y, u.y)); }')
		for i, s in ipairs { { 24, 32 }, { 32, 24 }, { 8, 48 }, { 48, 8 }, { 10, 11 } } do
			drawn('cube ' .. i, function()
				try('cube', function() look:send('c', g.newCubeImage(p(s[1], s[2]))) end)
				try('faces', function() return select('#', love.image.newCubeFaces(p(s[1], s[2]))) end)
				try('volume', function() local v = g.newVolumeImage(p(s[1], s[2]), { mipmaps = i == 3 }) look:send('v', v) return v:getDepth(), v:getMipmapCount() end)
				g.setShader(look) g.draw(g.newImage(p(8, 8)), 0, 0, 0, 20) g.setShader()
			end)
		end
		try('missing mips', g.newImage, { p(16, 16), p(8, 8) }) try('wrong size', g.newImage, { p(4, 4), p(3, 2), p(1, 1) }) try('good mips', function() return g.newImage { p(4, 4), p(2, 2), p(1, 1) }:getMipmapCount() end)
		try('sizes', g.newArrayImage, { p(4, 4), p(4, 5) }) try('few sides', g.newCubeImage, { p(4, 4), p(4, 4) }) try('not square', g.newCubeImage, { { p(4, 5) }, { p(4, 5) }, { p(4, 5) }, { p(4, 5) }, { p(4, 5) }, { p(4, 5) } })
		local i = g.newImage(p(8, 8), { mipmaps = true }) try('replace', i.replacePixels, i, p(4, 4), 1, 1, 2, 2) try('outside', i.replacePixels, i, p(4, 4), 1, 1, 5, 2) try('level', i.replacePixels, i, p(4, 4), 1, 2) try('slice', i.replacePixels, i, p(4, 4), 2)
	end
	function tests.gamma()
		say('gamma', g.isGammaCorrect(), g.newCanvas(4, 4):getFormat(), g.newCanvas(4, 4, { format = 'rgba8' }):getFormat())
		local d = love.image.newImageData(32, 32) d:mapPixel(function(x, y) return x / 31, y / 31, .5, 1 end)
		local a, b = g.newImage(d), g.newImage(d, { linear = true })
		say('linear', a:isFormatLinear(), b:isFormatLinear(), a:getFormat())
		drawn('gamma', function()
			g.clear(.2, .3, .4) g.draw(a, 0, 0) g.draw(b, 40, 0) g.setColor(.5, .8, .3, .5) g.draw(a, 80, 0) g.rectangle('fill', 0, 40, 60, 30) g.circle('fill', 100, 60, 25)
			g.points { { 10, 100, .5, .6, .7, 1 }, { 14, 100, .1, .2, .9, 1 } } g.print({ { 1, .5, .2 }, 'Gamma ', { .1, .5, .9, .5 }, 'text' }, 20, 90, 0, 1.5)
			local m = g.newMesh({ { 0, 0, 0, 0, .9, .1, .2 }, { 60, 0, 1, 0, .1, .9, .2 }, { 60, 40, 1, 1, .5, .5, .2 } }, 'fan') g.draw(m, 150, 10) g.setColor(1, 1, 1) g.draw(m, 150, 60)
			for i, f in ipairs { 'srgba8', 'rgba8', 'rgba16f' } do
				local c = g.newCanvas(40, 40, { format = f }) g.setCanvas(c) g.clear(.5, .2, .6) g.setColor(.4, .7, .2, .6) g.rectangle('fill', 5, 5, 20, 20) g.draw(a, 10, 10) g.setColor(1, 1, 1) g.setCanvas()
				say(f, c:newImageData():getPixel(6, 6)) say(f .. ' clear', c:newImageData():getPixel(1, 1)) g.draw(c, i * 50, 130)
			end
			local s = g.newShader 'extern vec4 k; extern vec4 l[2]; vec4 effect(vec4 c, Image t, vec2 u, vec2 p) { return k * 0.5 + l[1] * 0.5; }' s:sendColor('k', { .5, .2, .8, 1 }) s:sendColor('l', { 1, 1, 1, 1 }, { .3, .6, .9, 1 }) g.setShader(s) g.rectangle('fill', 200, 130, 30, 30) g.setShader()
			local q = g.newSpriteBatch(a, 4) q:setColor(.5, .6, .7) q:add(0, 0) g.setColor(.7, .3, .4) g.draw(q, 210, 100)
		end)
	end
end
