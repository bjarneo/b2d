// The C interface to Box2D that lua/physics.lua calls. Each line that starts
// with API is declared to Lua by tools/gen.lua. Lengths are scaled here, in
// 32-bit floats, as LÖVE does it, so that both give the same numbers.
#include <Box2D/Box2D.h>
#include <lua.hpp>
#include <new>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cstdint>

#define API

struct Failure { const char *test; };
static thread_local char failure[256];
[[noreturn]] __attribute__((cold, noinline)) void b2Fail(const char *test) { throw Failure{test}; }

static __attribute__((cold, noinline)) void note(const Failure &f) { snprintf(failure, sizeof failure, "Box2D assertion failed: %s", f.test); }
// Run f; 1 if Box2D refused it.
template <class F> static inline int guard(F f) { try { f(); return 0; } catch (const Failure &x) { note(x); return 1; } }
template <class T, class F> static inline T *make(F f) { try { return f(); } catch (const Failure &x) { note(x); return nullptr; } }

static float meter = 30.0f;
static inline float down(float v) { return v / meter; }
static inline float up(float v) { return v * meter; }
static inline b2Vec2 down(float x, float y) { return b2Vec2(x / meter, y / meter); }
static inline void put(float *o, b2Vec2 v) { o[0] = v.x * meter; o[1] = v.y * meter; }
static inline void put(float *o, const b2AABB &b) { put(o, b.lowerBound); put(o + 2, b.upperBound); }

// What the world calls in Lua, as places in the table that stays on the stack.
enum { FIXTURES = 1, CONTACT, BEGIN, END, PRE, POST, FILTER };

struct Slot { b2Contact *contact; int32 gen; int32 next; };

struct B2dWorld final : b2ContactListener, b2ContactFilter, b2DestructionListener {
	// lua/physics.lua reads these fields: see its cdef.
	struct Head { Slot *slots; int32 slot_count; int32 dead_count; int32 *dead; } *head;
	b2World *world;
	b2Body *ground;
	Head h;
	int32 room, slot_free, dead_room;
	lua_State *L;
	int calls;

	B2dWorld(b2Vec2 g, bool sleep) : head(&h), room(0), slot_free(0), dead_room(0), L(nullptr), calls(0) {
		memset(&h, 0, sizeof h);
		world = new b2World(g);
		world->SetAllowSleeping(sleep);
		world->SetContactListener(this);
		world->SetContactFilter(this);
		world->SetDestructionListener(this);
		b2BodyDef def;
		ground = world->CreateBody(&def);
	}
	~B2dWorld() {
		world->SetContactListener(nullptr);
		world->SetDestructionListener(nullptr);
		delete world;
		b2Free(h.slots);
		b2Free(h.dead);
	}

	int slot(b2Contact *c) {
		if (c->m_slot) return c->m_slot;
		int32 i = slot_free;
		if (i) slot_free = h.slots[i].next;
		else {
			if (h.slot_count + 1 >= room) {
				room = room ? room * 2 : 64;
				h.slots = (Slot *)realloc(h.slots, room * sizeof(Slot));
			}
			i = ++h.slot_count;
			h.slots[i].gen = 0;
		}
		h.slots[i].contact = c;
		return c->m_slot = i;
	}
	void Gone(b2Contact *c) override {
		int32 i = c->m_slot;
		h.slots[i].contact = nullptr;
		h.slots[i].gen++;
		h.slots[i].next = slot_free;
		slot_free = i;
		c->m_slot = 0;
	}
	void bury(int32 id) {
		if (h.dead_count == dead_room) {
			dead_room = dead_room ? dead_room * 2 : 64;
			h.dead = (int32 *)realloc(h.dead, dead_room * sizeof(int32));
		}
		h.dead[h.dead_count++] = id;
	}
	void SayGoodbye(b2Fixture *f) override { bury((int32)(intptr_t)f->GetUserData()); }
	void SayGoodbye(b2Joint *j) override { bury(-(int32)(intptr_t)j->GetUserData()); }

