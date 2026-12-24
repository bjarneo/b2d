/* Box2D for b2d: ids are whole numbers, and events are copied out in one go. */
#include "box2d/box2d.h"
#include <string.h>

typedef struct { unsigned kind, sensor, still, bullet; float angle, density, friction, bounce, drag, spin_drag, gravity; unsigned group, hits; } Solid;
typedef struct { unsigned at; float x, y, angle; } Move;
typedef struct { unsigned a, b; float x, y, speed; } Touch;
typedef struct { unsigned at; float x, y, nx, ny; } Seen;

static b2WorldId world_of(unsigned id) { return b2LoadWorldId(id); }
static unsigned index_of(b2BodyId b) { return (unsigned)(unsigned long)b2Body_GetUserData(b); }

unsigned b2d_world(float gx, float gy, int cores) {
	b2SetLengthUnitsPerMeter(64.0f);
	b2WorldDef d = b2DefaultWorldDef();
	d.gravity = (b2Vec2){ gx, gy };
	d.workerCount = cores;
	return b2StoreWorldId(b2CreateWorld(&d));
}
void b2d_world_done(unsigned w) { b2DestroyWorld(world_of(w)); }
void b2d_gravity(unsigned w, float x, float y) { b2World_SetGravity(world_of(w), (b2Vec2){ x, y }); }

