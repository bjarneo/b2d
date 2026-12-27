/* Cars: a free body on wheels. A wheel is no body. It feels for the ground with three lines, has a spring, and its tyre
   holds on to the ground as long as its grip is strong enough. */
#include "solid3.h"

#define MOST_WHEELS 16
#define FEELERS 3

typedef struct {
	b3Vec3 at;
	float radius, travel, hertz, damping, grip, side, steer, motor, fast, brake, hand;
} How;
typedef struct {
	How how;
	/* How much the spring is in, 0 to travel; how far it has rolled; its angle to the side. */
	float in, rolled, angle, spin;
	int down;
	unsigned floor;
	/* What it needs while a step is made. */
	b3Vec3 point, normal, ahead, right, floor_v, high;
	float load, along, across, most_along, want;
} Wheel;
struct Car {
	int used;
	unsigned at;
	int n;
	float gas, steer, brake, hand;
	unsigned hits;
	Wheel wheels[MOST_WHEELS];
};

static Car *car(unsigned w, unsigned at) {
	Space *s = b2d_space(w);
	return s && at < (unsigned)s->n_things && s->things[at].serial && s->things[at].car >= 0 ? s->cars + s->things[at].car : NULL;
}
/* Give a free body one more wheel. Returns its number, or -1. */
int b2d_car_wheel(unsigned w, unsigned at, const How *how) {
	Space *s = b2d_space(w);
	Thing *t = s && at < (unsigned)s->n_things && s->things[at].serial ? s->things + at : NULL;
	Car *c;
	Wheel *k;
	if (!t || t->kind != FREE3) return -1;
	if (t->car < 0) {
		int i = 0;
		b3ShapeId first;
		while (i < s->n_cars && s->cars[i].used) i++;
		if (i == s->n_cars) { MORE(s->cars, s->n_cars, s->room_cars); s->n_cars++; }
		s->cars[i] = (Car){ .used = 1, .at = at, .hits = 0xFFFFFFFFu };
		if (b3Body_GetShapes(t->id, &first, 1) == 1) {
			uint64_t hits = b3Shape_GetFilter(first).maskBits;
			s->cars[i].hits = hits == ~0ull ? 0xFFFFFFFFu : (unsigned)hits;
		}
		t->car = i;
	}
	c = s->cars + t->car;
	if (c->n == MOST_WHEELS) return -1;
	k = c->wheels + c->n;
	*k = (Wheel){ .floor = NOBODY };
	k->how = (How){ bound3(how->at, 1000), bound(how->radius, 0.01f, 100), bound(how->travel, 0.01f, 100), bound(how->hertz, 0.1f, 10), bound(how->damping, 0, 2),
		bound(how->grip, 0, 100), bound(how->side, 0, 100), bound(how->steer, -1.5f, 1.5f), bound(how->motor, 0, 1000), bound(how->fast, 0.1f, 400), bound(how->brake, 0, 1000), bound(how->hand, 0, 1000) };
	return c->n++;
}
void b2d_car_drive(unsigned w, unsigned at, float gas, float steer, float brake, float hand) {
	Car *c = car(w, at);
	if (!c) return;
	c->gas = bound(gas, -1, 1), c->steer = bound(steer, -1, 1), c->brake = bound(brake, 0, 1), c->hand = bound(hand, 0, 1);
}
/* Where a wheel is, seen from the car, whether it stands on something, and on what. */
int b2d_car_wheel_at(unsigned w, unsigned at, int i, Place *to, Body *floor) {
	Car *c = car(w, at);
	const Wheel *k;
	*to = (Place){ { 0, 0, 0 }, b3Quat_identity };
	*floor = (Body){ NOBODY, 0 };
	if (!c || i < 0 || i >= c->n) return -1;
	k = c->wheels + i;
	to->at = (b3Vec3){ k->how.at.x, k->how.at.y - k->how.travel + k->in, k->how.at.z };
	to->turn = b3MulQuat(b3MakeQuatFromAxisAngle((b3Vec3){ 0, 1, 0 }, k->angle), b3MakeQuatFromAxisAngle((b3Vec3){ 1, 0, 0 }, k->rolled));
	*floor = body_of(b2d_space(w), k->floor);
	return k->down;
}
int b2d_car_wheels(unsigned w, unsigned at) { Car *c = car(w, at); return c ? c->n : 0; }
void b2d_cars_done(Space *s) { free(s->cars); }
void b2d_car_gone(Space *s, int i) { s->cars[i].used = 0; }

/* How hard it is to change the speed of the body at an arm from its middle into a direction. */
static float weight(float im, b3Matrix3 ii, b3Vec3 arm, b3Vec3 way) {
	b3Vec3 c = b3Cross(arm, way);
	float k = im + b3Dot(c, b3MulMV(ii, c));
	return k > 0 ? 1 / k : 0;
}
static float nearer(float v, float to, float most) { return v < to ? b3MinFloat(v + most, to) : b3MaxFloat(v - most, to); }