	void push(b2Fixture *f) { lua_rawgeti(L, 1, FIXTURES); lua_rawgeti(L, -1, (int)(intptr_t)f->GetUserData()); lua_remove(L, -2); }
	void push(b2Contact *c) {
		int i = slot(c);
		lua_rawgeti(L, 1, CONTACT);
		lua_pushinteger(L, i);
		lua_pushinteger(L, h.slots[i].gen);
		lua_call(L, 2, 1);
	}
	inline bool wants(int which) const { return calls & (1 << which); }
	void call(int which, b2Contact *c, const b2ContactImpulse *impulse) {
		luaL_checkstack(L, 16, "physics");
		lua_rawgeti(L, 1, which);
		if (lua_isnil(L, -1)) { lua_pop(L, 1); return; }
		push(c->GetFixtureA());
		push(c->GetFixtureB());
		push(c);
		int args = 3;
		if (impulse) for (int i = 0; i < impulse->count; i++, args += 2) {
			lua_pushnumber(L, up(impulse->normalImpulses[i]));
			lua_pushnumber(L, up(impulse->tangentImpulses[i]));
		}
		lua_call(L, args, 0);
	}
	void BeginContact(b2Contact *c) override { if (wants(BEGIN)) call(BEGIN, c, nullptr); }
	void EndContact(b2Contact *c) override {
		if (wants(END)) call(END, c, nullptr);
		if (c->m_slot) Gone(c);
	}
	void PreSolve(b2Contact *c, const b2Manifold *) override { if (wants(PRE)) call(PRE, c, nullptr); }
	void PostSolve(b2Contact *c, const b2ContactImpulse *i) override { if (wants(POST)) call(POST, c, i); }
	bool ShouldCollide(b2Fixture *a, b2Fixture *b) override {
		const b2Filter &p = a->GetFilterData(), &q = b->GetFilterData();
		if (p.groupIndex != 0 && p.groupIndex == q.groupIndex) return p.groupIndex > 0;
		if ((p.maskBits & q.categoryBits) == 0 || (q.maskBits & p.categoryBits) == 0) return false;
		if (!wants(FILTER)) return true;
		luaL_checkstack(L, 16, "physics");
		lua_rawgeti(L, 1, FILTER);
		if (lua_isnil(L, -1)) { lua_pop(L, 1); return true; }
		push(a);
		push(b);
		lua_call(L, 2, 1);
		bool yes = lua_toboolean(L, -1);
		lua_pop(L, 1);
		return yes;
	}
	// A gear holds on to its two joints, so it has to go before them.
	void drop_gears(b2Joint *j) {
		if (j->GetType() != e_revoluteJoint && j->GetType() != e_prismaticJoint) return;
		for (b2Joint *g = world->GetJointList(); g;) {
			b2Joint *next = g->GetNext();
			if (g->GetType() == e_gearJoint && (((b2GearJoint *)g)->GetJoint1() == j || ((b2GearJoint *)g)->GetJoint2() == j)) {
				SayGoodbye(g);
				world->DestroyJoint(g);
			}
			g = next;
		}
	}
	void drop_gears(b2Body *b) {
		for (;;) {
			int before = world->GetJointCount();
			for (b2JointEdge *e = b->GetJointList(); e; e = e->next) {
				drop_gears(e->joint);
				if (world->GetJointCount() != before) break;
			}
			if (world->GetJointCount() == before) return;
		}
	}
};
static inline B2dWorld *owner(b2World *w) { return static_cast<B2dWorld *>(w->GetContactManager().m_contactListener); }