unsigned long b2d_body(unsigned w, float x, float y, unsigned at, const Solid *s) {
	b2BodyDef d = b2DefaultBodyDef();
	d.type = s->kind == 0 ? b2_dynamicBody : s->kind == 1 ? b2_staticBody : b2_kinematicBody;
	d.position = (b2Pos){ x, y };
	d.rotation = b2MakeRot(s->angle);
	d.linearDamping = s->drag;
	d.angularDamping = s->spin_drag;
	d.gravityScale = s->gravity;
	d.motionLocks.angularZ = s->still != 0;
	d.isBullet = s->bullet != 0;
	d.userData = (void *)(unsigned long)at;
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
void b2d_box(unsigned long b, float w, float h, float round, const Solid *s) {
	b2ShapeDef d = shape(s);
	b2Polygon p = round > 0 ? b2MakeRoundedBox(w / 2 - round, h / 2 - round, round) : b2MakeBox(w / 2, h / 2);
	b2CreatePolygonShape(b2LoadBodyId(b), &d, &p);
}
void b2d_circle(unsigned long b, float x, float y, float r, const Solid *s) {
	b2ShapeDef d = shape(s);
	b2Circle c = { { x, y }, r };
	b2CreateCircleShape(b2LoadBodyId(b), &d, &c);
}
int b2d_polygon(unsigned long b, const float *xy, unsigned long n, const Solid *s) {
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
void b2d_segment(unsigned long b, float x0, float y0, float x1, float y1, const Solid *s) {
	b2ShapeDef d = shape(s);
	b2Segment g = { { x0, y0 }, { x1, y1 } };
	b2CreateSegmentShape(b2LoadBodyId(b), &d, &g);
}
void b2d_body_done(unsigned long b) { b2DestroyBody(b2LoadBodyId(b)); }

/* One step. Returns how many bodies moved, and where they are now. */
int b2d_step(unsigned w, float dt, Move *to, unsigned long cap) {
	b2BodyEvents e;
	unsigned long n;
	b2World_Step(world_of(w), dt, 4);
	e = b2World_GetBodyEvents(world_of(w));
	n = (unsigned long)e.moveCount < cap ? (unsigned long)e.moveCount : cap;
	for (unsigned long i = 0; i < n; i++)
		to[i] = (Move){ (unsigned)(unsigned long)e.moveEvents[i].userData, e.moveEvents[i].transform.p.x, e.moveEvents[i].transform.p.y, b2Rot_GetAngle(e.moveEvents[i].transform.q) };
	return (int)n;
}

/* What began to touch in that step. */
int b2d_touches(unsigned w, Touch *to, unsigned long cap) {
	b2ContactEvents c = b2World_GetContactEvents(world_of(w));
	b2SensorEvents s = b2World_GetSensorEvents(world_of(w));
	unsigned long n = 0;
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

void b2d_place(unsigned long b, float x, float y, float angle) { b2Body_SetTransform(b2LoadBodyId(b), (b2Pos){ x, y }, b2MakeRot(angle)); b2Body_SetAwake(b2LoadBodyId(b), true); }
void b2d_speed(unsigned long b, float *x, float *y, float *spin) {
	b2Vec2 v = b2Body_GetLinearVelocity(b2LoadBodyId(b));
	*x = v.x;
	*y = v.y;
	*spin = b2Body_GetAngularVelocity(b2LoadBodyId(b));
}
void b2d_set_speed(unsigned long b, float x, float y) { b2Body_SetLinearVelocity(b2LoadBodyId(b), (b2Vec2){ x, y }); b2Body_SetAwake(b2LoadBodyId(b), true); }
void b2d_set_spin(unsigned long b, float s) { b2Body_SetAngularVelocity(b2LoadBodyId(b), s); b2Body_SetAwake(b2LoadBodyId(b), true); }
void b2d_push(unsigned long b, float x, float y) { b2Body_ApplyForceToCenter(b2LoadBodyId(b), (b2Vec2){ x, y }, true); }
float b2d_mass(unsigned long b) { return b2Body_GetMass(b2LoadBodyId(b)); }

int b2d_ray(unsigned w, float x0, float y0, float x1, float y1, Seen *to) {
	b2RayResult r = b2World_CastRayClosest(world_of(w), (b2Pos){ x0, y0 }, (b2Vec2){ x1 - x0, y1 - y0 }, b2DefaultQueryFilter());
	if (!r.hit) return 0;
	*to = (Seen){ index_of(b2Shape_GetBody(r.shapeId)), r.point.x, r.point.y, r.normal.x, r.normal.y };
	return 1;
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

/* Joints: 0 a pin at a point, 1 a weld at a point, 2 a rope, 3 a rod, 4 a spring between the middles. */
void b2d_join(unsigned w, unsigned long a, unsigned long b, unsigned kind, float x, float y, float hertz) {
	b2BodyId one = b2LoadBodyId(a), two = b2LoadBodyId(b);
	b2Transform fa = { b2Body_GetLocalPoint(one, (b2Pos){ x, y }), b2InvMulRot(b2Body_GetRotation(one), b2Rot_identity) };
	b2Transform fb = { b2Body_GetLocalPoint(two, (b2Pos){ x, y }), b2InvMulRot(b2Body_GetRotation(two), b2Rot_identity) };
	if (kind == 0) {
		b2RevoluteJointDef d = b2DefaultRevoluteJointDef();
		d.base.bodyIdA = one, d.base.bodyIdB = two, d.base.localFrameA = fa, d.base.localFrameB = fb;
		b2CreateRevoluteJoint(world_of(w), &d);
	} else if (kind == 1) {
		b2WeldJointDef d = b2DefaultWeldJointDef();
		d.base.bodyIdA = one, d.base.bodyIdB = two, d.base.localFrameA = fa, d.base.localFrameB = fb;
		b2CreateWeldJoint(world_of(w), &d);
	} else {
		b2DistanceJointDef d = b2DefaultDistanceJointDef();
		b2Pos p = b2Body_GetPosition(one), q = b2Body_GetPosition(two);
		float dx = q.x - p.x, dy = q.y - p.y;
		d.base.bodyIdA = one, d.base.bodyIdB = two, d.base.collideConnected = true;
		d.length = b2Length((b2Vec2){ dx, dy });
		if (kind == 2) d.enableLimit = true, d.minLength = 0, d.maxLength = d.length, d.enableSpring = true, d.hertz = 0;
		if (kind == 4) d.enableSpring = true, d.hertz = hertz, d.dampingRatio = 0.3f;
		b2CreateDistanceJoint(world_of(w), &d);
	}
}
