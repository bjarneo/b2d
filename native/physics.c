/* Box2D for b2d: ids are whole numbers, and events are copied out in one go. */
#include "box2d/box2d.h"
#include <stdint.h>
#include <string.h>

typedef struct { unsigned kind, sensor, still, bullet; float angle, density, friction, bounce, drag, spin_drag, gravity; unsigned group, hits; } Solid;
typedef struct { unsigned at; float x, y, angle; } Move;
typedef struct { unsigned a, b; float x, y, speed; } Touch;
typedef struct { unsigned at; float x, y, nx, ny; } Seen;

static b2WorldId world_of(unsigned id) { return b2LoadWorldId(id); }
static unsigned index_of(b2BodyId b) { return (unsigned)(uint64_t)b2Body_GetUserData(b); }

unsigned b2d_world(float gx, float gy, int cores) {
	b2SetLengthUnitsPerMeter(64.0f);
	b2WorldDef d = b2DefaultWorldDef();
	d.gravity = (b2Vec2){ gx, gy };
#ifdef __wasm__
	cores = 1;
#endif
	d.workerCount = cores;
	return b2StoreWorldId(b2CreateWorld(&d));
}
void b2d_world_done(unsigned w) { b2DestroyWorld(world_of(w)); }
void b2d_gravity(unsigned w, float x, float y) { b2World_SetGravity(world_of(w), (b2Vec2){ x, y }); }

uint64_t b2d_body(unsigned w, float x, float y, unsigned at, const Solid *s) {
	b2BodyDef d = b2DefaultBodyDef();
	d.type = s->kind == 0 ? b2_dynamicBody : s->kind == 1 ? b2_staticBody : b2_kinematicBody;
	d.position = (b2Pos){ x, y };
	d.rotation = b2MakeRot(s->angle);
	d.linearDamping = s->drag;
	d.angularDamping = s->spin_drag;
	d.gravityScale = s->gravity;
	d.motionLocks.angularZ = s->still != 0;
	d.isBullet = s->bullet != 0;
	d.userData = (void *)(uintptr_t)at;
	return b2StoreBodyId(b2CreateBody(world_of(w), &d));
}
static b2ShapeDef shape(const Solid *s) {
	b2ShapeDef d = b2DefaultShapeDef();
	/* Box2D weighs by area, so a density of one stands for one square metre of 64 by 64. */
	d.density = s->density / 4096.0f;
	d.material.friction = s->friction;
	d.material.restitution = s->bounce;
	d.isSensor = s->sensor != 0;
	d.enableSensorEvents = true;
	d.enableContactEvents = s->sensor == 0;
	d.filter.categoryBits = 1ull << (s->group & 63);
	d.filter.maskBits = s->hits == 0xFFFFFFFFu ? ~0ull : s->hits;
	return d;
}
void b2d_box(uint64_t b, float w, float h, float round, const Solid *s) {
	b2ShapeDef d = shape(s);
	b2Polygon p = round > 0 ? b2MakeRoundedBox(w / 2 - round, h / 2 - round, round) : b2MakeBox(w / 2, h / 2);
	b2CreatePolygonShape(b2LoadBodyId(b), &d, &p);
}
void b2d_box_at(uint64_t b, float cx, float cy, float w, float h, float angle, float round, const Solid *s) {
	b2ShapeDef d = shape(s);
	b2Rot rot = b2MakeRot(angle);
	b2Polygon p = round > 0 ? b2MakeOffsetRoundedBox(w / 2 - round, h / 2 - round, (b2Vec2){ cx, cy }, rot, round)
		: b2MakeOffsetBox(w / 2, h / 2, (b2Vec2){ cx, cy }, rot);
	b2CreatePolygonShape(b2LoadBodyId(b), &d, &p);
}
void b2d_circle(uint64_t b, float x, float y, float r, const Solid *s) {
	b2ShapeDef d = shape(s);
	b2Circle c = { { x, y }, r };
	b2CreateCircleShape(b2LoadBodyId(b), &d, &c);
}
void b2d_capsule_at(uint64_t b, float cx, float cy, float radius, float length, float angle, const Solid *s) {
	b2ShapeDef d = shape(s);
	float half = length > 0 ? length * 0.5f : 0.0f;
	b2Rot rot = b2MakeRot(angle);
	b2Vec2 off = { rot.c * 0.0f - rot.s * half, rot.s * 0.0f + rot.c * half };
	b2Capsule cap = { { cx - off.x, cy - off.y }, { cx + off.x, cy + off.y }, radius };
	b2CreateCapsuleShape(b2LoadBodyId(b), &d, &cap);
}
int b2d_polygon(uint64_t b, const float *xy, size_t n, const Solid *s) {
	b2ShapeDef d = shape(s);
	b2Hull hull;
	b2Polygon p;
	if (n < 6 || n / 2 > B2_MAX_POLYGON_VERTICES) return 0;
	hull = b2ComputeHull((const b2Vec2 *)xy, (int)(n / 2));
	if (!hull.count) return 0;
	p = b2MakePolygon(&hull, 0);
	b2CreatePolygonShape(b2LoadBodyId(b), &d, &p);
	return 1;
}
void b2d_segment(uint64_t b, float x0, float y0, float x1, float y1, const Solid *s) {
	b2ShapeDef d = shape(s);
	b2Segment g = { { x0, y0 }, { x1, y1 } };
	b2CreateSegmentShape(b2LoadBodyId(b), &d, &g);
}
void b2d_body_done(uint64_t b) { b2DestroyBody(b2LoadBodyId(b)); }