extern "C" {

API const char *failure_text(void) { return failure; }
API void set_meter(float v) { meter = v; }
API float get_meter(void) { return meter; }

// Worlds.
API B2dWorld *world_new(float gx, float gy, bool sleep) { return new B2dWorld(down(gx, gy), sleep); }
API B2dWorld::Head *world_head(B2dWorld *w) { return w->head; }
// A game set callbacks while the world runs.
API void world_calls(B2dWorld *w, int calls) { w->calls = calls; }
API void world_free(B2dWorld *w) { delete w; }
API int world_step(B2dWorld *w, float dt, int velocity, int position) { return guard([&] { w->world->Step(dt, velocity, position); }); }
API void world_set_gravity(B2dWorld *w, float x, float y) { w->world->SetGravity(down(x, y)); }
API void world_gravity(B2dWorld *w, float *o) { put(o, w->world->GetGravity()); }
API int world_shift(B2dWorld *w, float x, float y) { return guard([&] { w->world->ShiftOrigin(down(x, y)); }); }
API void world_set_sleep(B2dWorld *w, bool on) { w->world->SetAllowSleeping(on); }
API bool world_sleep(B2dWorld *w) { return w->world->GetAllowSleeping(); }
API bool world_locked(B2dWorld *w) { return w->world->IsLocked(); }
API int world_count(B2dWorld *w, int kind) { return kind == 0 ? w->world->GetBodyCount() - 1 : kind == 1 ? w->world->GetJointCount() : w->world->GetContactCount(); }
// The numbers of all bodies, joints or contacts; at most `room` are written, all are counted.
API int world_list(B2dWorld *w, int kind, int *o, int room) {
	int n = 0;
	auto add = [&](int id) { if (n < room) o[n] = id; n++; };
	if (kind == 0) { for (b2Body *b = w->world->GetBodyList(); b; b = b->GetNext()) if (b != w->ground) add((int)(intptr_t)b->GetUserData()); }
	else if (kind == 1) { for (b2Joint *j = w->world->GetJointList(); j; j = j->GetNext()) add((int)(intptr_t)j->GetUserData()); }
	else for (b2Contact *c = w->world->GetContactList(); c; c = c->GetNext()) add(w->slot(c));
	return n;
}

// Bodies.
API b2Body *body_new(B2dWorld *w, float x, float y, int type, int id) {
	return make<b2Body>([&] {
		b2BodyDef def;
		def.position = down(x, y);
		def.userData = (void *)(intptr_t)id;
		b2Body *b = w->world->CreateBody(&def);
		b->SetType((b2BodyType)type);
		return b;
	});
}
API int body_free(b2Body *b) { return guard([&] { B2dWorld *w = owner(b->GetWorld()); w->drop_gears(b); w->world->DestroyBody(b); }); }
API float body_x(b2Body *b) { return up(b->GetPosition().x); }
API float body_y(b2Body *b) { return up(b->GetPosition().y); }
API float body_angle(b2Body *b) { return b->GetAngle(); }
API void body_velocity(b2Body *b, float *o) { put(o, b->GetLinearVelocity()); }
API void body_world_center(b2Body *b, float *o) { put(o, b->GetWorldCenter()); }
API void body_local_center(b2Body *b, float *o) { put(o, b->GetLocalCenter()); }
API float body_spin(b2Body *b) { return b->GetAngularVelocity(); }
API float body_mass(b2Body *b) { return b->GetMass(); }
API float body_inertia(b2Body *b) { return up(up(b->GetInertia())); }
API void body_mass_data(b2Body *b, float *o) { b2MassData d; b->GetMassData(&d); put(o, d.center); o[2] = d.mass; o[3] = up(up(d.I)); }
API float body_angular_damping(b2Body *b) { return b->GetAngularDamping(); }
API float body_linear_damping(b2Body *b) { return b->GetLinearDamping(); }
API float body_gravity_scale(b2Body *b) { return b->GetGravityScale(); }
API int body_type(b2Body *b) { return b->GetType(); }
API void body_impulse(b2Body *b, float x, float y, bool wake) { b->ApplyLinearImpulse(down(x, y), b->GetWorldCenter(), wake); }
API void body_impulse_at(b2Body *b, float x, float y, float px, float py, bool wake) { b->ApplyLinearImpulse(down(x, y), down(px, py), wake); }
API void body_angular_impulse(b2Body *b, float v, bool wake) { b->ApplyAngularImpulse(down(down(v)), wake); }
API void body_torque(b2Body *b, float v, bool wake) { b->ApplyTorque(down(down(v)), wake); }
API void body_force(b2Body *b, float x, float y, bool wake) { b->ApplyForceToCenter(down(x, y), wake); }
API void body_force_at(b2Body *b, float x, float y, float px, float py, bool wake) { b->ApplyForce(down(x, y), down(px, py), wake); }
API int body_set_x(b2Body *b, float x) { return guard([&] { b->SetTransform(down(x, body_y(b)), b->GetAngle()); }); }
API int body_set_y(b2Body *b, float y) { return guard([&] { b->SetTransform(down(body_x(b), y), b->GetAngle()); }); }
API int body_set_position(b2Body *b, float x, float y) { return guard([&] { b->SetTransform(down(x, y), b->GetAngle()); }); }
API int body_set_angle(b2Body *b, float a) { return guard([&] { b->SetTransform(b->GetPosition(), a); }); }
API void body_set_velocity(b2Body *b, float x, float y) { b->SetLinearVelocity(down(x, y)); }
API void body_set_spin(b2Body *b, float v) { b->SetAngularVelocity(v); }
API int body_reset_mass(b2Body *b) { return guard([&] { b->ResetMassData(); }); }
API int body_set_mass_data(b2Body *b, float x, float y, float m, float i) { return guard([&] { b2MassData d; d.center = down(x, y); d.mass = m; d.I = down(down(i)); b->SetMassData(&d); }); }
API int body_set_mass(b2Body *b, float m) { return guard([&] { b2MassData d; b->GetMassData(&d); d.mass = m; b->SetMassData(&d); }); }
API int body_set_inertia(b2Body *b, float i) { return guard([&] { b2MassData d; d.center = b->GetLocalCenter(); d.mass = b->GetMass(); d.I = down(down(i)); b->SetMassData(&d); }); }
API void body_set_angular_damping(b2Body *b, float v) { b->SetAngularDamping(v); }
API void body_set_linear_damping(b2Body *b, float v) { b->SetLinearDamping(v); }
API void body_set_gravity_scale(b2Body *b, float v) { b->SetGravityScale(v); }
API int body_set_type(b2Body *b, int type) { return guard([&] { b->SetType((b2BodyType)type); }); }
API int body_set_active(b2Body *b, bool on) { return guard([&] { b->SetActive(on); }); }
// Change points or vectors in place, from the body's space to the world's or back.
API void body_points(b2Body *b, int how, float *p, int n) {
	for (int i = 0; i < n; i++, p += 2) {
		b2Vec2 v = down(p[0], p[1]);
		put(p, how == 0 ? b->GetWorldPoint(v) : how == 1 ? b->GetLocalPoint(v) : how == 2 ? b->GetWorldVector(v) : how == 3 ? b->GetLocalVector(v)
			: how == 4 ? b->GetLinearVelocityFromWorldPoint(v) : b->GetLinearVelocityFromLocalPoint(v));
	}
}
API bool body_is(b2Body *b, int what) { return what == 0 ? b->IsBullet() : what == 1 ? b->IsActive() : what == 2 ? b->IsAwake() : what == 3 ? b->IsSleepingAllowed() : b->IsFixedRotation(); }
API void body_set_bullet(b2Body *b, bool on) { b->SetBullet(on); }
API void body_set_awake(b2Body *b, bool on) { b->SetAwake(on); }
API void body_set_sleep(b2Body *b, bool on) { b->SetSleepingAllowed(on); }
API int body_set_fixed(b2Body *b, bool on) { return guard([&] { b->SetFixedRotation(on); }); }
API bool body_touching(b2Body *b, b2Body *other) {
	for (const b2ContactEdge *e = b->GetContactList(); e; e = e->next) if (e->other == other && e->contact && e->contact->IsTouching()) return true;
	return false;
}
API int body_list(b2Body *b, int kind, int *o, int room) {
	int n = 0;
	auto add = [&](int id) { if (n < room) o[n] = id; n++; };
	if (kind == 0) { for (b2Fixture *f = b->GetFixtureList(); f; f = f->GetNext()) add((int)(intptr_t)f->GetUserData()); }
	else if (kind == 1) { for (b2JointEdge *e = b->GetJointList(); e; e = e->next) add((int)(intptr_t)e->joint->GetUserData()); }
	else { B2dWorld *w = owner(b->GetWorld()); for (b2ContactEdge *e = b->GetContactList(); e; e = e->next) add(w->slot(e->contact)); }
	return n;
}

// Shapes.
API b2Shape *shape_circle(float x, float y, float r) { b2CircleShape *s = new b2CircleShape(); s->m_p = down(x, y); s->m_radius = down(r); return s; }
API b2Shape *shape_box(float x, float y, float w, float h, float a) { b2PolygonShape *s = new b2PolygonShape(); s->SetAsBox(down(w / 2.0f), down(h / 2.0f), down(x, y), a); return s; }
API b2Shape *shape_edge(float x1, float y1, float x2, float y2) { b2EdgeShape *s = new b2EdgeShape(); s->Set(down(x1, y1), down(x2, y2)); return s; }
API b2Shape *shape_polygon(const float *p, int n) {
	return make<b2Shape>([&]() -> b2Shape * {
		b2Vec2 v[b2_maxPolygonVertices];
		for (int i = 0; i < n; i++) v[i] = down(p[i * 2], p[i * 2 + 1]);
		b2PolygonShape s;
		s.Set(v, n);
		return new b2PolygonShape(s);
	});
}
API b2Shape *shape_chain(float *p, int n, bool loop) {
	b2ChainShape *s = new b2ChainShape();
	static_assert(sizeof(b2Vec2) == 8, "b2Vec2 is two floats");
	for (int i = 0; i < n * 2; i++) p[i] = down(p[i]);
	if (guard([&] { if (loop) s->CreateLoop((b2Vec2 *)p, n); else s->CreateChain((b2Vec2 *)p, n); })) { delete s; return nullptr; }
	return s;
}
API void shape_free(b2Shape *s) { delete s; }
API int shape_type(b2Shape *s) { return s->GetType(); }
API float shape_radius(b2Shape *s) { return up(s->m_radius); }
API int shape_children(b2Shape *s) { return s->GetChildCount(); }
API bool shape_test(b2Shape *s, float x, float y, float r, float px, float py) { return s->TestPoint(b2Transform(down(x, y), b2Rot(r)), down(px, py)); }
// 0 is a miss, 1 a hit, 2 a failure.
API int shape_ray(b2Shape *s, float x1, float y1, float x2, float y2, float most, float x, float y, float r, int child, float *o) {
	int hit = 0;
	if (guard([&] {
		b2RayCastInput in;
		in.p1 = down(x1, y1);
		in.p2 = down(x2, y2);
		in.maxFraction = most;
		b2RayCastOutput out;
		if (s->RayCast(&out, in, b2Transform(down(x, y), b2Rot(r)), child)) { o[0] = out.normal.x; o[1] = out.normal.y; o[2] = out.fraction; hit = 1; }
	})) return 2;
	return hit;
}
API int shape_aabb(b2Shape *s, float x, float y, float r, int child, float *o) { return guard([&] { b2AABB b; s->ComputeAABB(&b, b2Transform(down(x, y), b2Rot(r)), child); put(o, b); }); }
API int shape_mass(b2Shape *s, float density, float *o) { return guard([&] { b2MassData d; s->ComputeMass(&d, density); put(o, d.center); o[2] = d.mass; o[3] = up(up(d.I)); }); }
API void circle_set_radius(b2Shape *s, float r) { s->m_radius = down(r); }
API void circle_point(b2Shape *s, float *o) { put(o, ((b2CircleShape *)s)->m_p); }
API void circle_set_point(b2Shape *s, float x, float y) { ((b2CircleShape *)s)->m_p = down(x, y); }
API int polygon_points(b2Shape *s, float *o) { b2PolygonShape *p = (b2PolygonShape *)s; for (int i = 0; i < p->m_count; i++) put(o + i * 2, p->m_vertices[i]); return p->m_count; }
API bool polygon_valid(b2Shape *s) { return ((b2PolygonShape *)s)->Validate(); }
API void edge_points(b2Shape *s, float *o) { put(o, ((b2EdgeShape *)s)->m_vertex1); put(o + 2, ((b2EdgeShape *)s)->m_vertex2); }
// The neighbour before (0) or after (1) an edge or a chain.
API bool ghost(b2Shape *s, int after, float *o) {
	if (s->GetType() == b2Shape::e_edge) {
		b2EdgeShape *e = (b2EdgeShape *)s;
		put(o, after ? e->m_vertex3 : e->m_vertex0);
		return after ? e->m_hasVertex3 : e->m_hasVertex0;
	}
	b2ChainShape *c = (b2ChainShape *)s;
	bool has = after ? c->m_hasNextVertex : c->m_hasPrevVertex;
	if (has) put(o, after ? c->m_nextVertex : c->m_prevVertex);
	return has;
}
API void set_ghost(b2Shape *s, int after, bool has, float x, float y) {
	if (s->GetType() == b2Shape::e_edge) {
		b2EdgeShape *e = (b2EdgeShape *)s;
		if (after) { if (has) e->m_vertex3 = down(x, y); e->m_hasVertex3 = has; } else { if (has) e->m_vertex0 = down(x, y); e->m_hasVertex0 = has; }
		return;
	}
	b2ChainShape *c = (b2ChainShape *)s;
	if (after) { if (has) c->SetNextVertex(down(x, y)); else c->m_hasNextVertex = false; }
	else { if (has) c->SetPrevVertex(down(x, y)); else c->m_hasPrevVertex = false; }
}
API b2Shape *chain_edge(b2Shape *s, int i) { return make<b2Shape>([&]() -> b2Shape * { b2EdgeShape e; ((b2ChainShape *)s)->GetChildEdge(&e, i); return new b2EdgeShape(e); }); }
API int chain_count(b2Shape *s) { return ((b2ChainShape *)s)->m_count; }
API void chain_point(b2Shape *s, int i, float *o) { put(o, ((b2ChainShape *)s)->m_vertices[i]); }

// Fixtures.
API b2Fixture *fixture_new(b2Body *b, b2Shape *s, float density, int id) {
	return make<b2Fixture>([&] {
		b2FixtureDef def;
		def.shape = s;
		def.userData = (void *)(intptr_t)id;
		def.density = density;
		return b->CreateFixture(&def);
	});
}
API int fixture_free(b2Fixture *f) { return guard([&] { f->GetBody()->DestroyFixture(f); }); }
API b2Shape *fixture_shape(b2Fixture *f) { return f->GetShape(); }
API float fixture_friction(b2Fixture *f) { return f->GetFriction(); }
API float fixture_restitution(b2Fixture *f) { return f->GetRestitution(); }
API float fixture_density(b2Fixture *f) { return f->GetDensity(); }
API bool fixture_sensor(b2Fixture *f) { return f->IsSensor(); }
API void fixture_set_friction(b2Fixture *f, float v) { f->SetFriction(v); }
API void fixture_set_restitution(b2Fixture *f, float v) { f->SetRestitution(v); }
API int fixture_set_density(b2Fixture *f, float v) { return guard([&] { f->SetDensity(v); }); }
API void fixture_set_sensor(b2Fixture *f, bool on) { f->SetSensor(on); }
API bool fixture_test(b2Fixture *f, float x, float y) { return f->TestPoint(down(x, y)); }
API int fixture_ray(b2Fixture *f, float x1, float y1, float x2, float y2, float most, int child, float *o) {
	int hit = 0;
	if (guard([&] {
		b2RayCastInput in;
		in.p1 = down(x1, y1);
		in.p2 = down(x2, y2);
		in.maxFraction = most;
		b2RayCastOutput out;
		if (f->RayCast(&out, in, child)) { o[0] = out.normal.x; o[1] = out.normal.y; o[2] = out.fraction; hit = 1; }
	})) return 2;
	return hit;
}
API int fixture_aabb(b2Fixture *f, int child, float *o) { return guard([&] { put(o, f->GetAABB(child)); }); }
API void fixture_mass(b2Fixture *f, float *o) { b2MassData d; f->GetMassData(&d); put(o, d.center); o[2] = d.mass; o[3] = d.I; }
API int fixture_filter(b2Fixture *f, int which) { const b2Filter &d = f->GetFilterData(); return which == 0 ? d.categoryBits : which == 1 ? d.maskBits : d.groupIndex; }
API void fixture_set_filter(b2Fixture *f, int category, int mask, int group) { b2Filter d; d.categoryBits = (uint16)category; d.maskBits = (uint16)mask; d.groupIndex = (int16)group; f->SetFilterData(d); }
API int distance(b2Fixture *a, b2Fixture *b, float *o) {
	return guard([&] {
		b2DistanceInput in;
		b2DistanceOutput out;
		b2SimplexCache cache;
		cache.count = 0;
		in.proxyA.Set(a->GetShape(), 0);
		in.proxyB.Set(b->GetShape(), 0);
		in.transformA = a->GetBody()->GetTransform();
		in.transformB = b->GetBody()->GetTransform();
		in.useRadii = true;
		b2Distance(&out, &cache, &in);
		o[0] = up(out.distance);
		put(o + 1, out.pointA);
		put(o + 3, out.pointB);
	});
}

// Contacts.
API int contact_positions(b2Contact *c, float *o) {
	b2WorldManifold m;
	c->GetWorldManifold(&m);
	int n = c->GetManifold()->pointCount;
	for (int i = 0; i < n; i++) put(o + i * 2, m.points[i]);
	return n;
}
API void contact_normal(b2Contact *c, float *o) { b2WorldManifold m; m.normal.SetZero(); c->GetWorldManifold(&m); o[0] = m.normal.x; o[1] = m.normal.y; }
API float contact_get(b2Contact *c, int what) { return what == 0 ? c->GetFriction() : what == 1 ? c->GetRestitution() : c->GetTangentSpeed(); }
API void contact_set(b2Contact *c, int what, float v) { if (what == 0) c->SetFriction(v); else if (what == 1) c->SetRestitution(v); else c->SetTangentSpeed(v); }
API void contact_reset(b2Contact *c, int what) { if (what == 0) c->ResetFriction(); else c->ResetRestitution(); }
API bool contact_enabled(b2Contact *c) { return c->IsEnabled(); }
API void contact_set_enabled(b2Contact *c, bool on) { c->SetEnabled(on); }
API bool contact_touching(b2Contact *c) { return c->IsTouching(); }
API int contact_child(b2Contact *c, int second) { return second ? c->GetChildIndexB() : c->GetChildIndexA(); }
API int contact_fixture(b2Contact *c, int second) { return (int)(intptr_t)(second ? c->GetFixtureB() : c->GetFixtureA())->GetUserData(); }

// Joints. `p` holds the numbers that LÖVE's function takes, `angle` is null when it was not given.
API b2Joint *joint_new(B2dWorld *w, int type, b2Body *a, b2Body *b, const float *p, bool collide, const float *angle, int id) {
	return make<b2Joint>([&]() -> b2Joint * {
		void *user = (void *)(intptr_t)id;
		auto add = [&](b2JointDef &d) { d.collideConnected = collide; d.userData = user; return w->world->CreateJoint(&d); };
		switch (type) {
		case e_distanceJoint: { b2DistanceJointDef d; d.Initialize(a, b, down(p[0], p[1]), down(p[2], p[3])); return add(d); }
		case e_revoluteJoint: {
			b2RevoluteJointDef d;
			d.Initialize(a, b, down(p[0], p[1]));
			d.localAnchorB = b->GetLocalPoint(down(p[2], p[3]));
			if (angle) d.referenceAngle = *angle;
			return add(d);
		}
		case e_prismaticJoint: {
			b2PrismaticJointDef d;
			d.Initialize(a, b, down(p[0], p[1]), b2Vec2(p[4], p[5]));
			d.localAnchorB = b->GetLocalPoint(down(p[2], p[3]));
			d.lowerTranslation = 0.0f;
			d.upperTranslation = 100.0f;
			d.enableLimit = true;
			if (angle) d.referenceAngle = *angle;
			return add(d);
		}
		case e_wheelJoint: {
			b2WheelJointDef d;
			d.Initialize(a, b, down(p[0], p[1]), b2Vec2(p[4], p[5]));
			d.localAnchorB = b->GetLocalPoint(down(p[2], p[3]));
			return add(d);
		}
		case e_weldJoint: {
			b2WeldJointDef d;
			d.Initialize(a, b, down(p[0], p[1]));
			d.localAnchorB = b->GetLocalPoint(down(p[2], p[3]));
			if (angle) d.referenceAngle = *angle;
			return add(d);
		}
		case e_frictionJoint: {
			b2FrictionJointDef d;
			d.Initialize(a, b, down(p[0], p[1]));
			d.localAnchorB = b->GetLocalPoint(down(p[2], p[3]));
			return add(d);
		}
		case e_pulleyJoint: { b2PulleyJointDef d; d.Initialize(a, b, down(p[0], p[1]), down(p[2], p[3]), down(p[4], p[5]), down(p[6], p[7]), p[8]); return add(d); }
		case e_ropeJoint: {
			b2RopeJointDef d;
			d.bodyA = a;
			d.bodyB = b;
			float q[4] = { p[0], p[1], p[2], p[3] };
			body_points(a, 1, q, 1);
			body_points(b, 1, q + 2, 1);
			d.localAnchorA = down(q[0], q[1]);
			d.localAnchorB = down(q[2], q[3]);
			d.maxLength = down(p[4]);
			return add(d);
		}
		case e_motorJoint: { b2MotorJointDef d; d.Initialize(a, b); if (angle) d.correctionFactor = *angle; return add(d); }
		default: {
			b2MouseJointDef d;
			d.bodyA = w->ground;
			d.bodyB = b;
			d.maxForce = 1000.0f * b->GetMass();
			d.target = down(p[0], p[1]);
			d.userData = user;
			return w->world->CreateJoint(&d);
		}
		}
	});
}
API b2Joint *joint_gear(B2dWorld *w, b2Joint *one, b2Joint *two, b2Body *a, b2Body *b, float ratio, bool collide, int id) {
	return make<b2Joint>([&] {
		b2GearJointDef d;
		d.joint1 = one;
		d.joint2 = two;
		d.bodyA = a;
		d.bodyB = b;
		d.ratio = ratio;
		d.collideConnected = collide;
		d.userData = (void *)(intptr_t)id;
		return w->world->CreateJoint(&d);
	});
}
API int joint_free(B2dWorld *w, b2Joint *j) { return guard([&] { w->drop_gears(j); w->world->DestroyJoint(j); }); }
API void joint_anchors(b2Joint *j, float *o) { put(o, j->GetAnchorA()); put(o + 2, j->GetAnchorB()); }
API void joint_force(b2Joint *j, float dt, float *o) { put(o, j->GetReactionForce(dt)); }
API float joint_torque(b2Joint *j, float dt) { return up(up(j->GetReactionTorque(dt))); }
API bool joint_collide(b2Joint *j) { return j->GetCollideConnected(); }

#define GET(name, T, value) API float name(b2Joint *joint) { T *j = (T *)joint; return value; }
#define SET(name, T, action) API int name(b2Joint *joint, float v) { T *j = (T *)joint; return guard([&] { action; }); }
}
#include "joints.h"

