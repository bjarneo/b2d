# Graphics

The point `0, 0` is at the top left. `x` increases to the right and `y` increases down. Distances are in pixels.
Colours have values from 0 to 1.

Load images, fonts and sounds one time, in `love.load` or at the top of a file. Do not load them in `love.draw`.

## Images

```lua
local hero

function love.load()
	hero = love.graphics.newImage 'hero.png'
end

function love.draw()
	-- image, x, y, angle, scale x, scale y, origin x, origin y
	love.graphics.draw(hero, 100, 80)
	love.graphics.draw(hero, 300, 80, math.rad(45), 2, 2, hero:getWidth() / 2, hero:getHeight() / 2)
end
```

The origin is the point that the image turns around.

For pixel art, turn off smooth scaling before you load images:

```lua
love.graphics.setDefaultFilter('nearest', 'nearest')
```

## Parts of an image

Put many small pictures in one large image. A quad selects a part of it:

```lua
local sheet = love.graphics.newImage 'walk.png'
local frames = {}
for i = 0, 7 do
	frames[i + 1] = love.graphics.newQuad(i * 32, 0, 32, 32, sheet:getDimensions())
end

function love.draw()
	local frame = math.floor(love.timer.getTime() * 12) % #frames + 1
	love.graphics.draw(sheet, frames[frame], 100, 100)
end
```

## Colour and shapes

The colour applies to everything that you draw after it. Set it back to white before you draw an image.

```lua
love.graphics.setColor(1, 0.3, 0.36)
love.graphics.rectangle('fill', 20, 20, 200, 80, 12)      -- 12: round corners
love.graphics.circle('line', 300, 60, 40)
love.graphics.setLineWidth(3)
love.graphics.line(20, 140, 120, 180, 220, 140)
love.graphics.setColor(1, 1, 1)
```

## Text

```lua
local font = love.graphics.newFont(24)

function love.draw()
	love.graphics.setFont(font)
	love.graphics.print('Ready', 20, 20)
	love.graphics.printf('In the centre of the window', 0, 280, love.graphics.getWidth(), 'center')
	love.graphics.print({ { 1, 0, 0 }, 'red ', { 1, 1, 1 }, 'and white' }, 20, 60)
end
```

`love.graphics.newFont('name.ttf', 24)` loads a font from the game's folder.

## Camera

Move the world, not each object. `push` keeps the current position and `pop` returns to it.

```lua
function love.draw()
	love.graphics.push()
	love.graphics.translate(400 - hero.x, 300 - hero.y)
	drawWorld()
	love.graphics.pop()

	drawScore()      -- always at the same place on the screen
end
```

`scale` and `rotate` work in the same way.

## Canvases

A canvas is an image that you draw on. Use it for a small game picture that you make larger:

```lua
local screen = love.graphics.newCanvas(320, 180)
screen:setFilter('nearest', 'nearest')

function love.draw()
	love.graphics.setCanvas(screen)
	love.graphics.clear()
	drawGame()
	love.graphics.setCanvas()
	love.graphics.draw(screen, 0, 0, 0, 4, 4)
end
```

## Many copies of one image

A sprite batch draws thousands of copies with one call:

```lua
local batch = love.graphics.newSpriteBatch(tiles, 10000)
for y = 0, 99 do
	for x = 0, 99 do batch:add(grass, x * 16, y * 16) end
end

function love.draw()
	love.graphics.draw(batch)
end
```

This is best for things that do not change, such as a map. See `examples/orbs` for a batch that changes in each frame.

## Particles

```lua
local fire = love.graphics.newParticleSystem(spark, 500)
fire:setParticleLifetime(0.4, 1)
fire:setEmissionRate(200)
fire:setSpeed(40, 120)
fire:setDirection(-math.pi / 2)
fire:setSpread(0.6)
fire:setSizes(1, 0.2)
fire:setColors(1, 0.8, 0.3, 1, 1, 0.2, 0.1, 0)

function love.update(dt) fire:update(dt) end
function love.draw() love.graphics.draw(fire, 400, 500) end
```

## Shaders

A shader is a small program for the graphics card. It calculates the colour of each pixel.

```lua
local wave = love.graphics.newShader [[
	extern number time;
	vec4 effect(vec4 color, Image tex, vec2 uv, vec2 screen) {
		uv.x += sin(uv.y * 20.0 + time * 4.0) * 0.01;
		return Texel(tex, uv) * color;
	}
]]

function love.draw()
	wave:send('time', love.timer.getTime())
	love.graphics.setShader(wave)
	love.graphics.draw(hero, 100, 100)
	love.graphics.setShader()
end
```

If you declare a value in the shader but do not use it, the driver removes it. `send` then gives an error.
Use `wave:hasUniform 'time'` to make sure that the value is there.