/* One step. Returns how many bodies moved, and where they are now. */
int b2d_step(unsigned w, float dt, Move *to, size_t cap) {
	b2BodyEvents e;
	uint64_t n;
	b2World_Step(world_of(w), dt, 4);
	e = b2World_GetBodyEvents(world_of(w));
	n = (uint64_t)e.moveCount < cap ? (uint64_t)e.moveCount : cap;
	for (uint64_t i = 0; i < n; i++)
		to[i] = (Move){ (unsigned)(uint64_t)e.moveEvents[i].userData, e.moveEvents[i].transform.p.x, e.moveEvents[i].transform.p.y, b2Rot_GetAngle(e.moveEvents[i].transform.q) };
	return (int)n;
}

/* What began to touch in that step. */
int b2d_touches(unsigned w, Touch *to, size_t cap) {
	b2ContactEvents c = b2World_GetContactEvents(world_of(w));
	b2SensorEvents s = b2World_GetSensorEvents(world_of(w));
	uint64_t n = 0;
	for (int i = 0; i < c.beginCount && n < cap; i++) {
		b2ContactBeginTouchEvent *e = c.beginEvents + i;
		Touch t = { 0 };
		if (!b2Shape_IsValid(e->shapeIdA) || !b2Shape_IsValid(e->shapeIdB)) continue;
		t.a = index_of(b2Shape_GetBody(e->shapeIdA));
		t.b = index_of(b2Shape_GetBody(e->shapeIdB));
		if (b2Contact_IsValid(e->contactId)) {
			b2ContactData d = b2Contact_GetData(e->contactId);
			b2Vec2 at = d.manifold.pointCount ? d.manifold.points[0].anchorA : b2Vec2_zero;
			b2Pos m = b2Body_GetWorldCenter(b2Shape_GetBody(d.shapeIdA));
			t.x = m.x + at.x;
			t.y = m.y + at.y;
			for (int k = 0; k < d.manifold.pointCount; k++) if (-d.manifold.points[k].normalVelocity > t.speed) t.speed = -d.manifold.points[k].normalVelocity;
		}
		to[n++] = t;
	}
	for (int i = 0; i < s.beginCount && n < cap; i++) {
		b2SensorBeginTouchEvent *e = s.beginEvents + i;
		b2Pos at;
		if (!b2Shape_IsValid(e->sensorShapeId) || !b2Shape_IsValid(e->visitorShapeId)) continue;
		at = b2Body_GetPosition(b2Shape_GetBody(e->visitorShapeId));
		to[n++] = (Touch){ index_of(b2Shape_GetBody(e->sensorShapeId)), index_of(b2Shape_GetBody(e->visitorShapeId)), at.x, at.y, 0 };
	}
	return (int)n;
}

