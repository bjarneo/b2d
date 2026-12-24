function love.errorhandler(m) io.stderr:write(debug.traceback(m), '\n') os.exit(1) end
local g, n = love.graphics, tonumber(arg[2])
local img = g.newImage(love.image.newImageData(4, 4))
local mesh = g.newMesh({ { 0, 0 }, { 40, 0 }, { 40, 40 }, { 0, 40 } }, 'fan', 'stream')
function love.run() return function()
	local first
	for page = 1, 24 do
		local c = g.newCanvas(300, 200)
		g.setCanvas(c) g.clear(0, 0, 0, 1)
		for i = 1, n do
			g.setColor(1, 1, 0) g.rectangle('fill', i % 300, i % 200, 9, 9)
			if i % 997 == 3 then
				mesh:setVertex(1, { page % 3 * 0, 0 })
				g.setColor(0, 0, 1) g.draw(mesh, 250, 10)
				g.setColor(0, 1, 1) g.rectangle('fill', 10, 150, 20, 20)
			end
		end
		g.setColor(1, 1, 1) g.setCanvas()
		local s = love.data.hash('md5', c:newImageData():getString())
		first = first or s
		if s ~= first then print('ring ' .. n .. ': picture ' .. page .. ' differs') os.exit(1) end
		c:release()
		if page % 5 == 0 then g.present() end
	end
	print('ring ' .. n .. ': the same 24 times')
	return 0
end end
