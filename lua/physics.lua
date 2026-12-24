-- love.physics: Box2D, through native/physics.cpp. Bodies, fixtures and joints
-- have numbers, which are their places in tables of the world. Box2D's memory is
-- only touched through `h`, which goes away when the object is destroyed.
local N = ...
local ffi = N.ffi
local native = N.physics
local B = ffi.cast('b2d_physics *', native.table)[0]
local floor, type, setmetatable, getmetatable, select, error, unpack = math.floor, type, setmetatable, getmetatable, select, error, unpack
local p = {}

local World, Body, Fixture, Contact = N.class 'World', N.class 'Body', N.class 'Fixture', N.class 'Contact'
local Shape, Joint = N.class 'Shape', N.class 'Joint'
local CircleShape, PolygonShape = N.class('CircleShape', Shape), N.class('PolygonShape', Shape)
local EdgeShape, ChainShape = N.class('EdgeShape', Shape), N.class('ChainShape', Shape)
local shape_kinds = { [0] = CircleShape, EdgeShape, PolygonShape, ChainShape }
local shape_names = { [0] = 'circle', 'edge', 'polygon', 'chain' }
-- Box2D's numbers for its joints.
local joint_names = { 'revolute', 'prismatic', 'distance', 'pulley', 'mouse', 'gear', 'wheel', 'weld', 'friction', 'rope', 'motor' }
local joint_kinds, joint_type = {}, {}
for i, n in ipairs(joint_names) do
	joint_kinds[i] = N.class(n:sub(1, 1):upper() .. n:sub(2) .. 'Joint', Joint)
	joint_type[n] = i
end

local out = ffi.new 'float[16]'
local function refuse() error(ffi.string(B.failure_text()), 3) end
local function gone(what) error('Attempt to use destroyed ' .. what .. '.', 3) end
local function number(v, i, fn, default)
	if v == nil and default then return default end
	local n = tonumber(v)
	if not n then
		error(("bad argument #%d to '%s' (number expected, got %s)"):format(i, fn, v == nil and 'no value' or type(v)), 3)
	end
	return n
end
local function need(v, class, i, fn)
	local ok = type(v) == 'table' and v._types and v._types[class]
	if not ok then
		error(("bad argument #%d to '%s' (%s expected, got %s)"):format(i, fn, class, v == nil and 'no value' or type(v) == 'table' and v._name or type(v)), 3)
	end
	if not v.h then gone(class:lower()) end
	return v
end
local function flag(v, i, fn, default)
	if v == nil and default ~= nil then return default end
	if type(v) ~= 'boolean' then error(("bad argument #%d to '%s' (boolean expected, got %s)"):format(i, fn, v == nil and 'no value' or type(v)), 3) end
	return v
end
local function func(v, i, fn)
	if type(v) ~= 'function' then error(("bad argument #%d to '%s' (function expected, got %s)"):format(i, fn, v == nil and 'no value' or type(v)), 3) end
	return v
end

-- Worlds.
local weak = { __mode = 'v' }
-- `calls` is what Box2D may call: the fixtures by number, how to make a
-- contact, then the game's begin, end, presolve, postsolve and filter.
local FIXTURES, CONTACT, BEGIN, END, FILTER = 1, 2, 3, 4, 7

local function contact_of(w, id, gen)
	local c = w.contacts[id]
	if c and c.gen == gen then return c end
	c = setmetatable({ world = w, id = id, gen = gen }, Contact)
	w.contacts[id] = c
	return c
end

function p.newWorld(gx, gy, sleep)
	local h = B.world_new(number(gx, 1, 'newWorld', 0), number(gy, 2, 'newWorld', 0), flag(sleep, 3, 'newWorld', true))
	local w = setmetatable({
		h = ffi.gc(h, B.world_free), head = B.world_head(h),
		bodies = {}, fixtures = {}, joints = {}, contacts = setmetatable({}, weak),
		free_bodies = {}, free_fixtures = {}, free_joints = {}, late = {}, hooked = false, stepping = false,
	}, World)
	local me = setmetatable({ w }, weak)
	w.calls = { w.fixtures, function(id, gen) return contact_of(me[1], id, gen) end, nil, nil, nil, nil, nil }
	return w
end

local function live(w) return w.h or gone 'world' end
local function place(list, free)
	local n = #free
	if n > 0 then
		local id = free[n]
		free[n] = nil
		return id
	end
	return #list + 1
end