/* What stopped touching in that step (contacts and sensors). */
int b2d_parted(unsigned w, Touch *to, size_t cap) {
	b2ContactEvents c = b2World_GetContactEvents(world_of(w));
	b2SensorEvents s = b2World_GetSensorEvents(world_of(w));
	uint64_t n = 0;
	for (int i = 0; i < c.endCount && n < cap; i++) {
		b2ContactEndTouchEvent *e = c.endEvents + i;
		if (!b2Shape_IsValid(e->shapeIdA) || !b2Shape_IsValid(e->shapeIdB)) continue;
		to[n++] = (Touch){ index_of(b2Shape_GetBody(e->shapeIdA)), index_of(b2Shape_GetBody(e->shapeIdB)), 0, 0, 0 };
	}
	for (int i = 0; i < s.endCount && n < cap; i++) {
		b2SensorEndTouchEvent *e = s.endEvents + i;
		if (!b2Shape_IsValid(e->sensorShapeId) || !b2Shape_IsValid(e->visitorShapeId)) continue;
		to[n++] = (Touch){ index_of(b2Shape_GetBody(e->sensorShapeId)), index_of(b2Shape_GetBody(e->visitorShapeId)), 0, 0, 0 };
	}
	return (int)n;
}

/* All bodies currently touching `b` (or overlapping sensor `b`), deduplicated. */
int b2d_touching(uint64_t b, unsigned *to, size_t cap) {
	b2BodyId body = b2LoadBodyId(b);
	unsigned self = index_of(body);
	size_t n = 0;
	b2ContactData contacts[128];
	int nc = b2Body_GetContactData(body, contacts, 128);
	for (int i = 0; i < nc && n < cap; i++) {
		unsigned a = index_of(b2Shape_GetBody(contacts[i].shapeIdA));
		unsigned o = a == self ? index_of(b2Shape_GetBody(contacts[i].shapeIdB)) : a;
		int dup = 0;
		for (size_t k = 0; k < n; k++) if (to[k] == o) { dup = 1; break; }
		if (!dup) to[n++] = o;
	}
	b2ShapeId shapes[32];
	int ns = b2Body_GetShapes(body, shapes, 32);
	for (int i = 0; i < ns && n < cap; i++) {
		if (!b2Shape_IsSensor(shapes[i])) continue;
		b2ShapeId visitors[128];
		int nv = b2Shape_GetSensorData(shapes[i], visitors, 128);
		for (int j = 0; j < nv && n < cap; j++) {
			if (!b2Shape_IsValid(visitors[j])) continue;
			unsigned o = index_of(b2Shape_GetBody(visitors[j]));
			int dup = 0;
			for (size_t k = 0; k < n; k++) if (to[k] == o) { dup = 1; break; }
			if (!dup) to[n++] = o;
		}
	}
	return (int)n;
}

