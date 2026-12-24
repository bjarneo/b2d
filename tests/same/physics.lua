-- Runs worlds in Box2D and prints every number in full: both engines have to
-- agree to the last digit.
return function(tests, say, try)
	local p = love.physics
	local function full(...)
		local t = {}
		for i = 1, select('#', ...) do local v = select(i, ...) t[i] = type(v) == 'number' and ('%.9g'):format(v) or type(v) == 'table' and (v.type and v:type() or 'table') or type(v) == 'userdata' and v:type() or tostring(v) end
		return table.concat(t, ' ')
	end
	local function row(name, ...) say('physics ' .. name, full(...)) end
	local function methods(name, o, skip)
		local names, at = {}, getmetatable(o).__index
		while type(at) == 'table' do
			for k, v in pairs(at) do if type(k) == 'string' and k:sub(1, 1) ~= '_' and type(v) == 'function' then names[k] = true end end
			at = (getmetatable(at) or {}).__index
		end
		local list = {}
		for k in pairs(names) do list[#list + 1] = k end
		table.sort(list)
		for _, k in ipairs(list) do
			say('api ' .. name .. ':' .. k)
			-- Getters without arguments.
			if (k:match '^get' or k:match '^is' or k:match '^are' or k:match '^has') and not k:match 'List$' and not k:match 'Point' and not k:match 'Vector' and not k:match 'Child'
				and not k:match 'Force$' and not k:match 'Torque$' and k ~= 'isTouching' and k ~= 'getPosition' or k == 'getMaxForce' or k == 'getMaxTorque' then
				local r = { pcall(o[k], o) }
				row(name .. ':' .. k, unpack(r, 1, table.maxn(r)))
			end
		end
	end

	function tests.physics_api()
		row('meter', p.getMeter())
		p.setMeter(64)
		local w = p.newWorld(0, 9.81 * 64, true)
		local a, b, c = p.newBody(w, 100, 100, 'dynamic'), p.newBody(w, 200, 100, 'dynamic'), p.newBody(w, 0, 0)
		local fa = p.newFixture(a, p.newRectangleShape(50, 30), 2)
		local fb = p.newFixture(b, p.newCircleShape(5, 5, 20))
		p.newFixture(c, p.newChainShape(true, 0, 0, 400, 0, 400, 300, 0, 300))
		a:setUserData { 1 }
		row('data', #a:getUserData(), b:getUserData())
		methods('World', w) methods('Body', a) methods('Fixture', fa)
		local shapes = { p.newCircleShape(3), p.newCircleShape(1, 2, 3), p.newRectangleShape(10, 20), p.newRectangleShape(1, 2, 10, 20, 0.3), p.newPolygonShape(0, 0, 10, 0, 5, 12),
			p.newPolygonShape { 0, 0, 10, 0, 14, 6, 5, 12, -3, 5 }, p.newEdgeShape(0, 0, 10, 5), p.newChainShape(false, 0, 0, 5, 5, 10, 0, 20, 3), p.newChainShape(true, { 0, 0, 5, 5, 10, 0 }) }
		for i, s in ipairs(shapes) do
			methods('Shape' .. i, s)
			row('aabb', s:computeAABB(10, 20, 0.5)) row('mass', s:computeMass(1.5)) row('test', s:testPoint(10, 20, 0.5, 11, 21))
			row('ray', s:rayCast(-50, 3, 50, 4, 1, 0, 0, 0))
			if s.getPoints then row('points', s:getPoints()) end
			if s.setNextVertex then
				row('ghost', s:getNextVertex()) s:setNextVertex(3, 4) s:setPreviousVertex(5, 6) row('ghost', s:getNextVertex()) row('ghost', s:getPreviousVertex())
				s:setNextVertex() row('ghost', s:getNextVertex())
			end
			if s.getChildEdge then row('edge', s:getChildEdge(2):getPoints()) row('point', s:getPoint(2)) try('physics point', s.getPoint, s, 9) end
		end
		shapes[1]:setRadius(7) shapes[1]:setPoint(2, 3) row('circle', shapes[1]:getRadius(), shapes[1]:getPoint())
		local joints = { p.newDistanceJoint(a, b, 100, 100, 200, 100), p.newMouseJoint(a, 100, 100), p.newRevoluteJoint(a, b, 150, 100), p.newRevoluteJoint(a, b, 150, 100, 151, 101, true, 0.2),
			p.newPrismaticJoint(a, b, 100, 100, 0, 1), p.newPrismaticJoint(a, b, 100, 100, 200, 100, 1, 0, false, 0.1), p.newPulleyJoint(a, b, 100, 0, 200, 0, 100, 100, 200, 100, 1.5),
			p.newFrictionJoint(a, b, 100, 100, true), p.newWeldJoint(a, b, 150, 100), p.newWeldJoint(a, b, 150, 100, 152, 100, false, 0.4), p.newWheelJoint(a, b, 100, 100, 0, 1),
			p.newRopeJoint(a, b, 100, 100, 200, 100, 130), p.newMotorJoint(a, b), p.newMotorJoint(a, b, 0.5, true) }
		local r1, r2 = p.newRevoluteJoint(c, a, 100, 100), p.newRevoluteJoint(c, b, 200, 100)
		joints[#joints + 1] = p.newGearJoint(r1, r2, 2)
		for i, j in ipairs(joints) do
			local name = j:type() .. i
			methods(name, j)
			row('anchors', j:getAnchors()) row('force', j:getReactionForce(60)) row('torque', j:getReactionTorque(60))
			for _, k in ipairs { 'Length', 'Frequency', 'DampingRatio', 'MaxForce', 'MaxTorque', 'Ratio', 'AngularOffset', 'CorrectionFactor', 'MotorSpeed', 'MaxMotorForce', 'MaxMotorTorque', 'LowerLimit', 'UpperLimit', 'SpringFrequency', 'SpringDampingRatio', 'MaxLength' } do
				if j['set' .. k] then j['set' .. k](j, k == 'LowerLimit' and -0.25 or 0.75) row(name .. ' ' .. k, j['get' .. k](j)) end
			end
			if j.setLimits then j:setLimits(-1, 2) row('limits', j:getLimits()) try('physics limits', j.setLimits, j, 3, 1) j:setMotorEnabled(true) j:setLimitsEnabled(false) row('on', j:isMotorEnabled(), j:areLimitsEnabled()) end
			if j.setTarget then j:setTarget(5, 6) row('target', j:getTarget()) try('physics frequency', j.setFrequency, j, 0) end
			if j.setLinearOffset then j:setLinearOffset(5, 6) row('offset', j:getLinearOffset()) end
			if j.getMotorTorque then row('motor', j:getMotorTorque(60)) end
			if j.getMotorForce then row('motor', j:getMotorForce(60)) end
		end
		row('counts', w:getBodyCount(), w:getJointCount(), w:getContactCount(), #w:getBodies(), #w:getJoints(), #a:getJoints(), #a:getFixtures())
		fa:setCategory(2, 3) fa:setMask(1, 16) fa:setGroupIndex(-3)
		row('filter', fa:getFilterData()) row('category', fa:getCategory()) row('mask', fa:getMask())
		fa:setFilterData(5, 65535, 2) row('filter', fa:getFilterData())
		row('distance', p.getDistance(fa, fb)) row('ray', fa:rayCast(0, 100, 300, 100, 1)) row('box', fa:getBoundingBox()) row('test', fa:testPoint(101, 101))
		row('points', a:getWorldPoints(fa:getShape():getPoints())) row('points', a:getLocalPoints(1, 2, 3, 4)) row('point', a:getWorldPoint(1, 2)) row('vector', a:getLocalVector(1, 2))
		row('velocity', a:getLinearVelocityFromWorldPoint(1, 2)) row('velocity', a:getLinearVelocityFromLocalPoint(1, 2))
		row('same', a:getFixtures()[1] == fa, fa:getBody() == a, a:getWorld() == w, joints[1]:getBodies() == a)
		b:setMassData(1, 2, 3, 4000) row('mass', b:getMassData()) b:setMass(7) b:setInertia(900) row('mass', b:getMassData()) b:resetMassData() row('mass', b:getMassData())
		b:destroy()
		row('after', b:isDestroyed(), fb:isDestroyed(), joints[1]:isDestroyed(), r1:isDestroyed(), w:getJointCount(), w:getBodyCount())
		try('physics use', b.getX, b) try('physics use', fb.getFriction, fb)
		try('physics wrong', p.newBody, w, 0, 0, 'nothing') try('physics wrong', p.newPolygonShape, 0, 0, 1, 1) try('physics wrong', p.newPolygonShape, 0, 0, 1, 1, 2, 2) try('physics wrong', p.newChainShape, true, 0, 0)
		try('physics wrong', p.setMeter, 0) try('physics wrong', p.newFixture, a)
		w:destroy()
		row('gone', w:isDestroyed(), a:isDestroyed()) try('physics gone', w.update, w, 1)
		p.setMeter(30)
	end

	function tests.physics_run()
		p.setMeter(32)
		local rng = love.math.newRandomGenerator(7)
		local w = p.newWorld(0, 300, true)
		local ground = p.newBody(w, 400, 580, 'static')
		p.newFixture(ground, p.newRectangleShape(800, 20)):setUserData 'ground'
		p.newFixture(ground, p.newChainShape(false, -400, -300, -300, -20, 300, -20, 400, -300))
		local bodies = {}
		for i = 1, 150 do
			local b = p.newBody(w, rng:random(50, 750), rng:random(0, 400), 'dynamic')
			local s = i % 3 == 0 and p.newCircleShape(rng:random(5, 15)) or i % 3 == 1 and p.newRectangleShape(rng:random(10, 30), rng:random(10, 30)) or p.newPolygonShape(-10, 0, 10, -5, 8, 12)
			local f = p.newFixture(b, s, rng:random())
			f:setRestitution(rng:random() * 0.6) f:setFriction(rng:random()) f:setUserData(i)
			b:setAngle(rng:random() * 3) b:setAngularVelocity(rng:random() * 5) b:setBullet(i % 10 == 0)
			bodies[i] = b
		end
		for i = 1, 140, 14 do p.newRevoluteJoint(bodies[i], bodies[i + 1], bodies[i]:getX(), bodies[i]:getY(), true) p.newDistanceJoint(bodies[i + 2], bodies[i + 3], bodies[i + 2]:getX(), bodies[i + 2]:getY(), bodies[i + 3]:getPosition()) end
		local kept, begins, ends, pres, posts, total, filtered = nil, 0, 0, 0, 0, 0, 0
		w:setCallbacks(function(a, b, c)
			begins = begins + 1
			if begins % 50 == 1 then row('begin', a:getUserData(), b:getUserData(), c:getNormal()) row('at', c:getPositions()) row('kids', c:getChildren()) kept = c end
			if begins == 300 then bodies[20]:destroy() end
		end, function(a, b, c) ends = ends + 1 if ends % 50 == 1 then row('end', a:getUserData(), b:getUserData(), c:isTouching()) end end,
		function(a, b, c) pres = pres + 1 if pres % 7 == 0 then c:setEnabled(false) end if pres % 11 == 0 then c:setFriction(0.1) c:setTangentSpeed(3) c:resetRestitution() end end,
		function(a, b, c, n, t) posts = posts + 1 total = total + n end)
		w:setContactFilter(function(a, b) filtered = filtered + 1 return (tonumber(a:getUserData()) or 0) % 17 ~= 3 end)
		for step = 1, 300 do
			w:update(1 / 60)
			if step == 100 then w:setContactFilter() end
			if step == 150 then w:setCallbacks() end
			if step == 200 then bodies[1]:setType 'kinematic' bodies[1]:setLinearVelocity(20, -30) bodies[2]:setActive(false) w:translateOrigin(10, 5) end
			if step % 50 == 0 then
				for i = 1, 150, 7 do local b = bodies[i] if not b:isDestroyed() then row('body ' .. i, b:getX(), b:getY(), b:getAngle(), b:getLinearVelocity()) end end
				row('contacts', w:getContactCount(), begins, ends, pres, posts, total, filtered, kept:isDestroyed())
				local n = 0
				for _, c in ipairs(w:getContacts()) do if c:isTouching() then n = n + 1 end end
				row('touching', n)
				local hits = {}
				w:rayCast(0, 500, 800, 520, function(f, x, y, nx, ny, t) hits[#hits + 1] = full(f:getUserData(), x, y, nx, ny, t) return 1 end)
				row('hits', table.concat(hits, '; '))
				local q = 0
				w:queryBoundingBox(300, 300, 500, 600, function(f) q = q + 1 return q < 20 end)
				row('query', q)
			end
		end
		try('physics locked', function()
			w:setCallbacks(function() p.newBody(w, 0, 0) end)
			p.newFixture(p.newBody(w, 400, 100, 'dynamic'), p.newCircleShape(5)) p.newFixture(p.newBody(w, 401, 100, 'dynamic'), p.newCircleShape(5))
			w:update(0.1)
		end)
		p.setMeter(30)
	end
end
