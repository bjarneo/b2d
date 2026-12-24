-- Prints what each part of the API gives back. Run it in LÖVE 11.5 and in b2d,
-- and compare what they print: see tests/same.sh.
local g, floor = love.graphics, math.floor
local out = {}
local function show(v)
	local t = type(v)
	if t == 'number' then return v == floor(v) and tostring(v) or ('%.5g'):format(v) end
	if t == 'table' then
		local keys, list = {}, {}
		for k in pairs(v) do keys[#keys + 1] = k end
		table.sort(keys, function(a, b) return tostring(a) < tostring(b) end)
		for i, k in ipairs(keys) do list[i] = tostring(k) .. '=' .. show(v[k]) end
		return '{' .. table.concat(list, ' ') .. '}'
	end
	if t == 'string' then return (('%q'):format(v):gsub('[^\32-\126]', function(c) return '\\' .. c:byte() end)) end
	if t == 'userdata' and v.type then return '<' .. v:type() .. '>' end
	return tostring(v)
end
local function say(name, ...)
	local list = {}
	for i = 1, select('#', ...) do list[i] = show((select(i, ...))) end
	out[#out + 1] = name .. ' = ' .. table.concat(list, ', ')
end
--- Say what a function gives, or that it failed.
local function try(name, f, ...)
	local r = { pcall(f, ...) }
	if r[1] then say(name, unpack(r, 2, table.maxn(r))) else out[#out + 1] = name .. ' failed' end
end
local function sum(data) return love.data.encode('string', 'hex', love.data.hash('md5', data)) end

local tests = {}
function tests.api()
	-- What there is: every module function, and every method of every object.
	for _, m in ipairs { 'audio', 'data', 'event', 'filesystem', 'font', 'graphics', 'image', 'joystick', 'keyboard', 'math', 'mouse', 'sound', 'system', 'thread', 'timer', 'touch', 'window', 'physics', 'video' } do
		local names = {}
		for k, v in pairs(love[m] or {}) do if type(v) == 'function' and k:sub(1, 1) ~= '_' then names[#names + 1] = k end end
		table.sort(names)
		for _, k in ipairs(names) do say('api love.' .. m .. '.' .. k) end
	end
	local id = love.image.newImageData(4, 4)
	local sd = love.sound.newSoundData(100, 44100, 16, 1)
	local img = g.newImage(id)
	local objects = {
		img, g.newCanvas(8, 8), g.newQuad(0, 0, 1, 1, 4, 4), g.newMesh(3), g.newSpriteBatch(img), g.newParticleSystem(img), g.newFont(12), g.newText(g.newFont(12)),
		g.newShader 'vec4 effect(vec4 c, Image t, vec2 u, vec2 p) { return c; }', id, sd, love.audio.newSource(sd), love.math.newRandomGenerator(), love.math.newTransform(),
		love.math.newBezierCurve(0, 0, 1, 1), love.data.newByteData(4), love.data.compress('data', 'zlib', 'abc'), love.data.newDataView(id, 0, 4), love.filesystem.newFile 'x', love.filesystem.newFileData('a', 'b.txt'),
		love.thread.newChannel(), love.thread.newThread 'return 1\n',
	}
	for _, o in pairs(objects) do
		local names = {}
		local at = getmetatable(o).__index
		-- b2d keeps inherited methods in the parent's table.
		while type(at) == 'table' do
			for k, v in pairs(at) do if type(k) == 'string' and k:sub(1, 1) ~= '_' and type(v) == 'function' then names[k] = true end end
			at = (getmetatable(at) or {}).__index
		end
		local list = {}
		for k in pairs(names) do list[#list + 1] = k end
		table.sort(list)
		for _, k in ipairs(list) do say('api ' .. o:type() .. ':' .. k) end
	end
end
function tests.math()
	local m = love.math
	m.setRandomSeed(42)
	for i = 1, 5 do say('random', m.random(), m.random(10), m.random(-5, 5), m.randomNormal(2, 1)) end
	say('state', m.getRandomState(), m.getRandomSeed())
	local r = m.newRandomGenerator(7, 9)
	say('generator', r:random(), r:random(100), r:randomNormal(), r:getState(), r:getSeed())
	r:setState '0x0123456789abcdef' say('setState', r:random())
	try('bad random', m.random, 5, 1)
	for i = 1, 6 do local x = i * 1.37 say('noise', m.noise(x), m.noise(x, x * 2), m.noise(x, 3, -x), m.noise(x, 1.5, 2, -x)) end
	say('gamma', m.gammaToLinear(.5), m.linearToGamma(.2, .4, .6))
	say('convex', m.isConvex(0, 0, 10, 0, 10, 10, 0, 10), m.isConvex(0, 0, 10, 0, 2, 2, 0, 10))
	say('triangulate', m.triangulate(0, 0, 10, 0, 2, 2, 0, 10), m.triangulate { 0, 0, 10, 0, 10, 10, 5, 12, 0, 10 })
	try('triangulate line', m.triangulate, 0, 0, 1, 1)
	local c = m.newBezierCurve(0, 0, 10, 20, 30, -5, 40, 0)
	say('curve', c:evaluate(.3), c:getDegree(), c:getControlPoint(2), c:getControlPointCount(), c:render(2), c:renderSegment(.2, .6, 2))
	say('derivative', c:getDerivative():evaluate(.5), c:getSegment(.2, .7):evaluate(.5))
	c:translate(1, 2) c:rotate(.5, 1, 1) c:scale(2, 0, 0) c:insertControlPoint(5, 5, 2) c:setControlPoint(1, 3, 3) c:removeControlPoint(4) say('curve moved', c:render(1))
	local t = m.newTransform(10, 20, .5, 2, 3, 1, 2, .1, .2)
	say('transform', t:getMatrix()) say('point', t:transformPoint(3, 4)) say('back', t:inverseTransformPoint(3, 4))
	t:translate(1, 2):rotate(.2):scale(2):shear(.1, .3) say('chained', t:getMatrix())
	say('inverse', t:inverse():getMatrix()) say('times', (t * m.newTransform(1, 2)):getMatrix()) say('affine', t:isAffine2DTransform())
	t:setMatrix('column', 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 5, 6, 0, 1) say('set', t:getMatrix()) t:reset() say('reset', t:getMatrix())
end
function tests.data()
	local d = love.data
	local text = ('The hero walks the long road. '):rep(40)
	for _, h in ipairs { 'md5', 'sha1', 'sha224', 'sha256', 'sha384', 'sha512' } do try('hash ' .. h, function() return d.encode('string', 'hex', d.hash(h, text)) end) end
	for _, f in ipairs { 'zlib', 'gzip', 'deflate', 'lz4' } do
		local c = d.compress('string', f, text)
		say('round ' .. f, #c < #text, d.decompress('string', f, c) == text)
	end
	say('base64', d.encode('string', 'base64', text, 40), d.decode('string', 'base64', 'aGVsbG8gd29ybGQ='))
	say('hex', d.encode('string', 'hex', 'abc'), d.decode('string', 'hex', '616263'))
	say('pack', d.pack('string', '<i4 >i2 z s1 d', 7, -2, 'hey', 'you', 1.5), d.unpack('<i4 >i2', '\7\0\0\0\255\254'), d.getPackedSize '<i4 i8')
	local b = d.newByteData 'hello' say('bytes', b:getString(), b:getSize(), b:clone():getString(), d.newDataView(b, 1, 3):getString())
	try('bad zlib', d.decompress, 'string', 'zlib', 'nonsense') try('bad format', d.compress, 'string', 'nope', 'x')
end
function tests.image()
	local id = love.image.newImageData(16, 8)
	id:mapPixel(function(x, y) return x / 16, y / 8, (x + y) / 24, 1 - x / 32 end)
	say('pixel', id:getPixel(3, 5)) say('size', id:getDimensions()) say('format', id:getFormat(), id:getSize())
	say('sum', sum(id:getString()))
	local back = love.image.newImageData(id:encode 'png') say('png', sum(back:getString()))
	local p = love.image.newImageData(8, 8) p:paste(id, 1, 1, 2, 2, 5, 5) say('paste', sum(p:getString()))
	try('outside', id.getPixel, id, 16, 0)
	for _, f in ipairs { 'rgba16', 'rgba16f', 'rgba32f', 'r8', 'rg8', 'r16', 'r16f', 'r32f', 'rgb565', 'rgba4', 'rgb5a1', 'rgb10a2', 'rg11b10f' } do
		try('format ' .. f, function()
			local a = love.image.newImageData(2, 1, f) a:setPixel(1, 0, .2, .4, .6, .8) local r, gr, bl, al = a:getPixel(1, 0) return a:getSize(), r, gr, bl, al
		end)
	end
end
function tests.sound()
	local s = love.sound.newSoundData(1000, 22050, 16, 2)
	for i = 0, 999 do s:setSample(i, 1, math.sin(i / 10)) s:setSample(i, 2, .5) end
	say('sound', s:getSampleCount(), s:getDuration(), s:getChannelCount(), s:getSampleRate(), s:getBitDepth(), s:getSize(), s:getSample(5), s:getSample(5, 2), sum(s:getString()))
	local a = love.audio.newSource(s) a:setVolume(.4) a:setPitch(1.5) a:setLooping(true)
	say('source', a:getVolume(), a:getPitch(), a:isLooping(), a:getDuration(), a:getDuration 'samples', a:getChannelCount(), a:getType(), a:isPlaying(), a:tell())
	a:seek(.01) say('seek', a:tell(), a:tell 'samples') try('stereo position', a.setPosition, a, 1, 2, 3)
	local eight = love.sound.newSoundData(10, 8000, 8, 1) eight:setSample(0, .5) say('eight', eight:getSample(0), eight:getSample(1))
	say('listener', love.audio.getVolume(), love.audio.getPosition()) say('orientation', love.audio.getOrientation()) say('model', love.audio.getDistanceModel(), love.audio.getDopplerScale())
end
function tests.graphics()
	say('font', g.newFont(14):getHeight(), g.newFont(14):getAscent(), g.newFont(14):getDescent(), g.newFont(14):getBaseline(), g.newFont(14):getLineHeight())
	local f = g.newFont(14)
	say('width', f:getWidth 'Hello AVA To', f:getWidth 'two\nlines here', f:hasGlyphs('a', 'é'), f:hasGlyphs '漢', f:getKerning('A', 'V'))
	say('wrap', f:getWrap('The quick brown fox jumps over the lazy dog, twice.\nAnd rests.', 90))
	local t = g.newText(f, 'some text') t:add({ { 1, 0, 0 }, 'red', { 0, 1, 0 }, ' green' }, 5, 20) t:addf('wrapped to the right side', 60, 'right', 0, 40)
	say('text', t:getDimensions()) say('text 1', t:getDimensions(1)) say('text 3', t:getWidth(3), t:getHeight(3))
	local img = g.newImage(love.image.newImageData(10, 6)) say('image', img:getDimensions()) say('filter', img:getFilter()) say('wrap', img:getWrap()) say('image format', img:getFormat(), img:getTextureType(), img:getMipmapCount(), img:isReadable())
	local q = g.newQuad(1, 2, 3, 4, 10, 6) say('quad', q:getViewport()) say('quad size', q:getTextureDimensions())
	local m = g.newMesh({ { 'VertexPosition', 'float', 2 }, { 'Glow', 'byte', 4 } }, 3, 'triangles') m:setVertex(1, 5, 6, .2, .4, .6, 1) m:setVertexAttribute(2, 1, 8, 9) m:setVertexMap(1, 3, 2) m:setDrawRange(1, 2)
	say('mesh', m:getVertex(1)) say('mesh 2', m:getVertexAttribute(2, 1)) say('mesh map', m:getVertexMap()) say('mesh rest', m:getVertexCount(), m:getDrawMode(), m:getVertexFormat()) say('range', m:getDrawRange())
	local b = g.newSpriteBatch(img, 20) b:setColor(1, .5, 0) say('batch', b:add(1, 2), b:add(q, 3, 4), b:getCount(), b:getBufferSize()) say('batch color', b:getColor())
	g.push 'all' g.setColor(.1, .2, .3, .4) g.setLineWidth(3) g.setLineStyle 'rough' g.setLineJoin 'bevel' g.setBlendMode('add', 'premultiplied') g.setScissor(1, 2, 30, 40) g.intersectScissor(5, 5, 100, 10) g.setPointSize(4) g.setColorMask(true, false, true, false) g.setDepthMode('less', true) g.setMeshCullMode 'back' g.setFrontFaceWinding 'cw' g.setWireframe(true) g.setStencilTest('greater', 2) g.setBackgroundColor(.5, .6, .7)
	say('state', { g.getColor() }, g.getLineWidth(), g.getLineStyle(), g.getLineJoin(), { g.getBlendMode() }, { g.getScissor() }, g.getPointSize(), { g.getColorMask() }, { g.getDepthMode() }, g.getMeshCullMode(), g.getFrontFaceWinding(), g.isWireframe(), { g.getStencilTest() }, { g.getBackgroundColor() }, g.getStackDepth())
	g.pop() say('popped', { g.getColor() }, { g.getBlendMode() }, g.getScissor())
	g.push() g.translate(5, 6) g.scale(2) g.rotate(.3) say('to screen', g.transformPoint(3, 4)) say('from screen', g.inverseTransformPoint(3, 4)) g.pop()
	try('pop too far', g.pop) try('bad blend', g.setBlendMode, 'nope') try('bad mode', g.rectangle, 'nope', 0, 0, 1, 1)
	local s = g.newShader 'extern number a; uniform vec3 list[4]; vec4 effect(vec4 c, Image t, vec2 u, vec2 p) { return c * a * list[2].x; }'
	say('uniforms', s:hasUniform 'a', s:hasUniform 'list', s:hasUniform 'nope') try('send', s.send, s, 'a', 1) try('send nothing', s.send, s, 'nope', 1) try('send wrong', s.send, s, 'a', 'x')
	try('bad shader', g.newShader, 'not a shader') say('validate', (g.validateShader(false, 'vec4 effect(vec4 c, Image t, vec2 u, vec2 p) { return c; }')))
	local c = g.newCanvas(20, 10, { format = 'rgba16f' }) say('canvas', c:getDimensions()) say('canvas format', c:getFormat(), c:getMSAA(), c:getMipmapMode())
end
--- The colours of a canvas after drawing on it, in a grid of 8 by 6.
local function drawn(name, fn)
	local c = g.newCanvas(256, 192)
	g.setCanvas { c, stencil = true } g.clear(0, 0, 0, 1) g.push 'all' fn() g.pop() g.setCanvas()
	local rows = {}
	c:newImageData():mapPixel(function(x, y, r, gr, b) local i = floor(y / 32) * 8 + floor(x / 32) rows[i + 1] = (rows[i + 1] or 0) + r + gr * 2 + b * 3 return r, gr, b, 1 end)
	for i, v in ipairs(rows) do rows[i] = floor(v / 20 + .5) end
	say('drawn ' .. name, table.concat(rows, ' '))
end
function tests.drawing()
	local a, b = love.image.newImageData(16, 16), love.image.newImageData(16, 16)
	a:mapPixel(function(x, y) return 1, x / 16, y / 16, 1 end) b:mapPixel(function(x, y) return x / 16, 0, 1, y / 16 end)
	local layers = g.newArrayImage { a, b }
	drawn('layers', function()
		g.drawLayer(layers, 2, 10, 10, 0, 4) g.setColor(1, .5, 1)
		local s = g.newSpriteBatch(layers, 10) s:addLayer(2, 100, 20, .3, 3) s:addLayer(1, 30, 100, 0, 4) s:addLayer(2, g.newQuad(0, 0, 8, 8, 16, 16), 160, 90, 0, 9) s:setLayer(1, 1, 120, 20, 0, 3) g.draw(s)
	end)
	drawn('attached', function()
		local s = g.newSpriteBatch(g.newImage(a), 4) s:add(10, 10, 0, 5) s:add(120, 60, .4, 6)
		local m = g.newMesh({ { 'Glow', 'float', 3 } }, 16, 'triangles') for i = 1, 16 do m:setVertex(i, i % 2, i / 16, 1) end
		s:attachAttribute('Glow', m)
		g.setShader(g.newShader('varying vec3 glow; vec4 effect(vec4 c, Image t, vec2 u, vec2 p) { return Texel(t, u) * vec4(glow, 1.0); }', 'attribute vec3 Glow; varying vec3 glow; vec4 position(mat4 m, vec4 v) { glow = Glow; return m * v; }'))
		g.draw(s, 5, 5)
	end)
	drawn('bmfont', function()
		local page = love.image.newImageData(32, 16) page:mapPixel(function(x, y) return x < 8 and 1 or 0, y / 16, 1, x % 8 < 6 and 1 or 0 end)
		love.filesystem.createDirectory 'fonts' page:encode('png', 'fonts/page.png')
		love.filesystem.write('fonts/x.fnt', 'info face="Some Font" size=16 unicode=1\ncommon lineHeight=18 base=13 scaleW=32 scaleH=16 pages=1\npage id=0 file="page.png"\nchars count=3\nchar id=65 x=0 y=0 width=8 height=16 xoffset=1 yoffset=2 xadvance=10 page=0\nchar id=66 x=8 y=0 width=8 height=12 xoffset=0 yoffset=4 xadvance=9 page=0\nchar id=32 x=0 y=0 width=0 height=0 xoffset=0 yoffset=0 xadvance=5 page=0\nkerning first=65 second=66 amount=-2\n')
		local f = g.newFont 'fonts/x.fnt' g.setFont(f) say('bmfont', f:getHeight(), f:getAscent(), f:getBaseline(), f:getWidth 'AB BA', f:getKerning('A', 'B'), f:hasGlyphs 'A', f:hasGlyphs 'C')
		g.print('ABAB\nBA', 10, 10, 0, 3) g.printf('AB BA AB', 100, 90, 50, 'right', 0, 2)
	end)
	drawn('stencil', function()
		g.stencil(function() g.circle('fill', 128, 96, 60) end, 'replace', 2) g.setStencilTest('equal', 2) g.setColor(1, .3, .2) g.rectangle('fill', 0, 0, 256, 192)
	end)
	drawn('blends', function()
		for i, m in ipairs { 'alpha', 'add', 'subtract', 'screen', 'replace' } do g.setBlendMode 'alpha' g.setColor(.5, .4, .3) g.rectangle('fill', i * 40 - 30, 20, 30, 60) g.setBlendMode(m) g.setColor(.8, .1, .6, .5) g.rectangle('fill', i * 40 - 40, 40, 34, 60) end
		for i, m in ipairs { 'multiply', 'lighten', 'darken' } do g.setBlendMode 'alpha' g.setColor(.5, .4, .3) g.rectangle('fill', i * 40 - 30, 120, 30, 60) g.setBlendMode(m, 'premultiplied') g.setColor(.8, .1, .6, .5) g.rectangle('fill', i * 40 - 40, 130, 34, 60) end
	end)
	drawn('shapes', function()
		g.setLineWidth(6) g.setLineJoin 'none' g.line(10, 10, 100, 60, 20, 90) g.setLineJoin 'bevel' g.setColor(0, 1, 0) g.polygon('line', 120, 20, 200, 30, 160, 90) g.setLineStyle 'rough' g.setColor(1, 0, 1) g.rectangle('line', 20, 110, 80, 60, 10, 20) g.arc('fill', 180, 140, 40, .5, 4) g.arc('line', 'open', 220, 60, 20, 0, 5) g.setPointSize(7) g.points(5, 5, 250, 180, 100, 100) g.polygon('fill', 110, 110, 130, 110, 140, 180)
	end)
	drawn('meshes', function()
		local m = g.newMesh({ { 0, 0, 0, 0, 1, 0, 0, 1 }, { 60, 0, 1, 0, 0, 1, 0, 1 }, { 60, 60, 1, 1, 0, 0, 1, 1 }, { 0, 60, 0, 1, 1, 1, 1, .5 } }, 'fan') g.draw(m, 10, 10) m:setTexture(g.newImage(a)) g.setColor(.5, 1, .5) g.draw(m, 100, 10, .3, 1.5) m:setDrawMode 'strip' g.setWireframe(false) g.draw(m, 20, 120) m:setVertexMap(1, 2, 3) m:setDrawMode 'triangles' g.draw(m, 180, 120)
		local many = g.newMesh({ { 'Offset', 'float', 2 } }, { { 0, 0 }, { 20, 5 }, { 40, 30 } }) m:attachAttribute('Offset', many, 'perinstance')
		g.setShader(g.newShader 'attribute vec2 Offset; vec4 position(mat4 t, vec4 v) { v.xy += Offset; return t * v; }') g.drawInstanced(m, 3, 90, 110, 0, .7)
	end)
	drawn('text', function()
		g.setFont(g.newFont(20)) g.print({ { 1, 0, 0 }, 'Red ', { 0, 1, 1 }, 'and cyan' }, 10, 10) g.printf('Justified text over some lines of words', 10, 50, 150, 'justify') g.printf('centre', 100, 150, 100, 'center', .2, 1.5, 1.2, 5, 5)
	end)
	drawn('depth of transforms', function()
		g.translate(128, 96) for i = 1, 30 do g.push() g.rotate(i * .2) g.shear(.1, 0) g.scale(1 + i / 30, 1) g.setColor(i / 30, 1 - i / 30, .5, .6) g.rectangle('fill', 20, 10, 30, 6) g.pop() end g.origin() g.setScissor(0, 0, 40, 40) g.clear(.2, .4, .6)
	end)
	drawn('repeat and mipmaps', function()
		local i = g.newImage(a, { mipmaps = true }) i:setWrap('repeat', 'mirroredrepeat') i:setFilter('nearest', 'nearest') g.draw(i, g.newQuad(-8, -8, 100, 100, 16, 16), 10, 10) g.draw(i, 150, 20, 0, .4) i:setFilter 'linear' g.draw(i, 150, 60, 0, 5, 3)
	end)
	drawn('canvases', function()
		local c, d = g.newCanvas(64, 64, { msaa = 4 }), g.newCanvas(64, 64)
		g.setCanvas(c) g.clear(0, 0, 0, 0) g.setColor(1, 1, 0) g.circle('fill', 32, 32, 25) g.setCanvas(d) g.clear(.1, 0, 0, 1) g.setColor(1, 1, 1) g.setBlendMode('alpha', 'premultiplied') g.draw(c) g.setCanvas() g.setBlendMode 'alpha'
		local n = c:newImageData() say('canvas pixel', n:getPixel(32, 32)) say('corner', n:getPixel(0, 0)) say('copied', d:newImageData():getPixel(32, 32)) say('edge', d:newImageData():getPixel(32, 7))
	end)
end
--- Particles land in the same places because the generator is the same.
function tests.particles()
	local img = g.newImage(love.image.newImageData(8, 8))
	for k, area in ipairs { 'none', 'uniform', 'normal', 'ellipse', 'borderellipse', 'borderrectangle' } do
		local p = g.newParticleSystem(img, 200)
		p:setParticleLifetime(.5, 2) p:setEmissionRate(100) p:setSpeed(10, 50) p:setSpread(2) p:setEmissionArea(area, 30, 20, .3, k % 2 == 0)
		p:setLinearAcceleration(-5, -5, 20, 30) p:setRadialAcceleration(1, 9) p:setTangentialAcceleration(-3, 8) p:setLinearDamping(.1, .5)
		p:setSizes(1, 2, .5) p:setSizeVariation(.5) p:setRotation(0, 3) p:setSpin(1, 4) p:setSpinVariation(.3) p:setColors(1, 0, 0, 1, 0, 1, 0, .5) p:setPosition(100, 80) p:setInsertMode(k % 3 == 0 and 'bottom' or 'top') p:setRelativeRotation(k == 4)
		for i = 1, 90 do p:moveTo(100 + i, 80) p:update(1 / 60) end
		p:emit(20)
		local c = g.newCanvas(256, 200)
		g.setCanvas(c) g.clear(0, 0, 0, 1) g.setBlendMode 'alpha' g.setColor(1, 1, 1) g.draw(p) g.setCanvas()
		local rows = {}
		c:newImageData():mapPixel(function(x, y, r, gr, b) local i = floor(y / 25) * 4 + floor(x / 64) rows[i + 1] = (rows[i + 1] or 0) + r + gr * 2 return r, gr, b, 1 end)
		for i, v in ipairs(rows) do rows[i] = floor(v / 40 + .5) end
		say('particles ' .. area, p:getCount(), rows)
	end
	local p = g.newParticleSystem(img, 10) p:setEmitterLifetime(1) p:setParticleLifetime(3) p:setEmissionRate(5) p:update(.5) say('some', p:getCount(), p:isActive(), p:isPaused(), p:isStopped()) p:update(.6) say('over', p:getCount(), p:isActive(), p:isStopped())
	p:setColors({ 1, 2, 3 }, { .1, .2, .3, .4 }) say('colors', p:getColors()) say('sizes', p:getSizes()) say('area', p:getEmissionArea()) say('offset', p:getOffset()) say('clone', p:clone():getBufferSize(), p:clone():getCount())
end
function tests.files()
	local fs = love.filesystem
	say('identity', fs.getIdentity(), fs.isFused(), fs.getRequirePath())
	say('write', fs.write('a/b.txt', 'x')) fs.createDirectory 'a/deep' say('write', fs.write('a/b.txt', 'one\ntwo\r\nthree')) say('append', fs.append('a/b.txt', '!')) say('read', fs.read 'a/b.txt') say('read some', fs.read('a/b.txt', 3))
	local info = fs.getInfo 'a/b.txt' info.modtime = nil say('info', info, fs.getInfo('a', 'directory') ~= nil, fs.getInfo('a', 'file'), fs.getInfo 'none')
	local l = fs.getDirectoryItems 'a' table.sort(l) say('items', l) for line in fs.lines 'a/b.txt' do say('line', line) end
	local f = fs.newFile 'a/c' say('open', f:open 'w', f:write 'hello world', f:tell(), f:close()) f:open 'r' f:seek(6) say('rest', f:read(), f:isEOF(), f:getSize(), f:getMode()) f:close() say('file', f:getFilename(), f:isOpen())
	say('remove', fs.remove 'a', fs.remove 'a/c', fs.remove 'a/b.txt', fs.remove 'a/deep', fs.remove 'a') say('missing', fs.read 'none') try('load', fs.load, 'none.lua')
	local d = fs.newFileData('body', 'dir/name.ext') say('file data', d:getString(), d:getFilename(), d:getExtension())
end
function tests.threads()
	local c, d = love.thread.getChannel 'to', love.thread.getChannel 'from'
	local t = love.thread.newThread [[
		local a, b = ...
		local to, from = love.thread.getChannel 'to', love.thread.getChannel 'from'
		from:push { a, b, { deep = true } }
		while true do local v = to:demand() if v == 'stop' then break end from:push(v * 2) end
		from:push(require 'love.data' and love.data.newByteData 'shared')
	]]
	t:start(1, 'two') say('table', d:demand())
	for i = 1, 5 do c:push(i) end c:push 'stop' for i = 1, 5 do say('doubled', d:demand(5)) end say('bytes', d:demand(5):getString()) t:wait() say('done', t:isRunning(), t:getError())
	local bad = love.thread.newThread 'error "oh no"\n' bad:start() bad:wait() say('error', bad:getError() ~= nil)
	local q = love.thread.newChannel() q:push(1) q:push(2) say('channel', q:getCount(), q:peek(), q:pop(), q:pop(), q:pop(), q:demand(.01)) say('perform', q:performAtomic(function(x, n) x:push(n) return x:getCount() end, 5))
end
function tests.rest()
	say('version', love.getVersion()) say('os', love.system.getOS(), love.system.getProcessorCount() > 0) say('window', love.window.getMode()) say('title', love.window.getTitle(), love.window.isOpen(), love.window.toPixels(3))
	say('keys', love.keyboard.getScancodeFromKey 'a', love.keyboard.getKeyFromScancode 'space', love.keyboard.isDown('a', 'b'), love.keyboard.hasKeyRepeat(), love.keyboard.hasTextInput()) try('bad key', love.keyboard.isDown, 'nope')
	say('mouse', love.mouse.isVisible(), love.mouse.isGrabbed(), love.mouse.getRelativeMode(), love.mouse.isDown(1), love.mouse.isCursorSupported()) say('sticks', love.joystick.getJoystickCount(), love.touch.getTouches())
	love.event.push('hello', 1, 'x', { 3 }) for n, a, b, c in love.event.poll() do if n == 'hello' then say('event', n, a, b, c) end end
end
for _, m in ipairs { 'physics', 'font', 'packed', 'video', 'space', 'numbers' } do require(m)(tests, say, try, drawn) end

function love.load(args)
	love.errorhandler = function(m) print(debug.traceback(m)) return function() return 1 end end
	local all = { 'api', 'math', 'data', 'image', 'sound', 'graphics', 'drawing', 'particles', 'files', 'threads', 'rest', 'physics_api', 'physics_run', 'font', 'packed', 'pictures', 'gamma', 'video', 'space', 'curves', 'polygons', 'packing', 'messages' }
	for _, name in ipairs(#args > 0 and args or all) do
		out = {}
		local ok, err = xpcall(tests[name], debug.traceback)
		for _, l in ipairs(out) do print(name .. ': ' .. l) end
		if not ok then print(name .. ': BROKE ' .. err) end
	end
	love.event.quit()
end