void b2d_place(uint64_t b, float x, float y, float angle) { b2Body_SetTransform(b2LoadBodyId(b), (b2Pos){ x, y }, b2MakeRot(angle)); b2Body_SetAwake(b2LoadBodyId(b), true); }
void b2d_glide_to(uint64_t b, float x, float y, float angle, float seconds) {
	b2Body_SetTargetTransform(b2LoadBodyId(b), (b2WorldTransform){ { x, y }, b2MakeRot(angle) }, seconds > 1e-4f ? seconds : 1.0f / 60.0f, true);
}
void b2d_kick_at(uint64_t b, float x, float y, float ix, float iy) {
	b2BodyId id = b2LoadBodyId(b);
	float m = b2Body_GetMass(id);
	b2Body_ApplyLinearImpulse(id, (b2Vec2){ ix * m, iy * m }, (b2Pos){ x, y }, true);
}
void b2d_speed(uint64_t b, float *x, float *y, float *spin) {
	b2Vec2 v = b2Body_GetLinearVelocity(b2LoadBodyId(b));
	*x = v.x;
	*y = v.y;
	*spin = b2Body_GetAngularVelocity(b2LoadBodyId(b));
}
void b2d_set_speed(uint64_t b, float x, float y) { b2Body_SetLinearVelocity(b2LoadBodyId(b), (b2Vec2){ x, y }); b2Body_SetAwake(b2LoadBodyId(b), true); }
void b2d_set_spin(uint64_t b, float s) { b2Body_SetAngularVelocity(b2LoadBodyId(b), s); b2Body_SetAwake(b2LoadBodyId(b), true); }
void b2d_push(uint64_t b, float x, float y) { b2Body_ApplyForceToCenter(b2LoadBodyId(b), (b2Vec2){ x, y }, true); }
float b2d_mass(uint64_t b) { return b2Body_GetMass(b2LoadBodyId(b)); }

static b2QueryFilter query_of(unsigned hits) {
	b2QueryFilter q = b2DefaultQueryFilter();
	q.maskBits = hits == 0xFFFFFFFFu ? ~0ull : hits;
	return q;
}
typedef struct { unsigned skip; int sensors; int hit; float best; Seen out; } RayCtx;
static float ray_cb(b2ShapeId s, b2Pos point, b2Vec2 normal, float fraction, void *ctx) {
	RayCtx *r = ctx;
	unsigned at;
	if (!r->sensors && b2Shape_IsSensor(s)) return -1.0f;
	at = index_of(b2Shape_GetBody(s));
	if (at == r->skip) return -1.0f;
	if (fraction < r->best) {
		r->best = fraction;
		r->hit = 1;
		r->out = (Seen){ at, point.x, point.y, normal.x, normal.y };
	}
	return fraction;
}
int b2d_ray(unsigned w, float x0, float y0, float x1, float y1, Seen *to) {
	b2RayResult r = b2World_CastRayClosest(world_of(w), (b2Pos){ x0, y0 }, (b2Vec2){ x1 - x0, y1 - y0 }, b2DefaultQueryFilter());
	if (!r.hit) return 0;
	*to = (Seen){ index_of(b2Shape_GetBody(r.shapeId)), r.point.x, r.point.y, r.normal.x, r.normal.y };
	return 1;
}
int b2d_ray_with(unsigned w, float x0, float y0, float x1, float y1, unsigned hits, unsigned skip, int sensors, Seen *to) {
	RayCtx r = { skip, sensors, 0, 2.0f, { 0 } };
	b2World_CastRay(world_of(w), (b2Pos){ x0, y0 }, (b2Vec2){ x1 - x0, y1 - y0 }, query_of(hits), ray_cb, &r);
	if (!r.hit) return 0;
	*to = r.out;
	return 1;
}
int b2d_sweep(unsigned w, float x0, float y0, float x1, float y1, float radius, unsigned hits, unsigned skip, int sensors, Seen *to) {
	RayCtx r = { skip, sensors, 0, 2.0f, { 0 } };
	b2Vec2 zero = { 0.0f, 0.0f };
	b2ShapeProxy proxy = b2MakeProxy(&zero, 1, radius > 0.0f ? radius : 0.01f);
	b2World_CastShape(world_of(w), (b2Pos){ x0, y0 }, &proxy, (b2Vec2){ x1 - x0, y1 - y0 }, query_of(hits), ray_cb, &r);
	if (!r.hit) return 0;
	*to = r.out;
	return 1;
}
typedef struct { unsigned skip; int sensors; unsigned *to; uint64_t n, cap; } NearCtx;
static bool near_cb(b2ShapeId s, void *ctx) {
	NearCtx *c = ctx;
	unsigned at;
	if (!c->sensors && b2Shape_IsSensor(s)) return true;
	at = index_of(b2Shape_GetBody(s));
	if (at == c->skip) return true;
	for (uint64_t i = 0; i < c->n; i++) if (c->to[i] == at) return true;
	if (c->n < c->cap) c->to[c->n++] = at;
	return c->n < c->cap;
}
int b2d_near(unsigned w, float x, float y, float radius, unsigned hits, unsigned skip, int sensors, unsigned *to, size_t cap) {
	NearCtx c = { skip, sensors, to, 0, cap };
	b2Vec2 zero = { 0.0f, 0.0f };
	b2ShapeProxy proxy = b2MakeProxy(&zero, 1, radius > 0.0f ? radius : 0.01f);
	b2World_OverlapShape(world_of(w), (b2Pos){ x, y }, &proxy, query_of(hits), near_cb, &c);
	return (int)c.n;
}
typedef struct { b2Pos p; unsigned at; } Find;
static bool find(b2ShapeId s, void *to) {
	Find *f = to;
	if (!b2Shape_TestPoint(s, f->p)) return true;
	f->at = index_of(b2Shape_GetBody(s));
	return false;
}
unsigned b2d_find(unsigned w, float x, float y) {
	Find f = { { x, y }, 0xFFFFFFFFu };
	b2World_OverlapAABB(world_of(w), f.p, (b2AABB){ { -0.1f, -0.1f }, { 0.1f, 0.1f } }, b2DefaultQueryFilter(), find, &f);
	return f.at;
}