local function drop(o, list, free)
	o.h = nil
	list[o.id] = false
	free[#free + 1] = o.id
end
--- Forget the fixtures and joints that went with what was just destroyed.
local function bury(w)
	local head = w.head
	for i = 0, head.dead_count - 1 do
		local id = head.dead[i]
		if id > 0 then
			local f = w.fixtures[id]
			if f then if f.shape then f.shape.h = nil end drop(f, w.fixtures, w.free_fixtures) end
		else
			local j = w.joints[-id]
			if j then drop(j, w.joints, w.free_joints) end
		end
	end
	head.dead_count = 0
end
local function ruin(w)
	ffi.gc(w.h, nil)
	B.world_free(w.h)
	w.h = nil
	for _, list in ipairs { w.bodies, w.fixtures, w.joints } do
		for i = 1, #list do
			local o = list[i]
			if o then o.h = nil if o.shape then o.shape.h = nil end end
		end
	end
	w.bodies, w.fixtures, w.joints, w.calls, w.hooked = {}, {}, {}, {}, false
end

function World:destroy()
	local h = live(self)
	if B.world_locked(h) then self.doomed = true return end
	ruin(self)
end
World._free = function(self) if self.h and not B.world_locked(self.h) then ruin(self) end end
function World:release() return N.Object.release { _name = 'World' } end
function World:isDestroyed() return self.h == nil end

function World:update(dt, velocity, position)
	local h = live(self)
	dt = number(dt, 1, 'update')
	if velocity ~= nil then velocity, position = number(velocity, 2, 'update'), number(position, 3, 'update') else velocity, position = 8, 3 end
	local bad
	if self.hooked then bad = native.step(self.calls, h, dt, velocity, position) else bad = B.world_step(h, dt, velocity, position) end
	if bad ~= 0 then refuse() end
	local late = self.late
	if #late > 0 then
		-- What the game destroyed while the world ran: bodies, then fixtures, then joints.
		self.late = {}
		for _, class in ipairs { 'Body', 'Fixture', 'Joint' } do
			for i = 1, #late do local o = late[i] if o._types[class] and o.h then o:destroy() end end
		end
	end
	if self.doomed then ruin(self) end
end
local function hook(w)
	local c, bits = w.calls, 0
	for i = BEGIN, FILTER do if c[i] then bits = bits + 2 ^ i end end
	w.hooked = bits ~= 0
	if B.world_locked(w.h) then B.world_calls(w.h, bits) end
end
function World:setCallbacks(a, b, c, d)
	live(self)
	local calls = self.calls
	local list = { a, b, c, d }
	for i = 1, 4 do if list[i] ~= nil then func(list[i], i, 'setCallbacks') end end
	for i = 1, 4 do calls[BEGIN + i - 1] = list[i] end
	hook(self)
end
function World:getCallbacks() live(self) local c = self.calls return c[3], c[4], c[5], c[6] end
function World:setContactFilter(f)
	live(self)
	if f ~= nil then func(f, 1, 'setContactFilter') end
	self.calls[FILTER] = f
	hook(self)
end
function World:getContactFilter() live(self) return self.calls[FILTER] end
function World:setGravity(x, y) B.world_set_gravity(live(self), x, y) end
function World:getGravity() B.world_gravity(live(self), out) return out[0], out[1] end
function World:translateOrigin(x, y) if B.world_shift(live(self), x, y) ~= 0 then refuse() end end
function World:setSleepingAllowed(on) B.world_set_sleep(live(self), on) end
function World:isSleepingAllowed() return B.world_sleep(live(self)) end
function World:isLocked() return B.world_locked(live(self)) end
function World:getBodyCount() return B.world_count(live(self), 0) end
function World:getJointCount() return B.world_count(live(self), 1) end
function World:getContactCount() return B.world_count(live(self), 2) end

local ids, room = ffi.new 'int[64]', 64
local function list(w, ask, h, kind)
	local n = ask(h, kind, ids, room)
	if n > room then
		room = n * 2
		ids = ffi.new('int[?]', room)
		ask(h, kind, ids, room)
	end
	local t = {}
	if kind == 2 then
		for i = 1, n do local id = ids[i - 1] t[i] = contact_of(w, id, w.head.slots[id].gen) end
	else
		local from = kind == 1 and w.joints or ask == B.world_list and w.bodies or w.fixtures
		for i = 1, n do t[i] = from[ids[i - 1]] end
	end
	return t
end
local world_list, body_list = B.world_list, B.body_list
function World:getBodies() return list(self, B.world_list, live(self), 0) end
function World:getJoints() return list(self, B.world_list, live(self), 1) end
function World:getContacts() return list(self, B.world_list, live(self), 2) end
function World:queryBoundingBox(x1, y1, x2, y2, f)
	local h = live(self)
	if native.query(self.fixtures, h, func(f, 5, 'queryBoundingBox'), number(x1, 1, 'queryBoundingBox'), number(y1, 2, 'queryBoundingBox'),
		number(x2, 3, 'queryBoundingBox'), number(y2, 4, 'queryBoundingBox')) ~= 0 then refuse() end
end
function World:rayCast(x1, y1, x2, y2, f)
	local h = live(self)
	if native.ray(self.fixtures, h, func(f, 5, 'rayCast'), number(x1, 1, 'rayCast'), number(y1, 2, 'rayCast'),
		number(x2, 3, 'rayCast'), number(y2, 4, 'rayCast')) ~= 0 then refuse() end
end

-- Bodies.
local body_types = N.enum('Body type', { 'static', 'kinematic', 'dynamic' })
local type_names = { [0] = 'static', 'kinematic', 'dynamic' }
function p.newBody(w, x, y, kind)
	need(w, 'World', 1, 'newBody')
	local id = place(w.bodies, w.free_bodies)
	if kind ~= nil and not type_names[rawget(body_types, kind) or -1] then
		w.free_bodies[#w.free_bodies + 1] = id
		w.bodies[id] = w.bodies[id] or false
		error(("Invalid Body type '%s', expected one of: 'static', 'dynamic', 'kinematic'"):format(tostring(kind)), 2)
	end
	local h = B.body_new(w.h, number(x, 2, 'newBody', 0), number(y, 3, 'newBody', 0), kind and body_types[kind] or 0, id)
	if h == nil then w.bodies[id] = false w.free_bodies[#w.free_bodies + 1] = id refuse() end
	local b = setmetatable({ h = h, id = id, world = w }, Body)
	w.bodies[id] = b
	return b
end

-- Changes that may make the world call the game's functions.
local FREE_BODY, FREE_FIXTURE, SET_TYPE, SET_ACTIVE, SET_POSITION, SET_ANGLE, SET_X, SET_Y = 1, 2, 3, 4, 5, 6, 7, 8
local function change(w, what, h, x, y)
	if native.change(w.calls, w.h, what, h, x, y) ~= 0 then refuse() end
end

function Body:destroy()
	local h, w = self.h or gone 'body', self.world
	if B.world_locked(w.h) then w.late[#w.late + 1] = self return end
	if w.hooked then change(w, FREE_BODY, h) elseif B.body_free(h) ~= 0 then refuse() end
	bury(w)
	drop(self, w.bodies, w.free_bodies)
	self.data = nil
end
function Body:isDestroyed() return self.h == nil end
function Body:release() return N.Object.release { _name = 'Body' } end
function Body:getX() return B.body_x(self.h or gone 'body') end
function Body:getY() return B.body_y(self.h or gone 'body') end
function Body:getAngle() return B.body_angle(self.h or gone 'body') end
function Body:getPosition() local h = self.h or gone 'body' return B.body_x(h), B.body_y(h) end
function Body:getTransform() local h = self.h or gone 'body' return B.body_x(h), B.body_y(h), B.body_angle(h) end
function Body:getLinearVelocity() B.body_velocity(self.h or gone 'body', out) return out[0], out[1] end
function Body:getWorldCenter() B.body_world_center(self.h or gone 'body', out) return out[0], out[1] end
function Body:getLocalCenter() B.body_local_center(self.h or gone 'body', out) return out[0], out[1] end
function Body:getAngularVelocity() return B.body_spin(self.h or gone 'body') end
function Body:getMass() return B.body_mass(self.h or gone 'body') end
function Body:getInertia() return B.body_inertia(self.h or gone 'body') end
function Body:getMassData() B.body_mass_data(self.h or gone 'body', out) return out[0], out[1], out[2], out[3] end
function Body:getAngularDamping() return B.body_angular_damping(self.h or gone 'body') end
function Body:getLinearDamping() return B.body_linear_damping(self.h or gone 'body') end
function Body:getGravityScale() return B.body_gravity_scale(self.h or gone 'body') end
function Body:getType() return type_names[B.body_type(self.h or gone 'body')] end
function Body:applyLinearImpulse(x, y, px, py, wake)
	local h = self.h or gone 'body'
	if px == nil or type(px) == 'boolean' then B.body_impulse(h, x, y, px ~= false)
	elseif py == nil then error('Wrong number of parameters.', 2)
	else B.body_impulse_at(h, x, y, px, py, wake ~= false) end
end
function Body:applyForce(x, y, px, py, wake)
	local h = self.h or gone 'body'
	if px == nil or type(px) == 'boolean' then B.body_force(h, x, y, px ~= false)
	elseif py == nil then error('Wrong number of parameters.', 2)
	else B.body_force_at(h, x, y, px, py, wake ~= false) end
end
function Body:applyAngularImpulse(v, wake) B.body_angular_impulse(self.h or gone 'body', v, wake ~= false) end
function Body:applyTorque(v, wake) B.body_torque(self.h or gone 'body', v, wake ~= false) end
function Body:setX(x)
	local h, w = self.h or gone 'body', self.world
	if w.hooked then change(w, SET_X, h, x) elseif B.body_set_x(h, x) ~= 0 then refuse() end
end
function Body:setY(y)
	local h, w = self.h or gone 'body', self.world
	if w.hooked then change(w, SET_Y, h, y) elseif B.body_set_y(h, y) ~= 0 then refuse() end
end
function Body:setPosition(x, y)
	local h, w = self.h or gone 'body', self.world
	if w.hooked then change(w, SET_POSITION, h, x, y) elseif B.body_set_position(h, x, y) ~= 0 then refuse() end
end
function Body:setAngle(a)
	local h, w = self.h or gone 'body', self.world
	if w.hooked then change(w, SET_ANGLE, h, a) elseif B.body_set_angle(h, a) ~= 0 then refuse() end
end
function Body:setTransform(x, y, a)
	number(a, 3, 'setTransform')
	self:setPosition(x, y)
	self:setAngle(a)
end
function Body:setLinearVelocity(x, y) B.body_set_velocity(self.h or gone 'body', x, y) end
function Body:setAngularVelocity(v) B.body_set_spin(self.h or gone 'body', v) end
function Body:resetMassData() if B.body_reset_mass(self.h or gone 'body') ~= 0 then refuse() end end
function Body:setMassData(x, y, m, i) if B.body_set_mass_data(self.h or gone 'body', x, y, m, i) ~= 0 then refuse() end end
function Body:setMass(m) if B.body_set_mass(self.h or gone 'body', m) ~= 0 then refuse() end end
function Body:setInertia(i) if B.body_set_inertia(self.h or gone 'body', i) ~= 0 then refuse() end end
function Body:setAngularDamping(v) B.body_set_angular_damping(self.h or gone 'body', v) end
function Body:setLinearDamping(v) B.body_set_linear_damping(self.h or gone 'body', v) end
function Body:setGravityScale(v) B.body_set_gravity_scale(self.h or gone 'body', v) end
function Body:setType(kind)
	local h, w = self.h or gone 'body', self.world
	local t = body_types[kind]
	if w.hooked then change(w, SET_TYPE, h, t) elseif B.body_set_type(h, t) ~= 0 then refuse() end
end
function Body:setActive(on)
	local h, w = self.h or gone 'body', self.world
	flag(on, 1, 'setActive')
	if w.hooked then change(w, SET_ACTIVE, h, on and 1 or 0) elseif B.body_set_active(h, on) ~= 0 then refuse() end
end
function Body:isBullet() return B.body_is(self.h or gone 'body', 0) end
function Body:isActive() return B.body_is(self.h or gone 'body', 1) end
function Body:isAwake() return B.body_is(self.h or gone 'body', 2) end
function Body:isSleepingAllowed() return B.body_is(self.h or gone 'body', 3) end
function Body:isFixedRotation() return B.body_is(self.h or gone 'body', 4) end
function Body:setBullet(on) B.body_set_bullet(self.h or gone 'body', on) end
function Body:setAwake(on) B.body_set_awake(self.h or gone 'body', on) end
function Body:setSleepingAllowed(on) B.body_set_sleep(self.h or gone 'body', on) end
function Body:setFixedRotation(on) if B.body_set_fixed(self.h or gone 'body', on) ~= 0 then refuse() end end
local function point(how)
	return function(self, x, y)
		out[0], out[1] = x, y
		B.body_points(self.h or gone 'body', how, out, 1)
		return out[0], out[1]
	end
end
Body.getWorldPoint, Body.getLocalPoint, Body.getWorldVector, Body.getLocalVector = point(0), point(1), point(2), point(3)
Body.getLinearVelocityFromWorldPoint, Body.getLinearVelocityFromLocalPoint = point(4), point(5)
local many, many_room = ffi.new 'float[64]', 32
local function points(how, name)
	return function(self, ...)
		local h, n = self.h or gone 'body', select('#', ...)
		if n == 8 then
			-- A box, the most common shape.
			out[0], out[1], out[2], out[3], out[4], out[5], out[6], out[7] = ...
			B.body_points(h, how, out, 4)
			return out[0], out[1], out[2], out[3], out[4], out[5], out[6], out[7]
		end
		if n < 2 then error(("Incorrect number of arguments. Got [%d], expected at least [2]"):format(n), 2) end
		local t, pairs_ = { ... }, floor(n / 2)
		if pairs_ > many_room then many_room = pairs_ * 2 many = ffi.new('float[?]', many_room * 2) end
		for i = 0, pairs_ * 2 - 1 do many[i] = t[i + 1] end
		B.body_points(h, how, many, pairs_)
		for i = 0, pairs_ * 2 - 1 do t[i + 1] = many[i] end
		return unpack(t, 1, pairs_ * 2)
	end
end
Body.getWorldPoints, Body.getLocalPoints = points(0), points(1)
function Body:isTouching(other) return B.body_touching(self.h or gone 'body', need(other, 'Body', 1, 'isTouching').h) end
function Body:getWorld() return self.world end
function Body:getFixtures() return list(self.world, B.body_list, self.h or gone 'body', 0) end
function Body:getJoints() return list(self.world, B.body_list, self.h or gone 'body', 1) end
function Body:getContacts() return list(self.world, B.body_list, self.h or gone 'body', 2) end
function Body:setUserData(v) if not self.h then gone 'body' end self.data = v end
function Body:getUserData() if not self.h then gone 'body' end return self.data end

-- Shapes.
local function shape(h, class) return setmetatable({ h = ffi.gc(h, B.shape_free) }, class) end
function p.newCircleShape(...)
	local n = select('#', ...)
	local x, y, r = ...
	if n == 1 then x, y, r = 0, 0, x elseif n ~= 3 then error('Incorrect number of parameters', 2) end
	return shape(B.shape_circle(number(x, 1, 'newCircleShape'), number(y, 2, 'newCircleShape'), number(r, n, 'newCircleShape')), CircleShape)
end
function p.newRectangleShape(...)
	local n = select('#', ...)
	local x, y, w, h, a = ...
	if n == 2 then x, y, w, h, a = 0, 0, x, y, 0 elseif n ~= 4 and n ~= 5 then error('Incorrect number of parameters', 2) end
	return shape(B.shape_box(number(x, 1, 'newRectangleShape'), number(y, 2, 'newRectangleShape'), number(w, 3, 'newRectangleShape'),
		number(h, 4, 'newRectangleShape'), number(a, 5, 'newRectangleShape', 0)), PolygonShape)
end
function p.newEdgeShape(a, b, c, d)
	return shape(B.shape_edge(number(a, 1, 'newEdgeShape'), number(b, 2, 'newEdgeShape'), number(c, 3, 'newEdgeShape'), number(d, 4, 'newEdgeShape')), EdgeShape)
end
local function vertices(fn, ...)
	local t = ...
	if type(t) ~= 'table' then t = { ... } end
	local n = #t
	if n % 2 ~= 0 then error('Number of vertex components must be a multiple of two.', 3) end
	local v = ffi.new('float[?]', n + 1)
	for i = 1, n do v[i - 1] = number(t[i], i, fn) end
	return v, n / 2
end
function p.newPolygonShape(...)
	local v, n = vertices('newPolygonShape', ...)
	if n < 3 then error(('Expected a minimum of 3 vertices, got %d.'):format(n), 2) end
	if n > 8 then error(('Expected a maximum of %d vertices, got %d.'):format(8, n), 2) end
	local h = B.shape_polygon(v, n)
	if h == nil then refuse() end
	return shape(h, PolygonShape)
end
function p.newChainShape(loop, ...)
	flag(loop, 1, 'newChainShape')
	local v, n = vertices('newChainShape', ...)
	local h = B.shape_chain(v, n, loop)
	if h == nil then refuse() end
	return shape(h, ChainShape)
end
function Shape:_free() if self.h and not self.fixture then ffi.gc(self.h, nil) B.shape_free(self.h) end self.h = nil end
local function form(s) return s.h or error('Attempt to use the shape of a destroyed fixture.', 3) end
function Shape:getType() return shape_names[B.shape_type(form(self))] end
function Shape:getRadius() return B.shape_radius(form(self)) end
function Shape:getChildCount() return B.shape_children(form(self)) end
function Shape:testPoint(x, y, r, px, py) return B.shape_test(form(self), x, y, r, px, py) end
function Shape:rayCast(x1, y1, x2, y2, most, x, y, r, child)
	local hit = B.shape_ray(form(self), x1, y1, x2, y2, most, x, y, r, (child or 1) - 1, out)
	if hit == 1 then return out[0], out[1], out[2] elseif hit == 2 then refuse() end
end
function Shape:computeAABB(x, y, r, child)
	if B.shape_aabb(form(self), x, y, r, (child or 1) - 1, out) ~= 0 then refuse() end
	return out[0], out[1], out[2], out[3]
end
function Shape:computeMass(density)
	if B.shape_mass(form(self), density, out) ~= 0 then refuse() end
	return out[0], out[1], out[2], out[3]
end
function CircleShape:setRadius(r) B.circle_set_radius(form(self), r) end
function CircleShape:getRadius() return B.shape_radius(form(self)) end
function CircleShape:getPoint() B.circle_point(form(self), out) return out[0], out[1] end
function CircleShape:setPoint(x, y) B.circle_set_point(form(self), x, y) end
function PolygonShape:getPoints()
	local n = B.polygon_points(form(self), out)
	if n == 4 then return out[0], out[1], out[2], out[3], out[4], out[5], out[6], out[7] end
	if n == 3 then return out[0], out[1], out[2], out[3], out[4], out[5] end
	local t = {}
	for i = 1, n * 2 do t[i] = out[i - 1] end
	return unpack(t)
end
function PolygonShape:validate() return B.polygon_valid(form(self)) end
function EdgeShape:getPoints() B.edge_points(form(self), out) return out[0], out[1], out[2], out[3] end
for _, class in ipairs { EdgeShape, ChainShape } do
	function class:setNextVertex(x, y) B.set_ghost(form(self), 1, x ~= nil, x or 0, y or 0) end
	function class:setPreviousVertex(x, y) B.set_ghost(form(self), 0, x ~= nil, x or 0, y or 0) end
	function class:getNextVertex() if B.ghost(form(self), 1, out) then return out[0], out[1] end end
	function class:getPreviousVertex() if B.ghost(form(self), 0, out) then return out[0], out[1] end end
end
function ChainShape:getChildEdge(i)
	local h = B.chain_edge(form(self), number(i, 1, 'getChildEdge') - 1)
	if h == nil then refuse() end
	return shape(h, EdgeShape)
end
function ChainShape:getVertexCount() return B.chain_count(form(self)) end
function ChainShape:getPoint(i)
	local h = form(self)
	i = number(i, 1, 'getPoint') - 1
	if i < 0 or i >= B.chain_count(h) then error('Physics error: index out of bounds', 2) end
	B.chain_point(h, i, out)
	return out[0], out[1]
end
function ChainShape:getPoints()
	local h, t = form(self), {}
	for i = 0, B.chain_count(h) - 1 do
		B.chain_point(h, i, out)
		t[i * 2 + 1], t[i * 2 + 2] = out[0], out[1]
	end
	return unpack(t)
end

-- Fixtures.
function p.newFixture(body, sh, density)
	need(body, 'Body', 1, 'newFixture')
	need(sh, 'Shape', 2, 'newFixture')
	local w = body.world
	local id = place(w.fixtures, w.free_fixtures)
	local h = B.fixture_new(body.h, sh.h, number(density, 3, 'newFixture', 1), id)
	if h == nil then w.fixtures[id] = false w.free_fixtures[#w.free_fixtures + 1] = id refuse() end
	local f = setmetatable({ h = h, id = id, world = w, body = body }, Fixture)
	w.fixtures[id] = f
	return f
end
function Fixture:destroy()
	local h, w = self.h or gone 'fixture', self.world
	if B.world_locked(w.h) then w.late[#w.late + 1] = self return end
	if w.hooked then change(w, FREE_FIXTURE, h) elseif B.fixture_free(h) ~= 0 then refuse() end
	bury(w)
	if self.shape then self.shape.h = nil end
	if self.h then drop(self, w.fixtures, w.free_fixtures) end
	self.data = nil
end
function Fixture:release() return N.Object.release { _name = 'Fixture' } end
function Fixture:isDestroyed() return self.h == nil end
function Fixture:getBody() if not self.h then gone 'fixture' end return self.body end
function Fixture:getShape()
	local h = self.h or gone 'fixture'
	local s = self.shape
	if not s then
		local at = B.fixture_shape(h)
		s = setmetatable({ h = at, fixture = self }, shape_kinds[B.shape_type(at)])
		self.shape = s
	end
	return s
end
function Fixture:getType() return shape_names[B.shape_type(B.fixture_shape(self.h or gone 'fixture'))] end
function Fixture:setFriction(v) B.fixture_set_friction(self.h or gone 'fixture', v) end
function Fixture:getFriction() return B.fixture_friction(self.h or gone 'fixture') end
function Fixture:setRestitution(v) B.fixture_set_restitution(self.h or gone 'fixture', v) end
function Fixture:getRestitution() return B.fixture_restitution(self.h or gone 'fixture') end
function Fixture:setDensity(v) if B.fixture_set_density(self.h or gone 'fixture', v) ~= 0 then refuse() end end
function Fixture:getDensity() return B.fixture_density(self.h or gone 'fixture') end
function Fixture:setSensor(on) B.fixture_set_sensor(self.h or gone 'fixture', on) end
function Fixture:isSensor() return B.fixture_sensor(self.h or gone 'fixture') end
function Fixture:testPoint(x, y) return B.fixture_test(self.h or gone 'fixture', x, y) end
function Fixture:rayCast(x1, y1, x2, y2, most, child)
	local hit = B.fixture_ray(self.h or gone 'fixture', x1, y1, x2, y2, most, (child or 1) - 1, out)
	if hit == 1 then return out[0], out[1], out[2] elseif hit == 2 then refuse() end
end
function Fixture:getBoundingBox(child)
	if B.fixture_aabb(self.h or gone 'fixture', (child or 1) - 1, out) ~= 0 then refuse() end
	return out[0], out[1], out[2], out[3]
end
function Fixture:getMassData() B.fixture_mass(self.h or gone 'fixture', out) return out[0], out[1], out[2], out[3] end
function Fixture:setFilterData(category, mask, group) B.fixture_set_filter(self.h or gone 'fixture', category, mask, group) end
function Fixture:getFilterData() local h = self.h or gone 'fixture' return B.fixture_filter(h, 0), B.fixture_filter(h, 1), B.fixture_filter(h, 2) end
function Fixture:setGroupIndex(v) local h = self.h or gone 'fixture' B.fixture_set_filter(h, B.fixture_filter(h, 0), B.fixture_filter(h, 1), v) end
function Fixture:getGroupIndex() return B.fixture_filter(self.h or gone 'fixture', 2) end
local bit = require 'bit'
local function to_bits(...)
	local t = ...
	if type(t) ~= 'table' then t = { ... } end
	local v = 0
	for i = 1, #t do
		local n = tonumber(t[i]) or 0
		if n < 1 or n > 16 then error('Values must be in range 1-16.', 3) end
		v = bit.bor(v, bit.lshift(1, n - 1))
	end
	return v
end
local function from_bits(v)
	local t = {}
	for i = 0, 15 do if bit.band(v, bit.lshift(1, i)) ~= 0 then t[#t + 1] = i + 1 end end
	return unpack(t)
end
function Fixture:setCategory(...) local h = self.h or gone 'fixture' B.fixture_set_filter(h, to_bits(...), B.fixture_filter(h, 1), B.fixture_filter(h, 2)) end
function Fixture:getCategory() return from_bits(B.fixture_filter(self.h or gone 'fixture', 0)) end
function Fixture:setMask(...) local h = self.h or gone 'fixture' B.fixture_set_filter(h, B.fixture_filter(h, 0), bit.band(bit.bnot(to_bits(...)), 0xffff), B.fixture_filter(h, 2)) end
function Fixture:getMask() return from_bits(bit.bnot(B.fixture_filter(self.h or gone 'fixture', 1))) end
function Fixture:setUserData(v) if not self.h then gone 'fixture' end self.data = v end
function Fixture:getUserData() if not self.h then gone 'fixture' end return self.data end

-- Contacts.
local function touch(c)
	local w = c.world
	if w.h then
		local s = w.head.slots[c.id]
		if s.gen == c.gen then return s.contact end
	end
	error('Attempt to use destroyed contact.', 3)
end
function Contact:isDestroyed() local w = self.world return not w.h or w.head.slots[self.id].gen ~= self.gen end
function Contact:getPositions()
	local n = B.contact_positions(touch(self), out)
	if n == 2 then return out[0], out[1], out[2], out[3] elseif n == 1 then return out[0], out[1] end
end
function Contact:getNormal() B.contact_normal(touch(self), out) return out[0], out[1] end
function Contact:getFriction() return B.contact_get(touch(self), 0) end
function Contact:getRestitution() return B.contact_get(touch(self), 1) end
function Contact:getTangentSpeed() return B.contact_get(touch(self), 2) end
function Contact:setFriction(v) B.contact_set(touch(self), 0, v) end
function Contact:setRestitution(v) B.contact_set(touch(self), 1, v) end
function Contact:setTangentSpeed(v) B.contact_set(touch(self), 2, v) end
function Contact:resetFriction() B.contact_reset(touch(self), 0) end
function Contact:resetRestitution() B.contact_reset(touch(self), 1) end
function Contact:isEnabled() return B.contact_enabled(touch(self)) end
function Contact:setEnabled(on) B.contact_set_enabled(touch(self), on) end
function Contact:isTouching() return B.contact_touching(touch(self)) end
function Contact:getChildren() local c = touch(self) return B.contact_child(c, 0) + 1, B.contact_child(c, 1) + 1 end
function Contact:getFixtures() local c, f = touch(self), self.world.fixtures return f[B.contact_fixture(c, 0)], f[B.contact_fixture(c, 1)] end

-- Joints.
local at, angle = ffi.new 'float[10]', ffi.new 'float[1]'
local function join(w, a, b, kind, h, id)
	if h == nil then w.joints[id] = false w.free_joints[#w.free_joints + 1] = id error(ffi.string(B.failure_text()), 4) end
	local j = setmetatable({ h = h, id = id, world = w, a = a, b = b }, joint_kinds[kind])
	w.joints[id] = j
	return j
end
local function make(name, a, b, collide, reference)
	local w, kind = a.world, joint_type[name]
	local id = place(w.joints, w.free_joints)
	if reference then angle[0] = reference end
	return join(w, a, b, kind, B.joint_new(w.h, kind, a.h, b.h, at, collide, reference and angle or nil, id), id)
end
--- Read `n` numbers into `at`, from argument 3 of a function that takes two bodies.
local function numbers(fn, n, ...) for i = 1, n do at[i - 1] = number((select(i, ...)), i + 2, fn) end end
local function two(a, b, fn) need(a, 'Body', 1, fn) need(b, 'Body', 2, fn) end

function p.newDistanceJoint(a, b, x1, y1, x2, y2, collide)
	two(a, b, 'newDistanceJoint')
	numbers('newDistanceJoint', 4, x1, y1, x2, y2)
	return make('distance', a, b, flag(collide, 7, 'newDistanceJoint', false))
end
function p.newMouseJoint(b, x, y)
	need(b, 'Body', 1, 'newMouseJoint')
	at[0], at[1] = number(x, 2, 'newMouseJoint'), number(y, 3, 'newMouseJoint')
	if b:getType() == 'kinematic' then error('Cannot attach a MouseJoint to a kinematic body', 2) end
	return make('mouse', b, b, false)
end
-- These take one point or two, then whether the bodies collide.
local function anchored(name, fn, angled)
	return function(a, b, ...)
		two(a, b, fn)
		local n = select('#', ...)
		local x1, y1, x2, y2, collide, reference = ...
		if n < 4 then collide, reference = x2, nil x2, y2 = x1, y1 end
		numbers(fn, 4, x1, y1, x2, y2)
		return make(name, a, b, flag(collide, n < 4 and 5 or 7, fn, false), angled and n >= 6 and number(reference, 8, fn) or nil)
	end
end
p.newRevoluteJoint, p.newWeldJoint = anchored('revolute', 'newRevoluteJoint', true), anchored('weld', 'newWeldJoint', true)
p.newFrictionJoint = anchored('friction', 'newFrictionJoint')
local function sliding(name, fn, angled)
	return function(a, b, ...)
		two(a, b, fn)
		local n = select('#', ...)
		local x1, y1, x2, y2, ax, ay, collide, reference = ...
		if n < 6 then x2, y2, ax, ay, collide, reference = x1, y1, x2, y2, ax, nil end
		numbers(fn, 6, x1, y1, x2, y2, ax, ay)
		return make(name, a, b, flag(collide, n < 6 and 7 or 9, fn, false), angled and n >= 8 and number(reference, 10, fn) or nil)
	end
end
p.newPrismaticJoint, p.newWheelJoint = sliding('prismatic', 'newPrismaticJoint', true), sliding('wheel', 'newWheelJoint')
function p.newPulleyJoint(a, b, gx1, gy1, gx2, gy2, x1, y1, x2, y2, ratio, collide)
	two(a, b, 'newPulleyJoint')
	numbers('newPulleyJoint', 9, gx1, gy1, gx2, gy2, x1, y1, x2, y2, ratio or 1)
	return make('pulley', a, b, flag(collide, 12, 'newPulleyJoint', true))
end
function p.newRopeJoint(a, b, x1, y1, x2, y2, most, collide)
	two(a, b, 'newRopeJoint')
	numbers('newRopeJoint', 5, x1, y1, x2, y2, most)
	return make('rope', a, b, flag(collide, 8, 'newRopeJoint', false))
end
function p.newMotorJoint(a, b, factor, collide)
	two(a, b, 'newMotorJoint')
	return make('motor', a, b, factor ~= nil and flag(collide, 4, 'newMotorJoint', false) or false, factor ~= nil and number(factor, 3, 'newMotorJoint') or nil)
end
function p.newGearJoint(one, two_, ratio, collide)
	need(one, 'Joint', 1, 'newGearJoint')
	need(two_, 'Joint', 2, 'newGearJoint')
	local w = one.world
	local id = place(w.joints, w.free_joints)
	local h = B.joint_gear(w.h, one.h, two_.h, one.b.h, two_.b.h, number(ratio, 3, 'newGearJoint', 1), flag(collide, 4, 'newGearJoint', false), id)
	local j = join(w, one.b, two_.b, joint_type.gear, h, id)
	j.one, j.two = one, two_
	return j
end

function Joint:destroy()
	local h, w = self.h or gone 'joint', self.world
	if B.world_locked(w.h) then w.late[#w.late + 1] = self return end
	if B.joint_free(w.h, h) ~= 0 then refuse() end
	bury(w)
	if self.h then drop(self, w.joints, w.free_joints) end
	self.data = nil
end
function Joint:release() return N.Object.release { _name = 'Joint' } end
function Joint:isDestroyed() return self.h == nil end
function Joint:getType() if not self.h then gone 'joint' end return self._type end
for i, class in ipairs(joint_kinds) do class._type = joint_names[i] end
function Joint:getBodies() if not self.h then gone 'joint' end return self.a, self.b end
joint_kinds[joint_type.mouse].getBodies = function(self) if not self.h then gone 'joint' end return self.b, nil end
function Joint:getAnchors() B.joint_anchors(self.h or gone 'joint', out) return out[0], out[1], out[2], out[3] end
function Joint:getReactionForce(dt) B.joint_force(self.h or gone 'joint', dt, out) return out[0], out[1] end
function Joint:getReactionTorque(dt) return B.joint_torque(self.h or gone 'joint', dt) end
function Joint:getCollideConnected() return B.joint_collide(self.h or gone 'joint') end
function Joint:setUserData(v) if not self.h then gone 'joint' end self.data = v end
function Joint:getUserData() if not self.h then gone 'joint' end return self.data end

local function methods(kind, prefix, list)
	local class = joint_kinds[joint_type[kind]]
	for method, short in pairs(list) do
		local get, set = B[prefix .. '_' .. short], nil
		pcall(function() set = B[prefix .. '_set_' .. short] end)
		class['get' .. method] = function(self) return get(self.h or gone 'joint') end
		if set then class['set' .. method] = function(self, v) if set(self.h or gone 'joint', v) ~= 0 then refuse() end end end
	end
	return class
end
local function switch(class, get, set, prefix, short)
	local g, s = B[prefix .. '_' .. short], B[prefix .. '_set_' .. short]
	class[get] = function(self) return g(self.h or gone 'joint') ~= 0 end
	class[set] = function(self, on) if s(self.h or gone 'joint', flag(on, 1, set) and 1 or 0) ~= 0 then refuse() end end
end
methods('distance', 'distance', { Length = 'length', Frequency = 'frequency', DampingRatio = 'damping' })
methods('friction', 'friction', { MaxForce = 'force', MaxTorque = 'torque' })
local gear = methods('gear', 'gear', { Ratio = 'ratio' })
function gear:getJoints() if not self.h then gone 'joint' end return self.one, self.two end
local motor = methods('motor', 'motor', { AngularOffset = 'angle', MaxForce = 'force', MaxTorque = 'torque', CorrectionFactor = 'factor' })
function motor:setLinearOffset(x, y) B.motor_set_offset(self.h or gone 'joint', x, y) end
function motor:getLinearOffset() local h = self.h or gone 'joint' return B.motor_offset_x(h), B.motor_offset_y(h) end
local mouse = methods('mouse', 'mouse', { MaxForce = 'force', DampingRatio = 'damping', Frequency = 'frequency' })
function mouse:setTarget(x, y) B.mouse_set_target(self.h or gone 'joint', x, y) end
function mouse:getTarget() local h = self.h or gone 'joint' return B.mouse_x(h), B.mouse_y(h) end
function mouse:setFrequency(hz)
	local h = self.h or gone 'joint'
	if hz <= 2 ^ -22 then error('MouseJoint frequency must be a positive number.', 2) end
	if B.mouse_set_frequency(h, hz) ~= 0 then refuse() end
end
local slide = methods('prismatic', 'slide', { JointTranslation = 'translation', JointSpeed = 'speed', MotorSpeed = 'motor_speed',
	MaxMotorForce = 'max_force', LowerLimit = 'lower', UpperLimit = 'upper', ReferenceAngle = 'angle' })
function slide:getMotorForce(dt) return B.slide_force(self.h or gone 'joint', dt) end
local hinge = methods('revolute', 'hinge', { JointAngle = 'angle', JointSpeed = 'speed', MotorSpeed = 'motor_speed',
	MaxMotorTorque = 'max_torque', LowerLimit = 'lower', UpperLimit = 'upper', ReferenceAngle = 'reference' })
function hinge:getMotorTorque(dt) return B.hinge_torque(self.h or gone 'joint', dt) end
for class, prefix in pairs { [slide] = 'slide', [hinge] = 'hinge' } do
	switch(class, 'isMotorEnabled', 'setMotorEnabled', prefix, 'motor')
	switch(class, 'areLimitsEnabled', 'setLimitsEnabled', prefix, 'limited')
	class.hasLimitsEnabled = class.areLimitsEnabled
	local lower, upper, set = B[prefix .. '_lower'], B[prefix .. '_upper'], B[prefix .. '_set_limits']
	function class:getLimits() local h = self.h or gone 'joint' return lower(h), upper(h) end
	function class:setLimits(a, b) if set(self.h or gone 'joint', a, b) ~= 0 then refuse() end end
end
local pulley = methods('pulley', 'pulley', { LengthA = 'length_a', LengthB = 'length_b', Ratio = 'ratio' })
function pulley:getGroundAnchors() B.pulley_anchors(self.h or gone 'joint', out) return out[0], out[1], out[2], out[3] end
methods('rope', 'rope', { MaxLength = 'length' })
methods('weld', 'weld', { Frequency = 'frequency', DampingRatio = 'damping', ReferenceAngle = 'angle' })
local wheel = methods('wheel', 'wheel', { JointTranslation = 'translation', JointSpeed = 'speed', MotorSpeed = 'motor_speed',
	MaxMotorTorque = 'max_torque', SpringFrequency = 'frequency', SpringDampingRatio = 'damping' })
switch(wheel, 'isMotorEnabled', 'setMotorEnabled', 'wheel', 'motor')
function wheel:getMotorTorque(dt) return B.wheel_torque(self.h or gone 'joint', dt) end
local function axis(self) B.joint_axis(self.h or gone 'joint', out) return out[0], out[1] end
slide.getAxis, wheel.getAxis = axis, axis

World.getBodyList, World.getJointList, World.getContactList = World.getBodies, World.getJoints, World.getContacts
Body.getFixtureList, Body.getJointList, Body.getContactList = Body.getFixtures, Body.getJoints, Body.getContacts

function p.getDistance(a, b)
	need(a, 'Fixture', 1, 'getDistance')
	need(b, 'Fixture', 2, 'getDistance')
	if B.distance(a.h, b.h, out) ~= 0 then refuse() end
	return out[0], out[1], out[2], out[3], out[4]
end
function p.setMeter(v)
	v = number(v, 1, 'setMeter')
	if v < 1 then error('Physics error: invalid meter', 2) end
	B.set_meter(v)
end
function p.getMeter() return floor(B.get_meter()) end
return p
