-- Transforms that are not flat: numbers, and pictures of a mesh under them.
return function(tests, say)
	tests.space = function()
	local function row(t) local o = { t:getMatrix() } for i, v in ipairs(o) do o[i] = ('%.4f'):format(v + 0) end return table.concat(o, ' ') end
	local near = { 1, .1, .2, 10, .05, 1, .3, 20, .1, .2, 1, 0, .001, .002, 0, 1 }
	local t = love.math.newTransform():setMatrix(unpack(near))
	say('row', row(t), t:isAffine2DTransform())
	say('column', row(love.math.newTransform():setMatrix('column', near)))
	say('nested', row(love.math.newTransform():setMatrix('row', { { 1, 2, 3, 4 }, { 5, 6, 7, 8 }, { 9, 1, 2, 3 }, { 4, 5, 6, 7 } })))
	say('clone', row(t:clone():translate(3, 4):rotate(.3):scale(2, 3):shear(.1, .2)))
	say('apply', row(t * love.math.newTransform(5, 6, .2)), row(love.math.newTransform(5, 6, .2) * t))
	say('inverse', row(t:inverse()), row(t:inverse() * t))
	say('flat again', (t:inverse() * t):isAffine2DTransform(), t:clone():reset():isAffine2DTransform())
	say('wrong', pcall(t.setMatrix, t, 'diagonal', near))
	local g = love.graphics
	local c = g.newCanvas(200, 150)
	local mesh = g.newMesh({ { 0, 0, 0, 0, 1, 0, 0, 1 }, { 80, 0, 1, 0, 0, 1, 0, 1 }, { 80, 60, 1, 1, 0, 0, 1, 1 }, { 0, 60, 0, 1, 1, 1, 1, 1 } }, 'fan', 'static')
	local function hash(name) g.setCanvas() say(name, love.data.encode('string', 'hex', love.data.hash('md5', c:newImageData()))) end
	g.setCanvas(c) g.clear() g.push() g.replaceTransform(t) g.draw(mesh) g.pop() g.draw(mesh, 150, 100, 0, .5) hash 'mesh'
	g.setCanvas(c) g.clear() g.push() g.translate(20, 5) g.applyTransform(t) g.rotate(.2) g.draw(mesh, 5, 5, .1) g.origin() g.draw(mesh, 150, 100, 0, .5) g.pop() hash 'mesh, later turned'
	g.setCanvas(c) g.clear() g.draw(mesh, t) g.draw(mesh, 150, 100, 0, .5) hash 'mesh with a transform'
end
end