/* Joints: 0 pin, 1 weld, 2 rope, 3 rod, 4 spring, 5 hinge (limits), 6 slide (prismatic), 7 wheel. */
uint64_t b2d_join(unsigned w, uint64_t a, uint64_t b, unsigned kind, float x, float y, float ax, float ay, float p0, float p1) {
	b2BodyId one = b2LoadBodyId(a), two = b2LoadBodyId(b);
	b2Rot world_axis = b2Rot_identity;
	if (kind == 6 || kind == 7) {
		float len = b2Length((b2Vec2){ ax, ay });
		if (len > 1e-6f) world_axis = (b2Rot){ ax / len, ay / len };
	}
	b2Transform fa = { b2Body_GetLocalPoint(one, (b2Pos){ x, y }), b2InvMulRot(b2Body_GetRotation(one), world_axis) };
	b2Transform fb = { b2Body_GetLocalPoint(two, (b2Pos){ x, y }), b2InvMulRot(b2Body_GetRotation(two), world_axis) };
	b2JointId j = b2_nullJointId;
	if (kind == 0 || kind == 5) {
		b2RevoluteJointDef d = b2DefaultRevoluteJointDef();
		d.base.bodyIdA = one, d.base.bodyIdB = two, d.base.localFrameA = fa, d.base.localFrameB = fb;
		if (kind == 5 && p0 < p1) { d.enableLimit = true; d.lowerAngle = p0; d.upperAngle = p1; }
		j = b2CreateRevoluteJoint(world_of(w), &d);
	} else if (kind == 1) {
		b2WeldJointDef d = b2DefaultWeldJointDef();
		d.base.bodyIdA = one, d.base.bodyIdB = two, d.base.localFrameA = fa, d.base.localFrameB = fb;
		j = b2CreateWeldJoint(world_of(w), &d);
	} else if (kind == 6) {
		b2PrismaticJointDef d = b2DefaultPrismaticJointDef();
		d.base.bodyIdA = one, d.base.bodyIdB = two, d.base.localFrameA = fa, d.base.localFrameB = fb;
		if (p0 < p1) { d.enableLimit = true; d.lowerTranslation = p0; d.upperTranslation = p1; }
		j = b2CreatePrismaticJoint(world_of(w), &d);
	} else if (kind == 7) {
		b2WheelJointDef d = b2DefaultWheelJointDef();
		d.base.bodyIdA = one, d.base.bodyIdB = two, d.base.localFrameA = fa, d.base.localFrameB = fb;
		d.enableSpring = p0 > 0.0f;
		d.hertz = p0 > 0.0f ? p0 : 4.0f;
		d.dampingRatio = p1 > 0.0f ? p1 : 0.7f;
		j = b2CreateWheelJoint(world_of(w), &d);
	} else {
		b2DistanceJointDef d = b2DefaultDistanceJointDef();
		b2Pos p = b2Body_GetPosition(one), q = b2Body_GetPosition(two);
		float dx = q.x - p.x, dy = q.y - p.y;
		d.base.bodyIdA = one, d.base.bodyIdB = two, d.base.collideConnected = true;
		d.length = b2Length((b2Vec2){ dx, dy });
		if (kind == 2) d.enableLimit = true, d.minLength = 0, d.maxLength = d.length, d.enableSpring = true, d.hertz = 0;
		if (kind == 4) d.enableSpring = true, d.hertz = p0, d.dampingRatio = 0.3f;
		j = b2CreateDistanceJoint(world_of(w), &d);
	}
	return b2StoreJointId(j);
}
void b2d_unjoin(uint64_t id) {
	b2JointId j = b2LoadJointId(id);
	if (b2Joint_IsValid(j)) b2DestroyJoint(j);
}
void b2d_motor(uint64_t id, float speed, float power) {
	b2JointId j = b2LoadJointId(id);
	if (!b2Joint_IsValid(j)) return;
	b2JointType k = b2Joint_GetType(j);
	bool on = power > 0.0f;
	if (k == b2_revoluteJoint) {
		b2RevoluteJoint_EnableMotor(j, on);
		b2RevoluteJoint_SetTargetMotorSpeed(j, speed);
		b2RevoluteJoint_SetMaxMotorTorque(j, power);
	} else if (k == b2_prismaticJoint) {
		b2PrismaticJoint_EnableMotor(j, on);
		b2PrismaticJoint_SetTargetMotorSpeed(j, speed);
		b2PrismaticJoint_SetMaxMotorForce(j, power);
	} else if (k == b2_wheelJoint) {
		b2WheelJoint_EnableMotor(j, on);
		b2WheelJoint_SetTargetMotorSpeed(j, speed);
		b2WheelJoint_SetMaxMotorTorque(j, power);
	}
}
float b2d_bend(uint64_t id) {
	b2JointId j = b2LoadJointId(id);
	if (!b2Joint_IsValid(j)) return 0.0f;
	b2JointType k = b2Joint_GetType(j);
	if (k == b2_revoluteJoint) return b2RevoluteJoint_GetCurrentAngle(j);
	if (k == b2_prismaticJoint) return b2PrismaticJoint_GetCurrentTranslation(j);
	return 0.0f;
}
float b2d_strain(uint64_t id) {
	b2JointId j = b2LoadJointId(id);
	if (!b2Joint_IsValid(j)) return 0.0f;
	b2Vec2 f = b2Joint_GetConstraintForce(j);
	return b2Length(f);
}