static void roll(Space *s, Car *c, float dt) {
	Thing *t = s->things + c->at;
	b3World *world = s->world;
	b3Body *body = world->bodies.data + t->id.index1 - 1;
	b3BodySim *sim;
	b3Vec3 v, w, up, m;
	b3Transform x;
	b3Matrix3 ii;
	float im, mass;
	int held = 0;
	unsigned hits = c->hits;
	if (body->setIndex != b3_awakeSet) {
		if (c->gas == 0 || body->setIndex == b3_disabledSet) return;
		b3Body_SetAwake(t->id, true);
	}
	sim = b3GetBodySim(world, body);
	x = sim->transform, m = sim->center, im = sim->invMass, ii = sim->invInertiaWorld;
	if (!(im > 0)) return;
	mass = 1 / im;
	/* The speed that the body would have at the end of the step, without its wheels. */
	v = b3MulAdd(b3Body_GetLinearVelocity(t->id), dt * sim->gravityScale, s->gravity);
	w = b3Body_GetAngularVelocity(t->id);
	up = b3RotateVector(x.q, (b3Vec3){ 0, 1, 0 });
	for (int i = 0; i < c->n; i++) {
		Wheel *k = c->wheels + i;
		const How *h = &k->how;
		b3CosSin turn;
		b3Vec3 ahead, top = b3TransformPoint(x, h->at);
		float best = -1;
		Seen seen = { .body = { NOBODY, 0 } };
		k->angle = nearer(k->angle, c->steer * h->steer, 4 * dt);
		turn = b3ComputeCosSin(k->angle);
		ahead = b3RotateVector(x.q, (b3Vec3){ turn.sine, 0, turn.cosine });
		/* The lines go down from the front, the middle and the back of the wheel, as far as its edge is there. */
		for (int f = 0; f < FEELERS; f++) {
			float off = (float)(f - 1) * 0.6f * h->radius, edge = sqrtf(h->radius * h->radius - off * off), long_ = h->travel + edge + h->radius;
			b3Vec3 from = b3MulAdd(b3MulAdd(top, off, ahead), h->radius, up);
			Seen now;
			Seek look = { hits, c->at, 0 };
			float in;
			if (!b2d_ray_on(s, from, b3MulAdd(from, -long_, up), &look, &now) || s->things[now.body.at].kind == WALKER3) continue;
			if (b3Dot(now.normal, up) < 0.3f) continue;
			in = long_ - now.far;
			if (in > best) best = in, seen = now;
		}
		k->down = seen.body.at != NOBODY;
		k->floor = seen.body.at;
		k->load = k->along = k->across = 0;
		if (!k->down) {
			/* In the air the spring goes out, and the wheel turns on. */
			k->in = nearer(k->in, 0, 4 * dt);
			if (h->motor > 0 && c->gas != 0) k->spin = nearer(k->spin, c->gas * h->fast / h->radius, 60 * dt);
			else k->spin = nearer(k->spin, 0, (5 + 100 * (c->brake + c->hand * (h->hand > 0))) * dt);
			continue;
		}
		held++;
		k->point = seen.point, k->normal = seen.normal;
		k->floor_v = s->things[seen.body.at].kind == FIXED3 ? b3Vec3_zero : b3Body_GetWorldPointVelocity(s->things[seen.body.at].id, seen.point);
		k->ahead = b3Sub(ahead, b3MulSV(b3Dot(ahead, k->normal), k->normal));
		k->ahead = b3Normalize(k->ahead);
		k->right = b3Cross(k->normal, k->ahead);
		/* The tyre pulls to the side a little below the middle of the body, not at the ground, so that a car does not fall over in each curve. */
		k->high = b3MulAdd(k->point, 0.7f * b3Dot(b3Sub(m, k->point), up), up);
		{
			/* A spring that holds its part of the body, and more when it is in all the way. */
			float part = mass / (float)c->n, omega = 2 * B3_PI * h->hertz, was = k->in, in = b3MinFloat(best, h->travel), over = b3MaxFloat(best - h->travel, 0);
			b3Vec3 arm = b3Sub(k->point, m), pv = b3Sub(b3Add(v, b3Cross(w, arm)), k->floor_v);
			float quick = b3Dot(pv, up), force = part * omega * omega * in - 2 * h->damping * part * omega * quick;
			if (over > 0) force += part * b3MinFloat(over / dt, 5) / dt * 0.5f + b3MaxFloat(-quick, 0) * part / dt * 0.5f;
			(void)was;
			k->in = in;
			k->load = b3MaxFloat(force, 0) * dt;
		}
	}
	for (int i = 0; i < c->n; i++) if (c->wheels[i].down) {
		Wheel *k = c->wheels + i;
		b3Vec3 push = b3MulSV(k->load, up);
		v = b3MulAdd(v, im, push);
		w = b3Add(w, b3MulMV(ii, b3Cross(b3Sub(k->point, m), push)));
	}
	/* What motor and brakes want of each tyre. */
	for (int i = 0; i < c->n; i++) if (c->wheels[i].down) {
		Wheel *k = c->wheels + i;
		const How *h = &k->how;
		b3Vec3 pv = b3Sub(b3Add(v, b3Cross(w, b3Sub(k->point, m))), k->floor_v);
		float speed = b3Dot(pv, k->ahead), way = c->gas < 0 ? -1.0f : 1.0f, room = b3ClampFloat((h->fast - speed * way) / (0.4f * h->fast), 0, 1), stop;
		k->want = c->gas * h->motor * mass * dt * room;
		stop = c->brake * h->brake + c->hand * h->hand;
		/* Without gas the motor holds the car a little, so that it comes to rest. */
		if (c->gas == 0) stop += 0.4f / (float)held;
		k->most_along = stop * mass * dt;
	}
	for (int round = 0; round < 6; round++) for (int i = 0; i < c->n; i++) {
		Wheel *k = c->wheels + i;
		b3Vec3 arm, pv, push;
		float hold, most, side, along, across, long_;
		if (!k->down) continue;
		hold = k->load * k->how.grip;
		/* The hand brake makes the wheel slide. */
		most = hold * k->how.side * (k->how.hand > 0 ? 1 - 0.65f * c->hand : 1);
		arm = b3Sub(k->high, m);
		pv = b3Sub(b3Add(v, b3Cross(w, arm)), k->floor_v);
		across = b3ClampFloat(k->across - b3Dot(pv, k->right) * weight(im, ii, arm, k->right), -most, most);
		side = across - k->across;
		push = b3MulSV(side, k->right);
		v = b3MulAdd(v, im, push), w = b3Add(w, b3MulMV(ii, b3Cross(arm, push)));
		arm = b3Sub(k->point, m);
		pv = b3Sub(b3Add(v, b3Cross(w, arm)), k->floor_v);
		along = b3ClampFloat(k->along - k->want - b3Dot(pv, k->ahead) * weight(im, ii, arm, k->ahead), -k->most_along, k->most_along) + k->want;
		if (k->most_along == 0) along = k->want;
		long_ = b3MaxFloat(hold * hold - (across / b3MaxFloat(k->how.side, 0.01f)) * (across / b3MaxFloat(k->how.side, 0.01f)) * 0.8f, 0);
		long_ = sqrtf(long_);
		along = b3ClampFloat(along, -long_, long_);
		push = b3MulSV(along - k->along, k->ahead);
		v = b3MulAdd(v, im, push), w = b3Add(w, b3MulMV(ii, b3Cross(arm, push)));
		k->across = across, k->along = along;
	}
	for (int i = 0; i < c->n; i++) {
		Wheel *k = c->wheels + i;
		const How *h = &k->how;
		if (k->down) {
			b3Vec3 low = b3MulAdd(b3MulSV(k->load, up), k->along, k->ahead), side = b3MulSV(k->across, k->right), pv;
			Thing *o = s->things + k->floor;
			float speed;
			b3Body_ApplyForce(t->id, b3MulSV(1 / dt, low), k->point, false);
			b3Body_ApplyForce(t->id, b3MulSV(1 / dt, side), k->high, false);
			/* What it drives on gets the same push the other way, but never more than it can take. */
			if (o->kind == FREE3) {
				b3Vec3 back = b3Neg(b3Add(low, side));
				float most = 4 * b3Body_GetMass(o->id) * 9.81f * dt, n = b3Length(back);
				b3Body_ApplyForce(o->id, b3MulSV((n > most ? most / n : 1) / dt, back), k->point, true);
			}
			pv = b3Sub(b3Add(v, b3Cross(w, b3Sub(k->point, m))), k->floor_v);
			speed = b3Dot(pv, k->ahead) / h->radius;
			k->spin = c->hand * h->hand > 0 && c->hand > 0.5f ? 0 : speed;
			/* The wheel spins when the motor is stronger than the grip. */
			if (fabsf(k->want) > k->load * h->grip * 1.05f) k->spin = nearer(speed, c->gas * h->fast / h->radius, fabsf(c->gas) * 15);
		}
		k->rolled = fmodf(k->rolled + k->spin * dt, 2 * B3_PI);
	}
}
void b2d_cars_step(Space *s, float dt) { for (int i = 0; i < s->n_cars; i++) if (s->cars[i].used) roll(s, s->cars + i, dt); }