// The calls that may run the game's Lua: they are ordinary Lua functions, since
// LuaJIT must not be inside compiled code when Lua is called back.
struct Scope {
	B2dWorld *w;
	lua_State *L;
	int calls;
	Scope(B2dWorld *w, lua_State *l) : w(w), L(w->L), calls(w->calls) {
		w->L = l;
		w->calls = 0;
		for (int i = BEGIN; i <= FILTER; i++) {
			lua_rawgeti(l, 1, i);
			if (!lua_isnil(l, -1)) w->calls |= 1 << i;
			lua_pop(l, 1);
		}
	}
	~Scope() { w->L = L; w->calls = calls; }
};
template <class T> static T *at(lua_State *L, int i) { return *(T **)lua_topointer(L, i); }

// step(callbacks, world, dt, velocity, position)
static int l_step(lua_State *L) {
	B2dWorld *w = at<B2dWorld>(L, 2);
	Scope scope(w, L);
	float dt = (float)lua_tonumber(L, 3);
	int velocity = (int)lua_tointeger(L, 4), position = (int)lua_tointeger(L, 5);
	lua_pushinteger(L, guard([&] { w->world->Step(dt, velocity, position); }));
	return 1;
}
// change(callbacks, world, what, object, x, y): the changes that make or end contacts.
static int l_change(lua_State *L) {
	B2dWorld *w = at<B2dWorld>(L, 2);
	Scope scope(w, L);
	int what = (int)lua_tointeger(L, 3);
	float x = (float)lua_tonumber(L, 5), y = (float)lua_tonumber(L, 6);
	int bad = 0;
	switch (what) {
	case 1: bad = body_free(at<b2Body>(L, 4)); break;
	case 2: bad = fixture_free(at<b2Fixture>(L, 4)); break;
	case 3: bad = body_set_type(at<b2Body>(L, 4), (int)x); break;
	case 4: bad = body_set_active(at<b2Body>(L, 4), x != 0); break;
	case 5: bad = body_set_position(at<b2Body>(L, 4), x, y); break;
	case 6: bad = body_set_angle(at<b2Body>(L, 4), x); break;
	case 7: bad = body_set_x(at<b2Body>(L, 4), x); break;
	case 8: bad = body_set_y(at<b2Body>(L, 4), x); break;
	}
	lua_pushinteger(L, bad);
	return 1;
}
// query(fixtures, world, function, x1, y1, x2, y2)
static int l_query(lua_State *L) {
	struct Query final : b2QueryCallback {
		lua_State *L;
		bool ReportFixture(b2Fixture *f) override {
			lua_pushvalue(L, 3);
			lua_rawgeti(L, 1, (int)(intptr_t)f->GetUserData());
			lua_call(L, 1, 1);
			bool more = lua_toboolean(L, -1);
			lua_pop(L, 1);
			return more;
		}
	} q;
	q.L = L;
	B2dWorld *w = at<B2dWorld>(L, 2);
	b2AABB box;
	box.lowerBound = down((float)lua_tonumber(L, 4), (float)lua_tonumber(L, 5));
	box.upperBound = down((float)lua_tonumber(L, 6), (float)lua_tonumber(L, 7));
	lua_pushinteger(L, guard([&] { w->world->QueryAABB(&q, box); }));
	return 1;
}
// ray(fixtures, world, function, x1, y1, x2, y2)
static int l_ray(lua_State *L) {
	struct Ray final : b2RayCastCallback {
		lua_State *L;
		float32 ReportFixture(b2Fixture *f, const b2Vec2 &p, const b2Vec2 &n, float32 fraction) override {
			lua_pushvalue(L, 3);
			lua_rawgeti(L, 1, (int)(intptr_t)f->GetUserData());
			lua_pushnumber(L, up(p.x));
			lua_pushnumber(L, up(p.y));
			lua_pushnumber(L, n.x);
			lua_pushnumber(L, n.y);
			lua_pushnumber(L, fraction);
			lua_call(L, 6, 1);
			if (!lua_isnumber(L, -1)) luaL_error(L, "Raycast callback didn't return a number!");
			float32 next = (float32)lua_tonumber(L, -1);
			lua_pop(L, 1);
			return next;
		}
	} r;
	r.L = L;
	B2dWorld *w = at<B2dWorld>(L, 2);
	b2Vec2 a = down((float)lua_tonumber(L, 4), (float)lua_tonumber(L, 5)), b = down((float)lua_tonumber(L, 6), (float)lua_tonumber(L, 7));
	lua_pushinteger(L, guard([&] { w->world->RayCast(&r, a, b); }));
	return 1;
}

#include "physics_table.h"

/// Leave a table with the functions above on the stack of a new Lua state.
extern "C" void b2d_physics_open(lua_State *L) {
	lua_createtable(L, 0, 5);
	lua_pushnumber(L, (double)(uintptr_t)table);
	lua_setfield(L, -2, "table");
	lua_pushcfunction(L, l_step);
	lua_setfield(L, -2, "step");
	lua_pushcfunction(L, l_change);
	lua_setfield(L, -2, "change");
	lua_pushcfunction(L, l_query);
	lua_setfield(L, -2, "query");
	lua_pushcfunction(L, l_ray);
	lua_setfield(L, -2, "ray");
}