/* Debug shape inspection for `World.debug_draw`: kind 0=circle, 1=capsule, 2=segment, 3=polygon. */
typedef struct {
	unsigned kind, flags, count;
	float radius;
	float xy[16];
} DebugShape2;

int b2d_body_shapes(uint64_t b, DebugShape2 *to, size_t cap) {
	b2BodyId body = b2LoadBodyId(b);
	if (!b2Body_IsValid(body)) return 0;
	b2BodyType bt = b2Body_GetType(body);
	unsigned bflags = (bt == b2_staticBody ? 1u : bt == b2_kinematicBody ? 2u : 0u) | (b2Body_IsAwake(body) ? 4u : 0u);
	b2ShapeId shapes[32];
	int ns = b2Body_GetShapes(body, shapes, 32);
	int out = 0;
	for (int i = 0; i < ns && (size_t)out < cap; i++) {
		b2ShapeId sh = shapes[i];
		if (!b2Shape_IsValid(sh)) continue;
		DebugShape2 d = { 0 };
		d.flags = bflags | (b2Shape_IsSensor(sh) ? 8u : 0u);
		b2ShapeType st = b2Shape_GetType(sh);
		if (st == b2_circleShape) {
			b2Circle c = b2Shape_GetCircle(sh);
			b2Pos p = b2Body_GetWorldPoint(body, c.center);
			d.kind = 0; d.count = 1; d.radius = c.radius;
			d.xy[0] = p.x; d.xy[1] = p.y;
			to[out++] = d;
		} else if (st == b2_capsuleShape) {
			b2Capsule c = b2Shape_GetCapsule(sh);
			b2Pos p0 = b2Body_GetWorldPoint(body, c.center1);
			b2Pos p1 = b2Body_GetWorldPoint(body, c.center2);
			d.kind = 1; d.count = 2; d.radius = c.radius;
			d.xy[0] = p0.x; d.xy[1] = p0.y; d.xy[2] = p1.x; d.xy[3] = p1.y;
			to[out++] = d;
		} else if (st == b2_segmentShape) {
			b2Segment g = b2Shape_GetSegment(sh);
			b2Pos p0 = b2Body_GetWorldPoint(body, g.point1);
			b2Pos p1 = b2Body_GetWorldPoint(body, g.point2);
			d.kind = 2; d.count = 2;
			d.xy[0] = p0.x; d.xy[1] = p0.y; d.xy[2] = p1.x; d.xy[3] = p1.y;
			to[out++] = d;
		} else if (st == b2_polygonShape) {
			b2Polygon p = b2Shape_GetPolygon(sh);
			int cnt = p.count > 8 ? 8 : p.count;
			d.kind = 3; d.count = (unsigned)cnt; d.radius = p.radius;
			for (int k = 0; k < cnt; k++) {
				b2Pos wp = b2Body_GetWorldPoint(body, p.vertices[k]);
				d.xy[k * 2] = wp.x; d.xy[k * 2 + 1] = wp.y;
			}
			to[out++] = d;
		}
	}
	return out;
}

