# Physics

`love.physics` moves bodies, finds contacts and holds joints. It uses the Box2D library.

```lua
local world, ground, box

function love.load()
	love.physics.setMeter(64)                              -- 64 pixels are one metre
	world = love.physics.newWorld(0, 9.81 * 64, true)      -- gravity

	ground = love.physics.newBody(world, 400, 580, 'static')
	love.physics.newFixture(ground, love.physics.newRectangleShape(800, 40))

	box = love.physics.newBody(world, 400, 100, 'dynamic')
	local fixture = love.physics.newFixture(box, love.physics.newRectangleShape(50, 50), 1)
	fixture:setRestitution(0.4)                            -- how much it bounces
	box:setAngle(0.3)
end

function love.update(dt)
	world:update(math.min(dt, 1 / 30))
end

function love.draw()
	love.graphics.push()
	love.graphics.translate(box:getPosition())
	love.graphics.rotate(box:getAngle())
	love.graphics.rectangle('fill', -25, -25, 50, 50)
	love.graphics.pop()
end
```

## The parts

| Part | What it is |
|---|---|
| World | contains all bodies and has gravity |
| Body | has a position, an angle and a speed |
| Shape | a circle, a rectangle, a polygon, an edge or a chain |
| Fixture | connects a shape to a body, with a weight and friction |
| Joint | connects two bodies |

A `static` body never moves. A `dynamic` body reacts to forces. A `kinematic` body moves only as you tell it.

## Move a body

Do not set the position of a dynamic body in each frame. Use a force, an impulse or a speed:

```lua
box:applyForce(400, 0)                 -- push, in each frame
box:applyLinearImpulse(0, -300)        -- hit, one time
box:setLinearVelocity(200, 0)
```

## Contacts

```lua
world:setCallbacks(function(a, b, contact)
	if a:getUserData() == 'coin' or b:getUserData() == 'coin' then collected = true end
end)
```

You cannot add or remove bodies in a contact callback, because the world is in the middle of a step.
Keep the change and do it after `world:update`.
