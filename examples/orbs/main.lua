-- 20,000 orbs in one drawing call. Hold a mouse button to pull them.
local g = love.graphics
local COUNT = 20000
local orbs, batch = {}, nil

function love.load()
	-- Make a soft round picture instead of loading one from a file.
	local data = love.image.newImageData(32, 32)
	data:mapPixel(function(x, y)
		local far = math.sqrt((x - 15.5) ^ 2 + (y - 15.5) ^ 2) / 15.5
		return 1, 1, 1, math.max(0, 1 - far) ^ 2
	end)
	batch = g.newSpriteBatch(g.newImage(data), COUNT, 'stream')
	for i = 1, COUNT do
		local turn, far = love.math.random() * math.pi * 2, 60 + 280 * love.math.random() ^ 0.6
		orbs[i] = {
			x = 640 + math.cos(turn) * far * 1.6, y = 360 + math.sin(turn) * far,
			vx = -math.sin(turn) * 90, vy = math.cos(turn) * 90,
			red = 1, green = 0.25 + 0.6 * love.math.random(), blue = 0.35 + 0.3 * love.math.random(),
			size = 0.15 + 0.5 * love.math.random() ^ 3,
		}
	end
end

function love.update(dt)
	dt = math.min(dt, 1 / 30)
	local x, y, pull = 640, 360, 14000
	if love.mouse.isDown(1, 2) then x, y = love.mouse.getPosition() pull = 60000 end
	batch:clear()
	for i = 1, COUNT do
		local o = orbs[i]
		local dx, dy = x - o.x, y - o.y
		local far = math.sqrt(dx * dx + dy * dy) + 40
		local force = pull / (far * far) * dt * 8
		o.vx, o.vy = o.vx + dx / far * force * 10, o.vy + dy / far * force * 10
		o.x, o.y = o.x + o.vx * dt, o.y + o.vy * dt
		batch:setColor(o.red, o.green, o.blue, 0.55)
		batch:add(o.x, o.y, 0, o.size, o.size, 16, 16)
	end
end

function love.draw()
	g.clear(0.05, 0.04, 0.08)
	g.setBlendMode 'add'
	g.setColor(1, 1, 1)
	g.draw(batch)
	g.setBlendMode 'alpha'
	g.print(('%d orbs   %d FPS'):format(COUNT, love.timer.getFPS()), 16, 16)
end
