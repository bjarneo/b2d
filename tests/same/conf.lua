function love.conf(c)
	c.identity = 'b2d-same'
	c.window.width, c.window.height, c.window.vsync = 640, 480, 0
	-- A second run compares everything in gamma-correct mode.
	c.gammacorrect = os.getenv 'GAMMA' ~= nil
end