/* World snapshots via Box2D's native binary snapshot API. */
#include <limits.h>
int b2d_snapshot_size(unsigned w) {
	b2WorldId id = world_of(w);
	if (!b2World_IsValid(id)) return 0;
	return b2World_GetSnapshot(id, 0, 0);
}
int b2d_snapshot_save(unsigned w, unsigned char *to, size_t cap) {
	b2WorldId id = world_of(w);
	if (!b2World_IsValid(id) || !to || cap == 0 || cap > (size_t)INT_MAX) return 0;
	int got = b2World_GetSnapshot(id, to, (int)cap);
	if (got <= 0 || (size_t)got > cap) return 0;
	return got;
}
bool b2d_snapshot_load(unsigned w, const unsigned char *from, size_t n) {
	b2WorldId id = world_of(w);
	if (!b2World_IsValid(id) || !from || n == 0 || n > (size_t)INT_MAX) return false;
	return b2World_RestoreFromSnapshot(id, from, (int)n);
}
void b2d_body_rebind(uint64_t b, unsigned at, float *x, float *y, float *angle) {
	b2BodyId body = b2LoadBodyId(b);
	if (!b2Body_IsValid(body)) return;
	b2Body_SetUserData(body, (void *)(uintptr_t)at);
	b2Pos p = b2Body_GetPosition(body);
	b2Rot r = b2Body_GetRotation(body);
	*x = p.x;
	*y = p.y;
	*angle = b2Rot_GetAngle(r);
}
