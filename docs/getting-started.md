# Get started

In this guide you build b2d, start an example and make a small game.

## 1. Build b2d

You need:

- Linux
- an x86-64 processor with AVX2 (most processors since 2015)
- a graphics driver with OpenGL 4.5

Install the tools. On Arch Linux:

```sh
sudo pacman -S --needed git make clang lld luajit sdl3 freetype2 libvorbis libtheora mpg123 libglvnd
```

Install the compiler, version 0.0.22, from [blood-lang.org](https://blood-lang.org).

Get b2d and build it:

```sh
git clone https://github.com/bjarneo/b2d
cd b2d
./build.sh
```

The result is one program, `build/b2d`. To start it from any folder, link it to a folder in your `PATH`:

```sh
mkdir -p ~/.local/bin
ln -s "$PWD/build/b2d" ~/.local/bin/b2d
```

## 2. Start an example

```sh
b2d examples/orbs
```

Hold a mouse button to pull the orbs. Close the window to stop.

## 3. Make a game

You control a paddle and keep a ball in the air. Make a folder `mygame` with a file `main.lua`:

```lua
local paddle = { x = 340, y = 560, width = 120, height = 16, speed = 500 }
local ball = { x = 400, y = 200, vx = 180, vy = 240, radius = 10 }
local score = 0

function love.update(dt)
	-- Move the paddle.
	if love.keyboard.isDown 'left' then paddle.x = paddle.x - paddle.speed * dt end
	if love.keyboard.isDown 'right' then paddle.x = paddle.x + paddle.speed * dt end
	paddle.x = math.max(0, math.min(800 - paddle.width, paddle.x))

	-- Move the ball.
	ball.x = ball.x + ball.vx * dt
	ball.y = ball.y + ball.vy * dt

	-- Turn the ball at the walls.
	if ball.x < ball.radius then ball.vx = math.abs(ball.vx) end
	if ball.x > 800 - ball.radius then ball.vx = -math.abs(ball.vx) end
	if ball.y < ball.radius then ball.vy = math.abs(ball.vy) end

	-- Turn the ball at the paddle.
	local over = ball.x > paddle.x and ball.x < paddle.x + paddle.width
	if over and ball.vy > 0 and ball.y > paddle.y - ball.radius and ball.y < paddle.y + paddle.height then
		ball.vy = -ball.vy * 1.05
		score = score + 1
	end

	-- Start again if the ball is lost.
	if ball.y > 620 then
		ball.x, ball.y, ball.vx, ball.vy = 400, 200, 180, 240
		score = 0
	end
end

function love.draw()
	love.graphics.setColor(1, 0.3, 0.36)
	love.graphics.circle('fill', ball.x, ball.y, ball.radius)
	love.graphics.setColor(1, 1, 1)
	love.graphics.rectangle('fill', paddle.x, paddle.y, paddle.width, paddle.height)
	love.graphics.print('Score: ' .. score, 12, 12)
end

function love.keypressed(key)
	if key == 'escape' then love.event.quit() end
end
```

Start it:

```sh
b2d mygame
```

## 4. Share it

```sh
b2d --pack mygame
```

This makes `mygame.b2d`. Another person with b2d can start it with `b2d mygame.b2d`.

## How it works

- `love.update` runs one time for each frame. It changes the state of the game.
- `dt` is the time since the last frame, in seconds. Multiply each speed by `dt`. Then the game has the same speed on every computer.
- `love.draw` runs after `love.update`. It draws the state and does not change it.
- `love.keypressed` runs one time when a key goes down.

## Next

- [The game loop](game-loop.md)
- [Graphics](graphics.md)
