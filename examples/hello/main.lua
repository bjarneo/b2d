-- Move the ball with the arrow keys.
local ball = { x = 400, y = 300, speed = 300 }

function love.update(dt)
	if love.keyboard.isDown 'right' then ball.x = ball.x + ball.speed * dt end
	if love.keyboard.isDown 'left' then ball.x = ball.x - ball.speed * dt end
	if love.keyboard.isDown 'down' then ball.y = ball.y + ball.speed * dt end
	if love.keyboard.isDown 'up' then ball.y = ball.y - ball.speed * dt end
end

function love.draw()
	love.graphics.setColor(1, 0.3, 0.36)
	love.graphics.circle('fill', ball.x, ball.y, 24)
	love.graphics.setColor(1, 1, 1)
	love.graphics.print('Hello! Use the arrow keys.', 12, 12)
end
