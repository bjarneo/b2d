-- CPU time of many kinds of work, in ns for each call: the best of several rounds.
-- Runs in b2d and in LÖVE. Arguments: names of tests (or parts of names) to run.
function love.errorhandler(m) io.stderr:write(debug.traceback(m), '\n') os.exit(1) end
local g, now, random = love.graphics, love.timer.getTime, love.math.random
local sin, floor = math.sin, math.floor
local tests, order = {}, {}
local function test(name, n, fn, every) tests[name], order[#order + 1] = { n, fn, every }, name end

local d8 = love.image.newImageData(8, 8) d8:mapPixel(function(x, y) return x / 8, y / 8, 1, 1 end)
local img, imgs = g.newImage(d8), {} for i = 1, 12 do imgs[i] = g.newImage(d8) end
local quads = {} for i = 0, 15 do quads[i] = g.newQuad(i % 4 * 2, floor(i / 4) * 2, 2, 2, 8, 8) end
test('draw', 20000, function(n) for i = 1, n do g.draw(img, i % 1200, i % 700) end end)
test('draw quad', 20000, function(n) for i = 1, n do g.draw(img, quads[i % 16], i % 1200, i % 700) end end)
test('draw turned', 20000, function(n) for i = 1, n do g.draw(img, i % 1200, i % 700, i, 0.5, 0.5, 32, 32) end end)
test('draw transform', 10000, function(n) local t = love.math.newTransform() for i = 1, n do t:setTransformation(i % 1200, i % 700, 0.1) g.draw(img, t) end end)
test('color+draw', 20000, function(n) for i = 1, n do g.setColor(1, i % 2, 1, 1) g.draw(img, i % 1200, i % 700) end g.setColor(1, 1, 1) end)
test('12 textures', 6000, function(n) for i = 1, n do g.draw(imgs[i % 12 + 1], i % 1200, i % 700) end end)
test('push/pop', 20000, function(n) for i = 1, n do g.push() g.translate(i % 1200, 5) g.rotate(0.1) g.draw(img, 0, 0) g.pop() end end)
test('push all', 10000, function(n) for i = 1, n do g.push 'all' g.setColor(1, 0, 0) g.draw(img, i % 1200, 0) g.pop() end end)
test('rect fill', 20000, function(n) for i = 1, n do g.rectangle('fill', i % 1200, i % 700, 5, 5) end end)
test('rect line', 20000, function(n) for i = 1, n do g.rectangle('line', i % 1200, i % 700, 5, 5) end end)
test('rect round', 4000, function(n) for i = 1, n do g.rectangle('fill', i % 1200, i % 700, 50, 30, 6, 6) end end)
test('circle fill', 8000, function(n) for i = 1, n do g.circle('fill', i % 1200, i % 700, 8) end end)
test('circle line', 4000, function(n) for i = 1, n do g.circle('line', i % 1200, i % 700, 8) end end)
test('ellipse', 4000, function(n) for i = 1, n do g.ellipse('fill', i % 1200, i % 700, 20, 10) end end)
test('arc', 4000, function(n) for i = 1, n do g.arc('fill', i % 1200, i % 700, 20, 0, 2) end end)
test('polygon', 10000, function(n) for i = 1, n do local x, y = i % 1200, i % 700 g.polygon('fill', x, y, x + 9, y, x + 12, y + 8, x + 5, y + 14, x - 3, y + 8) end end)
test('line 2', 20000, function(n) for i = 1, n do g.line(i % 1200, i % 700, 600, 300) end end)
local path = {} for i = 1, 200 do path[i * 2 - 1], path[i * 2] = i * 6, 300 + 50 * sin(i / 9) end
test('line 200', 400, function(n) for i = 1, n do g.line(path) end end)
test('points', 10000, function(n) for i = 1, n do g.points(i % 1200, i % 700) end end)
local many = {} for i = 1, 1000 do many[i] = { i, i % 700, 1, i % 2, 0, 1 } end
test('points 1000', 200, function(n) for i = 1, n do g.points(many) end end)
test('print', 4000, function(n) for i = 1, n do g.print('Score: 12345', i % 1200, i % 700) end end)
test('print new', 4000, function(n) for i = 1, n do g.print(i, i % 1200, i % 700) end end)
test('print colors', 2000, function(n) local t = { { 1, 0, 0 }, 'Red ', { 0, 1, 0 }, 'green' } for i = 1, n do g.print(t, i % 1200, i % 700) end end)
local words = 'The quick brown fox jumps over the lazy dog, and then it goes home to sleep for a while.'
test('printf', 1000, function(n) for i = 1, n do g.printf(words, i % 600, i % 600, 200, 'center') end end)
local font = g.getFont()
test('font width', 10000, function(n) for i = 1, n do font:getWidth 'Score: 12345' end end)
test('font wrap', 1000, function(n) for i = 1, n do font:getWrap(words, 200) end end)
local text = g.newText(font, words)
test('text draw', 3000, function(n) for i = 1, n do g.draw(text, i % 600, i % 700) end end)
test('text set', 1000, function(n) for i = 1, n do text:set(words) end end)
local fan = g.newMesh({ { 0, 0 }, { 10, 0 }, { 10, 10 }, { 0, 10 } }, 'fan', 'static')
test('mesh small', 4000, function(n) for i = 1, n do g.draw(fan, i % 1200, i % 700) end end)
local grid = {} for i = 1, 3000 do grid[i] = { i % 1200, i % 700, 0, 0, 1, 1, 1, 1 } end
local big = g.newMesh(grid, 'triangles', 'dynamic')
test('mesh 3000', 500, function(n) for i = 1, n do g.draw(big, i % 9, 0) end end)
test('mesh vertex', 20000, function(n) for i = 1, n do big:setVertex(i % 3000 + 1, i % 1200, 5, 0, 0, 1, 1, 1, 1) end end)
test('mesh vertices', 100, function(n) for i = 1, n do big:setVertices(grid) end end)
local batch = g.newSpriteBatch(img, 10000, 'stream')
for i = 1, 10000 do batch:add(quads[i % 16], i % 1200, i % 700, 0, 2, 2) end
test('batch add', 10000, function(n) batch:clear() for i = 1, n do batch:add(quads[i % 16], i % 1200, i % 700, 0, 2, 2) end end)
test('batch set', 10000, function(n) for i = 1, n do batch:set(i, quads[i % 16], i % 1200, i % 700, 0, 2, 2) end end)
test('batch draw', 200, function(n) for i = 1, n do g.draw(batch, i, 0) end end)
local ps = g.newParticleSystem(img, 5000) ps:setParticleLifetime(1000) ps:setSpeed(5, 50) ps:setSpread(6) ps:setSizes(1, 2) ps:setColors(1, 1, 1, 1, 1, 0, 0, 0) ps:setLinearAcceleration(-5, -5, 5, 5) ps:setSpin(1, 2) ps:emit(5000)
test('particles 5000', 10, function(n) for i = 1, n do ps:update(1 / 60) end end)
test('particles draw', 20, function(n) for i = 1, n do g.draw(ps, 600, 300) end end)
local shader = g.newShader 'extern number k; extern vec4 c4; vec4 effect(vec4 c, Image t, vec2 u, vec2 p) { return Texel(t, u) * c * k * c4; }'
shader:send('c4', { 1, 1, 1, 1 })
test('send', 10000, function(n) for i = 1, n do shader:send('k', i % 7 / 7) end end)
test('send vec4', 10000, function(n) local v = { 1, 1, 1, 1 } for i = 1, n do v[1] = i % 2 shader:send('c4', v) end end)
test('send+draw', 3000, function(n) g.setShader(shader) for i = 1, n do shader:send('k', i % 7 / 7) g.draw(img, 0, 0) end g.setShader() end)
test('setShader', 3000, function(n) for i = 1, n do g.setShader(shader) g.draw(img, 0, 0) g.setShader() g.draw(img, 0, 0) end end)
test('blend modes', 3000, function(n) for i = 1, n do g.setBlendMode(i % 2 == 0 and 'add' or 'alpha') g.draw(img, 0, 0) end g.setBlendMode 'alpha' end)
test('scissor', 3000, function(n) for i = 1, n do g.setScissor(i % 100, 0, 200, 200) g.draw(img, 0, 0) end g.setScissor() end)
local canvas = g.newCanvas(256, 256)
test('canvas', 500, function(n) for i = 1, n do g.setCanvas(canvas) g.draw(img, 0, 0) g.setCanvas() g.draw(canvas, i, 0) end end)
test('stencil', 500, function(n) local f = function() g.rectangle('fill', 0, 0, 50, 50) end for i = 1, n do g.stencil(f) g.setStencilTest('greater', 0) g.draw(img, 0, 0) g.setStencilTest() end end)
test('present', 1, function() end)
-- Data
local big_id = love.image.newImageData(256, 256)
test('getPixel', 65536, function() local s = 0 for y = 0, 255 do for x = 0, 255 do s = s + big_id:getPixel(x, y) end end return s end)
test('setPixel', 65536, function() for y = 0, 255 do for x = 0, 255 do big_id:setPixel(x, y, 1, 0, 0, 1) end end end)
test('mapPixel', 65536, function() big_id:mapPixel(function(x, y, r, gr, b, a) return r, 1 - gr, b, a end) end)
test('paste', 100, function(n) for i = 1, n do big_id:paste(d8, i, i, 0, 0, 8, 8) end end)
test('new ImageData', 200, function(n) for i = 1, n do love.image.newImageData(64, 64) end end, true)
test('replacePixels', 50, function(n) local t = TEX or g.newImage(big_id) TEX = t for i = 1, n do t:replacePixels(big_id) end end)
local png = big_id:encode 'png'
test('png encode', 1, function() big_id:encode 'png' end)
test('png decode', 1, function() love.image.newImageData(png) end)
local str = words:rep(500)
local lz, zl = love.data.compress('string', 'lz4', str), love.data.compress('string', 'zlib', str)
test('lz4 pack', 5, function(n) for i = 1, n do love.data.compress('string', 'lz4', str) end end)
test('lz4 unpack', 20, function(n) for i = 1, n do love.data.decompress('string', 'lz4', lz) end end)
test('zlib pack', 1, function() love.data.compress('string', 'zlib', str) end)
test('zlib unpack', 5, function(n) for i = 1, n do love.data.decompress('string', 'zlib', zl) end end)
for _, h in ipairs { 'md5', 'sha1', 'sha256', 'sha512' } do test(h, 3, function(n) for i = 1, n do love.data.hash(h, str) end end) end
test('base64', 5, function(n) for i = 1, n do love.data.encode('string', 'base64', str) end end)
test('hex', 5, function(n) for i = 1, n do love.data.encode('string', 'hex', str) end end)
test('data.pack', 5000, function(n) for i = 1, n do love.data.pack('string', '<I4d', i, 0.5) end end)
local sd = love.sound.newSoundData(44100, 44100, 16, 1)
test('setSample', 44100, function(n) for i = 0, n - 1 do sd:setSample(i, 0.5) end end)
test('getSample', 44100, function(n) local s = 0 for i = 0, n - 1 do s = s + sd:getSample(i) end return s end)
-- Maths
test('random', 50000, function(n) local s = 0 for i = 1, n do s = s + random() end return s end)
test('random int', 50000, function(n) local s = 0 for i = 1, n do s = s + random(1, 6) end return s end)
test('randomNormal', 20000, function(n) local s = 0 for i = 1, n do s = s + love.math.randomNormal() end return s end)
test('noise 1', 50000, function(n) local s = 0 for i = 1, n do s = s + love.math.noise(i * 0.1) end return s end)
test('noise 2', 50000, function(n) local s = 0 for i = 1, n do s = s + love.math.noise(i * 0.1, 5) end return s end)
test('noise 3', 30000, function(n) local s = 0 for i = 1, n do s = s + love.math.noise(i * 0.1, 5, 2) end return s end)
test('noise 4', 30000, function(n) local s = 0 for i = 1, n do s = s + love.math.noise(i * 0.1, 5, 2, 1) end return s end)
test('transform', 20000, function(n) local t, s = love.math.newTransform(3, 4, 1), 0 for i = 1, n do t:translate(0.01, 0) s = s + t:transformPoint(i, 5) end return s end)
local star = {} for i = 0, 39 do local r = i % 2 == 0 and 100 or 50 star[i * 2 + 1], star[i * 2 + 2] = r * sin(i * math.pi / 20), r * math.cos(i * math.pi / 20) end
test('triangulate 40', 50, function(n) for i = 1, n do love.math.triangulate(star) end end)
local curve = love.math.newBezierCurve(0, 0, 50, 100, 100, -50, 200, 30)
test('curve render', 100, function(n) for i = 1, n do curve:render() end end)
test('curve point', 10000, function(n) for i = 1, n do curve:evaluate(0.3) end end)
-- System
test('getTime', 50000, function(n) for i = 1, n do now() end end)
test('isDown', 20000, function(n) for i = 1, n do love.keyboard.isDown('left', 'a') end end)
test('mouse pos', 20000, function(n) for i = 1, n do love.mouse.getPosition() end end)
test('fs info', 500, function(n) for i = 1, n do love.filesystem.getInfo 'main.lua' end end)
test('fs read', 200, function(n) for i = 1, n do love.filesystem.read 'main.lua' end end)
local ch = love.thread.newChannel()
test('channel', 5000, function(n) for i = 1, n do ch:push(i) ch:pop() end end)
test('channel table', 2000, function(n) local t = { a = 1, b = 'two', 3, 4 } for i = 1, n do ch:push(t) ch:pop() end end)
test('event', 5000, function(n) for i = 1, n do love.event.push('x', i) end for _ in love.event.poll() do end end)
-- Sound
local tone = love.sound.newSoundData(4410, 44100, 16, 1)
local src = love.audio.newSource(tone)
test('new source', 500, function(n) for i = 1, n do love.audio.newSource(tone) end end, true)
test('source set', 10000, function(n) for i = 1, n do src:setVolume(0.5) src:setPitch(1.1) src:setPosition(i % 5, 0, 0) end end)
test('play/stop', 500, function(n) for i = 1, n do src:play() src:stop() end end)
-- Physics
local world, bodies
local function pile()
	if world then return end
	world = love.physics.newWorld(0, 500) bodies = {}
	local ground = love.physics.newBody(world, 0, 600) love.physics.newFixture(ground, love.physics.newRectangleShape(4000, 20))
	for i = 1, 600 do local b = love.physics.newBody(world, i % 30 * 22 - 300, 580 - floor(i / 30) * 22, 'dynamic') b:setSleepingAllowed(false)
		love.physics.newFixture(b, i % 2 == 0 and love.physics.newRectangleShape(20, 20) or love.physics.newCircleShape(10)) bodies[i] = b end
	for i = 1, 120 do world:update(1 / 60) end
end
test('physics pile', 3, function(n) pile() for i = 1, n do world:update(1 / 60) end end)
test('body get', 6000, function(n) pile() local s = 0 for k = 1, n / 600 do for i = 1, 600 do local x, y = bodies[i]:getPosition() s = s + x + y + bodies[i]:getAngle() end end return s end)
test('ray cast', 1000, function(n) pile() local f = function(_, x, y, nx, ny, k) return k end for i = 1, n do world:rayCast(-300, 100 + i % 400, 400, 500, f) end end)
test('new body', 500, function(n) local w = love.physics.newWorld() local s = love.physics.newCircleShape(5) for i = 1, n do love.physics.newFixture(love.physics.newBody(w, i, i, 'dynamic'), s) end w:destroy() end, true)
-- Lua objects
test('new Quad', 5000, function(n) for i = 1, n do g.newQuad(0, 0, 8, 8, 64, 64) end end, true)
test('new Image', 50, function(n) for i = 1, n do g.newImage(d8):release() end end, true)

local list, k = {}, 1
function love.load(args)
	for _, n in ipairs(order) do
		local want = #args == 0
		for _, a in ipairs(args) do want = want or n:find(a, 1, true) end
		if want then list[#list + 1] = n end
	end
end
local ROUNDS = tonumber(os.getenv 'ROUNDS' or 25)
function love.run()
	love.load(love.arg.parseGameArguments(arg))
	io.stdout:setvbuf 'line'
	return function()
		if k > #list then return 0 end
		local t, best = tests[list[k]], math.huge
		collectgarbage()
		-- Things that make garbage are timed with the cost of collecting it.
		collectgarbage(t[3] and 'restart' or 'stop')
		local from = now()
		for round = 1, os.getenv 'BENCH_S' and 1e6 or ROUNDS * 4 do
			love.event.pump() g.origin() g.clear(0, 0, 0)
			local a = now()
			t[2](t[1])
			if t[3] then collectgarbage() end
			g.present()
			local ns = (now() - a) / t[1] * 1e9
			if round > 5 and ns < best then best = ns end
			if round >= 8 and now() - from > (tonumber(os.getenv 'BENCH_S') or 0.35) then break end
			if not t[3] and collectgarbage 'count' > 400000 then collectgarbage() collectgarbage 'stop' end
		end
		collectgarbage 'restart'
		print(('%-16s %12.1f'):format(list[k], best))
		k = k + 1
	end
end
