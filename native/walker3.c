/* Walkers: capsules that stand on their feet, for players and everybody else who walks.
   A walker is not a body that is thrown around. In each step it collects what is near, one time, and then finds its way
   between these things. Its hips and its head cannot go through anything. Its feet are a ball that rolls over steps:
   the ground under this ball tells how high it stands. In the world there is a capsule at the same place, so that rays,
   sensors and bodies meet it. */
#include "solid3.h"
#include <float.h>

#define NONE FLT_MAX
/* The capsule in the world is smaller by this, so that a walker always touches first. */
#define SLIM 0.02f
#define MOST_NEAR 384
#define MOST_WALLS 24

struct Walker {
	int used;
	unsigned at;
	/* What it is. */
	float r, h, step, steep, mass, grip, air, push, gravity;
	unsigned long long group, hits;
	/* What it wants. */
	b3Vec3 wish;
	float jump;
	int fly, thrown;
	/* Where it is. */
	b3Vec3 p, v;
	b3Quat turn;
	int ground;
	unsigned floor;
	b3Vec3 normal;
	float left; /* the time since it left the ground */
	float sag;  /* how much the picture is behind after a step */
	float dazed; /* for so long after a blow it cannot hold itself */
	/* What this step brings. */
	b3Vec3 next, next_v, next_normal;
	b3Quat next_turn;
	int next_ground;
	unsigned next_floor;
	float next_left, next_sag, next_dazed, fell;
	int n_blows;
	struct { unsigned at; b3Vec3 point, blow; int wake; } blows[8];
};

/* Something near a walker, where it will be at the end of the step. */
enum { BOX, SIDE, ROUND, OTHER };
typedef struct {
	int kind;
	unsigned at;
	b3Vec3 low, high; /* the box around it */
	unsigned open;    /* BOX: the sides without another block */
	b3Vec3 a, b, c, n; /* SIDE: a triangle */
	const b3Shape *shape; /* ROUND */
	b3Transform x;
	float r, h; /* OTHER: a walker, with its feet at a */
	float friction;
	int moves;
	float light; /* 1 / mass, for a free body */
	int blown;
} Thing3;
typedef struct {
	Space *s;
	const Walker *w;
	b3AABB box;
	float dt;
	int n;
	Thing3 *all;
	Thing3 one; /* what all sides of a shape have in common */
	b3Transform home;
} Around;

/* The line in the middle of a capsule. It always stands. */
typedef struct { float x, z, y0, y1; } Line;
typedef struct { float d; b3Vec3 n, point; int flat; } Gap;

static const Gap no_gap = { NONE, { 0, 0, 0 }, { 0, 0, 0 }, 0 };

static inline Thing3 *more(Around *a) { return a->n < MOST_NEAR ? a->all + a->n++ : NULL; }

/* How far it is from a line to things */

static Gap gap_box(const Thing3 *t, Line l) {
	float dx = l.x < t->low.x ? l.x - t->low.x : l.x > t->high.x ? l.x - t->high.x : 0;
	float dz = l.z < t->low.z ? l.z - t->low.z : l.z > t->high.z ? l.z - t->high.z : 0;
	float dy = l.y0 > t->high.y ? l.y0 - t->high.y : l.y1 < t->low.y ? l.y1 - t->low.y : 0;
	float dd = dx * dx + dy * dy + dz * dz;
	Gap g = no_gap;
	if (dd > 0) {
		/* Another block lies on the way to this one: that one is nearer. */
		unsigned need = (dx < 0 ? 1u : dx > 0 ? 2u : 0) | (dy < 0 ? 4u : dy > 0 ? 8u : 0) | (dz < 0 ? 16u : dz > 0 ? 32u : 0);
		if ((t->open & need) != need) return g;
		g.d = sqrtf(dd);
		g.n = (b3Vec3){ dx / g.d, dy / g.d, dz / g.d };
		g.point = (b3Vec3){ l.x - dx, dy > 0 ? t->high.y : dy < 0 ? t->low.y : b3MaxFloat(l.y0, t->low.y), l.z - dz };
		g.flat = (dx != 0) + (dy != 0) + (dz != 0) == 1;
	} else {
		/* The line itself is in the block: out on the shortest way that is free. */
		float way[6] = { l.x - t->low.x, t->high.x - l.x, l.y1 - t->low.y, t->high.y - l.y0, l.z - t->low.z, t->high.z - l.z };
		int best = -1;
		for (int k = 0; k < 6; k++) if ((t->open >> k & 1) && (best < 0 || way[k] < way[best])) best = k;
		if (best < 0) return g;
		g.d = -way[best];
		(&g.n.x)[best >> 1] = best & 1 ? 1 : -1;
		g.point = (b3Vec3){ l.x, l.y0, l.z };
		g.flat = 1;
	}
	return g;
}
static inline int over(const Thing3 *t, b3Vec3 p) {
	return b3Dot(b3Cross(b3Sub(t->b, t->a), b3Sub(p, t->a)), t->n) >= 0 && b3Dot(b3Cross(b3Sub(t->c, t->b), b3Sub(p, t->b)), t->n) >= 0 && b3Dot(b3Cross(b3Sub(t->a, t->c), b3Sub(p, t->c)), t->n) >= 0;
}
/* The nearest points of the line and of an edge from p to q. */
static float gap_edge(Line l, b3Vec3 p, b3Vec3 q, b3Vec3 *on_line, b3Vec3 *on_edge) {
	b3Vec3 e = b3Sub(q, p);
	float tall = l.y1 - l.y0, ee = b3LengthSquared(e), s, t = 0;
	b3Vec3 r = { l.x - p.x, l.y0 - p.y, l.z - p.z };
	float c = tall * r.y, f = b3Dot(e, r), a = tall * tall, b = tall * e.y, d = a * ee - b * b;
	if (a > 0 && d > 1e-9f * a * ee) t = b3ClampFloat((b * f - c * ee) / d, 0, 1);
	s = ee > 0 ? (b * t + f) / ee : 0;
	if (s < 0) s = 0, t = a > 0 ? b3ClampFloat(-c / a, 0, 1) : 0;
	else if (s > 1) s = 1, t = a > 0 ? b3ClampFloat((b - c) / a, 0, 1) : 0;
	*on_line = (b3Vec3){ l.x, l.y0 + tall * t, l.z };
	*on_edge = b3MulAdd(p, s, e);
	return b3DistanceSquared(*on_line, *on_edge);
}
static Gap gap_side(const Thing3 *t, Line l, float reach) {
	b3Vec3 low = { l.x, l.y0, l.z }, high = { l.x, l.y1, l.z }, near;
	float s0 = b3Dot(t->n, b3Sub(low, t->a)), s1 = b3Dot(t->n, b3Sub(high, t->a)), first = b3MinFloat(s0, s1), last = b3MaxFloat(s0, s1), best = NONE;
	Gap g = no_gap;
	/* Behind it, nothing happens. */
	if (last < 0 || first > reach) return g;
	if (first < 0) {
		b3Vec3 in = b3Lerp(low, high, s0 / (s0 - s1));
		if (over(t, in)) return (Gap){ first, t->n, in, 1 };
	} else {
		near = b3MulSub(s0 < s1 ? low : high, first, t->n);
		if (over(t, near)) return (Gap){ first, t->n, near, 1 };
	}
	for (int k = 0; k < 3; k++) {
		b3Vec3 on, edge;
		float dd = gap_edge(l, k == 0 ? t->a : k == 1 ? t->b : t->c, k == 0 ? t->b : k == 1 ? t->c : t->a, &on, &edge);
		if (dd < best) best = dd, g.point = edge, g.n = b3Sub(on, edge);
	}
	g.d = sqrtf(best);
	if (g.d > 1e-5f) g.n = b3MulSV(1 / g.d, g.n);
	else g.n = t->n;
	g.flat = b3Dot(g.n, t->n) > 0.9999f;
	return g;
}
static Gap gap_round(const Thing3 *t, Line l) {
	b3Vec3 line[2] = { b3InvTransformPoint(t->x, (b3Vec3){ l.x, l.y0, l.z }), b3InvTransformPoint(t->x, (b3Vec3){ l.x, l.y1, l.z }) };
	b3DistanceInput in = { 0 };
	b3SimplexCache cache = { 0 };
	b3DistanceOutput o;
	Gap g = no_gap;
	in.proxyA = b3MakeShapeProxy(t->shape);
	in.proxyB = (b3ShapeProxy){ line, l.y1 > l.y0 ? 2 : 1, 0 };
	in.transform = b3Transform_identity;
	o = b3ShapeDistance(&in, &cache, NULL, 0);
	if (o.distance > 1e-5f) {
		g.d = o.distance - in.proxyA.radius;
		g.n = b3RotateVector(t->x.q, o.normal);
		g.point = b3MulAdd(b3TransformPoint(t->x, o.pointA), in.proxyA.radius, g.n);
		return g;
	}
	/* The line is in the thing: away from its middle, to the side. */
	{
		b3Vec3 m = b3TransformPoint(t->x, t->shape->localCentroid);
		float dx = l.x - m.x, dz = l.z - m.z, d = sqrtf(dx * dx + dz * dz);
		g.d = -in.proxyA.radius;
		g.n = d > 1e-4f ? (b3Vec3){ dx / d, 0, dz / d } : (b3Vec3){ 1, 0, 0 };
		g.point = (b3Vec3){ l.x, l.y0, l.z };
	}
	return g;
}
static Gap gap_other(const Thing3 *t, Line l) {
	float dx = l.x - t->a.x, dz = l.z - t->a.z, y0 = t->a.y + t->r, y1 = t->a.y + t->h - t->r, dy = l.y0 > y1 ? l.y0 - y1 : l.y1 < y0 ? l.y1 - y0 : 0;
	float d = sqrtf(dx * dx + dy * dy + dz * dz);
	Gap g = no_gap;
	g.d = d - t->r;
	/* Two at the same place: the one with the larger number goes to the right. */
	g.n = d > 1e-4f ? (b3Vec3){ dx / d, dy / d, dz / d } : (b3Vec3){ t->open ? 1 : -1, 0, 0 };
	g.point = b3MulSub((b3Vec3){ l.x, dy > 0 ? l.y0 : dy < 0 ? l.y1 : b3MaxFloat(l.y0, y0), l.z }, g.d, g.n);
	return g;
}
/* The gap between a line and a thing, or NONE when it is more than `reach`. */
static inline Gap gap_to(const Thing3 *t, Line l, float reach) {
	if (l.x + reach < t->low.x || l.x - reach > t->high.x || l.z + reach < t->low.z || l.z - reach > t->high.z || l.y1 + reach < t->low.y || l.y0 - reach > t->high.y) return no_gap;
	switch (t->kind) {
	case BOX: return gap_box(t, l);
	case SIDE: return gap_side(t, l, reach);
	case ROUND: return gap_round(t, l);
	default: return gap_other(t, l);
	}
}

/* Collect what is near */

static bool side_near(b3Vec3 a, b3Vec3 b, b3Vec3 c, int index, void *to) {
	Around *all = to;
	Thing3 *t;
	b3Vec3 n;
	float size;
	(void)index;
	if (!(all->home.q.v.x == 0.0f && all->home.q.v.y == 0.0f && all->home.q.v.z == 0.0f && all->home.p.x == 0.0f && all->home.p.y == 0.0f && all->home.p.z == 0.0f)) {
		a = b3TransformPoint(all->home, a), b = b3TransformPoint(all->home, b), c = b3TransformPoint(all->home, c);
	}
	n = b3Cross(b3Sub(b, a), b3Sub(c, a));
	size = b3Length(n);
	if (!(size > 1e-9f) || !(t = more(all))) return true;
	*t = all->one;
	t->kind = SIDE;
	t->a = a, t->b = b, t->c = c;
	t->n = b3MulSV(1.0f / size, n);
	t->low = b3Min(a, b3Min(b, c)), t->high = b3Max(a, b3Max(b, c));
	return true;
}
static int cell_in(float v, int low, int high) { return v > (float)low ? v < (float)high ? (int)floorf(v) : high : low; }
/* The blocks near, when the grid does not lean. */
static void blocks_near(Around *all, const Blocks *b) {
	b3Vec3 o = all->home.p;
	float k = 1 / b->size;
	int x0 = cell_in((all->box.lowerBound.x - o.x) * k - (float)b->x, 0, 16), x1 = cell_in((all->box.upperBound.x - o.x) * k - (float)b->x, -1, 15);
	int y0 = cell_in((all->box.lowerBound.y - o.y) * k - (float)b->y, 0, 16), y1 = cell_in((all->box.upperBound.y - o.y) * k - (float)b->y, -1, 15);
	int z0 = cell_in((all->box.lowerBound.z - o.z) * k - (float)b->z, 0, 16), z1 = cell_in((all->box.upperBound.z - o.z) * k - (float)b->z, -1, 15);
	unsigned wide;
	if (x0 > x1) return;
	wide = ((2u << x1) - (1u << x0)) << 1;
	for (int y = y0; y <= y1; y++) for (int z = z0; z <= z1; z++) {
		unsigned r = b->rows[y + 1][z + 1], left = r & wide;
		unsigned hid[6] = { r << 1, r >> 1, b->rows[y][z + 1], b->rows[y + 2][z + 1], b->rows[y + 1][z], b->rows[y + 1][z + 2] };
		while (left) {
			int bit = __builtin_ctz(left), x = bit - 1;
			unsigned open = 0;
			Thing3 *t;
			left &= left - 1;
			for (int n = 0; n < 6; n++) open |= (~hid[n] >> bit & 1) << n;
			if (!open || !(t = more(all))) continue;
			*t = all->one;
			t->kind = BOX;
			t->open = open;
			t->low = (b3Vec3){ o.x + (float)(b->x + x) * b->size, o.y + (float)(b->y + y) * b->size, o.z + (float)(b->z + z) * b->size };
			t->high = (b3Vec3){ o.x + (float)(b->x + x + 1) * b->size, o.y + (float)(b->y + y + 1) * b->size, o.z + (float)(b->z + z + 1) * b->size };
		}
	}
}
/* Where a body will be at the end of the step. */
static b3Transform soon(const b3World *w, int body, float dt, b3Vec3 *speed, b3Vec3 *spin) {
	b3Body *b = w->bodies.data + body;
	b3Transform x = b3GetBodyTransformQuick((b3World *)w, b);
	b3BodyState *st = b->type == b3_staticBody ? NULL : b3GetBodyState((b3World *)w, b);
	*speed = *spin = b3Vec3_zero;
	if (st) {
		b3BodySim *sim = b3GetBodySim((b3World *)w, b);
		b3Vec3 m;
		*speed = st->linearVelocity, *spin = st->angularVelocity;
		m = b3MulAdd(sim->center, dt, *speed);
		x.q = b3IntegrateRotation(x.q, b3MulSV(dt, *spin));
		x.p = b3Sub(m, b3RotateVector(x.q, sim->localCenter));
	}
	return x;
}
static bool shape_near(int proxy, uint64_t user, void *to) {
	Around *all = to;
	const b3World *w = all->s->world;
	const b3Shape *sh = w->shapes.data + user;
	const Walker *me = all->w;
	unsigned at = thing_of(w, sh);
	const Thing *th = all->s->things + at;
	b3Vec3 v, spin;
	Thing3 *t;
	(void)proxy;
	if (at == me->at || sh->sensorIndex != B3_NULL_INDEX || !(sh->filter.categoryBits & me->hits) || !(sh->filter.maskBits & me->group)) return true;
	if (th->walker >= 0) {
		const Walker *o = all->s->walkers + th->walker;
		if (!(t = more(all))) return true;
		*t = (Thing3){ .kind = OTHER, .at = at, .r = o->r, .h = o->h, .a = o->p, .open = at < me->at };
		t->low = (b3Vec3){ o->p.x - o->r, o->p.y, o->p.z - o->r }, t->high = (b3Vec3){ o->p.x + o->r, o->p.y + o->h, o->p.z + o->r };
		return true;
	}
	all->one = (Thing3){ .at = at, .friction = sh->material.friction };
	all->home = soon(w, sh->bodyId, all->dt, &v, &spin);
	all->one.moves = b3LengthSquared(v) + b3LengthSquared(spin) > 0;
	if (th->kind == FREE3) all->one.light = b3GetBodySim((b3World *)w, w->bodies.data + sh->bodyId)->invMass, all->one.moves = 1;
	if (sh->type == b3_heightShape) {
		b3Quat q = all->home.q;
		int no_rot = q.v.x == 0.0f && q.v.y == 0.0f && q.v.z == 0.0f;
		if (sh->heightField->grid == GRID_BLOCKS && no_rot) blocks_near(all, (const Blocks *)sh->heightField);
		else if (no_rot && all->home.p.x == 0.0f && all->home.p.y == 0.0f && all->home.p.z == 0.0f) b2d_grid_query(sh->heightField, all->box, side_near, all);
		else b2d_grid_query(sh->heightField, b3AABB_Transform(b3InvertTransform(all->home), all->box), side_near, all);
	} else if (sh->type == b3_meshShape) {
		b3QueryMesh(&sh->mesh, b3AABB_Transform(b3InvertTransform(all->home), all->box), side_near, all);
	} else if (sh->type != b3_compoundShape && (t = more(all))) {
		b3AABB box = b3ComputeShapeAABB(sh, all->home);
		*t = all->one;
		t->kind = ROUND;
		t->shape = sh;
		t->x = all->home;
		t->low = box.lowerBound, t->high = box.upperBound;
	}
	return true;
}

/* Walls: the walker stays on the side to which `n` looks. */

typedef struct { b3Vec3 n; float off, push, speed; } Wall;
typedef struct { Wall w[MOST_WALLS]; int n; } Walls;

static void add_wall(Walls *w, b3Vec3 n, float off, float speed) {
	for (int k = 0; k < w->n; k++) if (b3Dot(w->w[k].n, n) > 0.99999f) {
		if (off > w->w[k].off) w->w[k].off = off, w->w[k].speed = speed;
		return;
	}
	if (w->n < MOST_WALLS) w->w[w->n++] = (Wall){ n, off, 0, speed };
}
/* The place nearest to `to` that is on the right side of all walls. */
static b3Vec3 settle(Walls *w, b3Vec3 to) {
	b3Vec3 x = to;
	for (int k = 0; k < w->n; k++) w->w[k].push = 0;
	for (int round = 0; round < 24; round++) {
		float moved = 0;
		for (int k = 0; k < w->n; k++) {
			Wall *l = w->w + k;
			float need = l->off - b3Dot(l->n, x), push = b3MaxFloat(l->push + need, 0), change = push - l->push;
			l->push = push;
			x = b3MulAdd(x, change, l->n);
			moved = b3MaxFloat(moved, fabsf(change));
		}
		if (moved < 1e-5f) break;
	}
	return x;
}
/* Take away the speed into the walls that hold it back. */
static b3Vec3 clip(const Walls *w, b3Vec3 v) {
	b3Vec3 was = v;
	for (int round = 0; round < 4; round++) {
		int done = 1;
		for (int k = 0; k < w->n; k++) {
			const Wall *l = w->w + k;
			float into = b3Dot(v, l->n) - l->speed;
			if (l->push > 0 && into < -1e-5f) v = b3MulSub(v, into, l->n), done = 0;
		}
		if (done) return v;
	}
	/* A corner: it holds. */
	return b3Dot(v, was) < 0 ? b3Vec3_zero : v;
}

typedef struct {
	Around all;
	Walker *w;
	b3Vec3 floor_v; /* of what it stands on */
	b3Vec3 was;     /* where it began, carried by the floor */
	b3Vec3 crowd;   /* how other walkers push it */
} Go;

static Line body_line(const Walker *w, b3Vec3 p, float lift) {
	float y0 = p.y + b3MinFloat(lift + w->r, w->h - w->r), y1 = p.y + w->h - w->r;
	return (Line){ p.x, p.z, y0, b3MaxFloat(y0, y1) };
}
/* The speed of a thing at a point, and its weight against the walker. */
static b3Vec3 speed_at(const Go *g, const Thing3 *t, b3Vec3 point) {
	const b3World *w = g->all.s->world;
	b3Body *b;
	b3BodyState *st;
	if (!t->moves) return b3Vec3_zero;
	b = w->bodies.data + (g->all.s->things[t->at].id.index1 - 1);
	st = b3GetBodyState((b3World *)w, b);
	return st ? b3Add(st->linearVelocity, b3Cross(st->angularVelocity, b3Sub(point, b3GetBodySim((b3World *)w, b)->center))) : b3Vec3_zero;
}
/* A free body and the walker meet: each gets its part of the blow. Returns how fast the body goes then, along `n`. */
static float blow(Go *g, Thing3 *t, const Gap *gap) {
	Walker *w = g->w;
	b3Vec3 v = speed_at(g, t, gap->point);
	float body = b3Dot(v, gap->n), mine = b3Dot(w->next_v, gap->n), both = 1 / (t->light + 1 / w->mass);
	/* What the legs give is limited; what a body brings with it is not. */
	float push = b3MinFloat(both * b3MaxFloat(b3MinFloat(body, 0) - mine, 0), w->push * g->all.dt), hit = both * b3MaxFloat(body - b3MaxFloat(mine, 0), 0);
	if (t->blown) return b3MinFloat(body, 0);
	t->blown = 1;
	if (push + hit > 0 && w->n_blows < 8) {
		w->blows[w->n_blows].at = t->at;
		w->blows[w->n_blows].point = gap->point;
		w->blows[w->n_blows].blow = b3MulSV(-(push + hit), gap->n);
		w->blows[w->n_blows++].wake = 1;
	}
	if (hit > 0) {
		w->next_v = b3MulAdd(w->next_v, hit / w->mass, gap->n);
		w->next_dazed = b3MaxFloat(w->next_dazed, b3MinFloat(0.05f * hit / w->mass, 0.5f));
	}
	return b3MinFloat(body - (push + hit) * t->light, 0) ;
}
static inline int feather(const Go *g, const Thing3 *t) { return t->light * g->w->mass > 25; }

/* Ground at a point: the highest that is not above `high` and not below `low`. */
static int ground_at(const Go *g, float x, float z, float low, float high, float *y, b3Vec3 *n) {
	int found = 0;
	*y = low;
	for (int k = 0; k < g->all.n; k++) {
		const Thing3 *t = g->all.all + k;
		float h;
		b3Vec3 up = { 0, 1, 0 };
		if (x < t->low.x - 0.001f || x > t->high.x + 0.001f || z < t->low.z - 0.001f || z > t->high.z + 0.001f || t->high.y < *y || t->low.y > high || t->kind == OTHER) continue;
		if (t->kind == BOX) {
			if (!(t->open & 8)) continue;
			h = t->high.y;
		} else if (t->kind == SIDE) {
			b3Vec3 p = { x, 0, z };
			if (t->n.y < 0.01f) continue;
			p.y = t->a.y - (t->n.x * (x - t->a.x) + t->n.z * (z - t->a.z)) / t->n.y;
			if (!over(t, p)) continue;
			h = p.y, up = t->n;
		} else {
			b3RayCastInput in = { { x, high + 0.01f, z }, { 0, low - high - 0.02f, 0 }, 1 };
			b3CastOutput o = b3RayCastShape(t->shape, t->x, &in);
			if (!o.hit || o.fraction == 0) continue;
			h = o.point.y, up = o.normal;
		}
		if (h <= high && h >= *y) *y = h, *n = up, found = 1;
	}
	return found;
}
/* The feet touch the side of something. Can they go onto it? */
static int climbs(const Go *g, const Gap *gap, float feet, b3Vec3 *n, float *top) {
	float side = sqrtf(gap->n.x * gap->n.x + gap->n.z * gap->n.z);
	b3Vec3 in = gap->point;
	if (side > 1e-3f) in.x -= gap->n.x / side * 0.02f, in.z -= gap->n.z / side * 0.02f;
	return ground_at(g, in.x, in.z, gap->point.y - 0.05f, feet + g->w->step + 0.002f, top, n) && n->y >= g->w->steep;
}

/* An edge of a flat wall is no wall of its own. */
static int on_flat(const Gap *gaps, int n, const Gap *g) {
	for (int k = 0; k < n; k++) if (gaps[k].flat && gaps[k].d <= g->d && fabsf(b3Dot(gaps[k].n, b3Sub(g->point, gaps[k].point))) < 0.002f) return 1;
	return 0;
}

/* Walkers that are in each other go apart, each a part of the way. */
static b3Vec3 crowd(const Go *g) {
	const Walker *w = g->w;
	b3Vec3 out = b3Vec3_zero;
	float n;
	for (int k = 0; k < g->all.n; k++) {
		const Thing3 *t = g->all.all + k;
		float dx, dz, far, over;
		if (t->kind != OTHER || t->a.y > g->was.y + w->h - 0.05f || t->a.y + t->h < g->was.y + 0.05f) continue;
		dx = g->was.x - t->a.x, dz = g->was.z - t->a.z, far = sqrtf(dx * dx + dz * dz), over = w->r + t->r - far;
		if (over <= 0) continue;
		if (far > 1e-4f) out.x += dx / far * over, out.z += dz / far * over;
		else out.x += t->open ? over : -over;
	}
	out = b3MulSV(0.3f, out);
	n = b3Length(out);
	return n > 0.1f ? b3MulSV(0.1f / n, out) : out;
}

/* Go to a place while standing on the ground: only walls count, and they push to the side. */
static b3Vec3 go_flat(Go *g, Walls *walls, b3Vec3 to) {
	Walker *w = g->w;
	b3Vec3 x = to;
	for (int round = 0; round < 5; round++) {
		Gap gaps[MOST_NEAR];
		int which[MOST_NEAR], n = 0, wrong = 0;
		Line whole = body_line(w, x, 0), hips = body_line(w, x, w->step);
		for (int k = 0; k < g->all.n; k++) {
			Thing3 *t = g->all.all + k;
			Gap f = gap_to(t, t->kind == OTHER ? hips : whole, w->r + (t->kind == OTHER ? 1 : 0));
			float need = t->kind == OTHER ? w->r + 1 : w->r - 0.0005f;
			if (f.d >= need) continue;
			if (t->kind != OTHER) {
				/* The ground under the feet, and steps. */
				Gap up = gap_to(t, hips, w->r);
				if (up.d < w->r - 0.0005f) f = up;
				else {
					b3Vec3 lean;
					float top;
					if (f.n.y >= w->steep || climbs(g, &f, x.y, &lean, &top)) continue;
				}
			}
			which[n] = k, gaps[n++] = f;
		}
		for (int i = 0; i < n; i++) {
			Thing3 *t = g->all.all + which[i];
			Gap f = gaps[i];
			float side = sqrtf(f.n.x * f.n.x + f.n.z * f.n.z), speed = 0, need;
			b3Vec3 out;
			if (!f.flat && t->kind == SIDE && on_flat(gaps, n, &f)) continue;
			if (side > 0.2f) out = (b3Vec3){ f.n.x / side, 0, f.n.z / side };
			else {
				/* Something right above: back to where it came from. */
				b3Vec3 back = { g->was.x - to.x, 0, g->was.z - to.z };
				float far = b3Length(back);
				if (far < 1e-5f) continue;
				out = b3MulSV(1 / far, back), side = 1;
			}
			if (t->kind == OTHER) {
				/* Two walkers: each may go half of the way that is between them. */
				float dx = g->was.x - t->a.x, dz = g->was.z - t->a.z, far = sqrtf(dx * dx + dz * dz), room;
				if (far > 1e-4f) out = (b3Vec3){ dx / far, 0, dz / far };
				room = far - w->r - t->r;
				need = b3MinFloat(b3Dot(out, g->was) - b3MaxFloat(room, 0) * 0.5f, b3Dot(out, b3Add(g->was, g->crowd)));
				if (b3Dot(out, x) >= need - 1e-5f) continue;
				add_wall(walls, out, need, 0);
				wrong = 1;
				continue;
			}
			if (t->light > 0) {
				speed = blow(g, t, &f);
				if (feather(g, t)) continue;
			} else if (t->moves) speed = b3Dot(speed_at(g, t, f.point), out);
			need = b3Dot(out, x) + b3MinFloat((w->r - f.d) / side, 2 * w->r);
			/* A body that gives way lets the walker go on with it. */
			if (t->light > 0) need += speed * g->all.dt;
			if (b3Dot(out, x) >= need - 1e-5f) continue;
			add_wall(walls, out, need, speed - b3Dot(g->floor_v, out));
			wrong = 1;
		}
		if (!wrong) break;
		x = settle(walls, to);
		x.y = to.y;
	}
	return x;
}

/* Let the ball of the feet fall from `up` above `p`, and see what holds it. Returns 0 when nothing does. */
static int stand(Go *g, b3Vec3 p, float up, float down, int air, b3Vec3 way, float *y, b3Vec3 *lean, unsigned *floor, float *friction) {
	Walker *w = g->w;
	float r = w->r - 0.01f, top = p.y + up + r, best = NONE;
	float fall[MOST_NEAR];
	Gap at[MOST_NEAR];
	int good = -1;
	for (int k = 0; k < g->all.n; k++) {
		const Thing3 *t = g->all.all + k;
		float gone = 0;
		Gap f = no_gap;
		fall[k] = NONE;
		if (t->kind == OTHER || feather(g, t) || p.x + r < t->low.x || p.x - r > t->high.x || p.z + r < t->low.z || p.z - r > t->high.z || t->low.y > top || t->high.y < p.y - down) continue;
		if (t->kind == BOX) {
			/* The way is known at once. */
			float dx = p.x < t->low.x ? p.x - t->low.x : p.x > t->high.x ? p.x - t->high.x : 0, dz = p.z < t->low.z ? p.z - t->low.z : p.z > t->high.z ? p.z - t->high.z : 0, dd = dx * dx + dz * dz, h;
			unsigned need = 8u | (dx < 0 ? 1u : dx > 0 ? 2u : 0) | (dz < 0 ? 16u : dz > 0 ? 32u : 0);
			if (dd >= r * r || (t->open & need) != need) continue;
			h = sqrtf(r * r - dd);
			gone = top - t->high.y - h;
			if (gone < 0 || gone > up + down) continue;
			f.d = r, f.n = (b3Vec3){ dx / r, h / r, dz / r }, f.point = (b3Vec3){ p.x - dx, t->high.y, p.z - dz };
		} else {
			int round = 0;
			for (; round < 12; round++) {
				f = gap_to(t, (Line){ p.x, p.z, top - gone, top - gone }, NONE / 4);
				if (f.d - r < 0.0004f) break;
				if (f.n.y < 0.02f || f.d == NONE) { f.d = NONE; break; }
				gone += (f.d - r) / f.n.y;
				if (gone > up + down) { f.d = NONE; break; }
			}
			if (f.d == NONE || (round == 0 && f.d < r - 0.02f) || f.n.y < 0.02f) continue;
		}
		fall[k] = gone, at[k] = f;
		best = b3MinFloat(best, gone);
	}
	if (best == NONE) return 0;
	for (int k = 0; k < g->all.n; k++) {
		const Thing3 *t = g->all.all + k;
		b3Vec3 n;
		float high, slow;
		if (fall[k] > best + 0.015f) continue;
		n = at[k].n;
		if (n.y < w->steep || t->kind != SIDE || !at[k].flat) {
			/* An edge: what counts is the ground behind it. */
			if (!climbs(g, &at[k], p.y, &n, &high)) {
				if (at[k].n.y < w->steep) continue;
				n = at[k].n;
			}
			/* Whoever stands still with less than half a foot on an edge slides off. */
			slow = way.x * way.x + way.z * way.z;
			if (at[k].n.y < (air ? 0.5f : 0.6f) && (air || slow < 0.01f)) continue;
		}
		if (good < 0 || n.y > lean->y + 0.001f || (n.y > lean->y - 0.001f && fall[k] < fall[good])) good = k, *lean = n;
	}
	if (good < 0) return 0;
	*y = top - best - r;
	*floor = g->all.all[good].at;
	*friction = g->all.all[good].friction;
	return 1;
}
/* Whether the head has room at this place. */
static int fits(Go *g, b3Vec3 p) {
	Line hips = body_line(g->w, p, g->w->step);
	for (int k = 0; k < g->all.n; k++) {
		Thing3 *t = g->all.all + k;
		Gap f;
		if (t->kind == OTHER || t->light > 0) continue;
		f = gap_to(t, hips, g->w->r);
		if (f.d < g->w->r - 0.01f && f.n.y < -0.1f) return 0;
	}
	return 1;
}
/* Go to a place in the air: everything counts, with its real direction. */
static b3Vec3 go_free(Go *g, Walls *walls, b3Vec3 to) {
	Walker *w = g->w;
	b3Vec3 x = to;
	for (int round = 0; round < 5; round++) {
		Gap gaps[MOST_NEAR];
		int which[MOST_NEAR], n = 0, wrong = 0;
		Line whole = body_line(w, x, 0);
		for (int k = 0; k < g->all.n; k++) {
			Gap f = gap_to(g->all.all + k, whole, w->r);
			if (f.d < w->r - 0.0005f) which[n] = k, gaps[n++] = f;
		}
		for (int i = 0; i < n; i++) {
			Thing3 *t = g->all.all + which[i];
			Gap f = gaps[i];
			float speed = 0, need = b3Dot(f.n, x) + b3MinFloat(w->r - f.d, 2 * w->r);
			if (!f.flat && t->kind == SIDE && on_flat(gaps, n, &f)) continue;
			/* Two that meet in the air: they stop each other, and go apart slowly. */
			if (t->kind == OTHER) need = b3Dot(f.n, x) + b3MinFloat((w->r - f.d) * 0.3f, 0.1f);
			else if (t->light > 0) {
				speed = blow(g, t, &f);
				if (feather(g, t)) continue;
				need += speed * g->all.dt;
			} else if (t->moves) speed = b3Dot(speed_at(g, t, f.point), f.n);
			if (b3Dot(f.n, x) >= need - 1e-5f) continue;
			add_wall(walls, f.n, need, speed);
			wrong = 1;
		}
		if (!wrong) break;
		x = settle(walls, to);
	}
	return x;
}
static b3Vec3 toward(b3Vec3 v, b3Vec3 want, float most) {
	b3Vec3 d = b3Sub(want, v);
	float n = b3Length(d);
	return n <= most ? want : b3MulAdd(v, most / n, d);
}

/* One step of one walker. It only reads the world, so that many threads can do it. */
static void walk(Space *s, Walker *w, float dt) {
	Thing3 near[MOST_NEAR];
	Go g = { .w = w, .floor_v = { 0, 0, 0 } };
	b3Vec3 p = w->p, v = w->v, low, high, carry = b3Vec3_zero, wish = w->wish;
	float pull = s->gravity.y * w->gravity, friction = 0.6f, down = w->ground ? w->step : 0.03f;
	int ground = w->ground && !w->fly;
	w->n_blows = 0;
	w->fell = 0;
	w->next_turn = w->turn;
	w->next_sag = w->sag * (1 - b3MinFloat(12 * dt, 1));
	if (fabsf(w->next_sag) < 0.0005f) w->next_sag = 0;
	w->next_dazed = b3MaxFloat(w->dazed - dt, 0);
	w->next_floor = NOBODY;
	w->next_normal = (b3Vec3){ 0, 1, 0 };

	/* What it stands on takes it along. */
	if (ground && w->floor != NOBODY && s->things[w->floor].serial) {
		int body = s->things[w->floor].id.index1 - 1;
		if (s->world->bodies.data[body].type != b3_staticBody) {
			b3Vec3 fv, spin;
			b3Transform was = b3GetBodyTransformQuick(s->world, s->world->bodies.data + body), now = soon(s->world, body, dt, &fv, &spin);
			if (b3LengthSquared(fv) + b3LengthSquared(spin) > 1e-8f) {
				b3Vec3 to = b3TransformPoint(now, b3InvTransformPoint(was, p));
				b3CosSin turn = b3ComputeCosSin(spin.y * dt * 0.5f);
				carry = b3Sub(to, p);
				if (b3Length(carry) > 2) carry = b3Vec3_zero;
				g.floor_v = b3MulSV(1 / dt, carry);
				if (spin.y != 0) w->next_turn = b3NormalizeQuat(b3MulQuat((b3Quat){ { 0, turn.sine, 0 }, turn.cosine }, w->turn));
			}
		}
	}
	if (w->jump > 0) v.y = b3MaxFloat(v.y, g.floor_v.y) + w->jump;
	if (w->jump > 0 || w->thrown) ground = 0, down = 0;

	/* The speed that it gets. */
	if (w->fly) v = toward(v, wish, w->grip * dt);
	else {
		b3Vec3 flat = { v.x, 0, v.z }, want = { wish.x, 0, wish.z };
		if (ground) {
			const Thing *t = w->floor != NOBODY && s->things[w->floor].serial ? s->things + w->floor : NULL;
			if (t && !t->grid) {
				int shape = s->world->bodies.data[t->id.index1 - 1].headShapeId;
				if (shape != B3_NULL_INDEX) friction = s->world->shapes.data[shape].material.friction;
			} else if (t) friction = t->is_blocks ? ((BlockWorld *)t->grid)->s.friction : friction;
			want.x += g.floor_v.x, want.z += g.floor_v.z;
			flat = toward(flat, want, (w->dazed > 0 ? b3MinFloat(w->grip, 10) : w->grip) * dt * b3ClampFloat(friction / 0.4f, 0.03f, 1));
			v = (b3Vec3){ flat.x, g.floor_v.y, flat.z };
		} else {
			if (want.x != 0 || want.z != 0) flat = toward(flat, want, w->air * dt);
			v.x = flat.x, v.z = flat.z;
			v.y = b3MaxFloat(v.y + pull * dt, -100);
		}
	}
	w->next_v = v;

	/* Everything that it can reach in this step. */
	{
		b3Vec3 d = b3MulSV(dt, v);
		float side = w->r + 0.1f;
		low = b3Min(p, b3Add(p, b3Min(d, carry))), high = b3Max(p, b3Add(p, b3Max(d, carry)));
		low = b3Sub(low, (b3Vec3){ side, down + 0.1f, side }), high = b3Add(high, (b3Vec3){ side, w->h + (ground ? w->step : 0) + 0.1f, side });
	}
	g.all = (Around){ .s = s, .w = w, .box = { low, high }, .dt = dt, .n = 0, .all = near };
	for (int k = 0; k < 3; k++) b3DynamicTree_Query(&s->world->broadPhase.trees[k], g.all.box, w->hits, false, shape_near, &g.all);

	if (ground) {
		b3Vec3 own = { v.x - g.floor_v.x, 0, v.z - g.floor_v.z }, x, start, lean = { 0, 1, 0 };
		float far = b3Length(own) * dt, y = p.y + carry.y, was_y;
		int parts = b3ClampInt((int)ceilf(far / (0.5f * w->r)), 1, 16), held = 1;
		unsigned floor = NOBODY;
		x = start = g.was = b3Add(p, carry);
		was_y = x.y;
		for (int part = 0; part < parts && held; part++) {
			Walls walls = { .n = 0 };
			b3Vec3 from = x, step = b3MulSV(dt / (float)parts, own);
			g.was = from;
			g.crowd = crowd(&g);
			x = go_flat(&g, &walls, b3Add(b3Add(from, step), g.crowd));
			/* A blow of a body can change the speed. */
			own.x += w->next_v.x - v.x, own.z += w->next_v.z - v.z, v = w->next_v;
			held = stand(&g, x, w->step, w->step, 0, own, &y, &lean, &floor, &friction);
			if (held && y > x.y + 0.002f && !fits(&g, (b3Vec3){ x.x, y, x.z })) {
				/* No room for the head up there. */
				x = from, own = b3Vec3_zero;
				held = stand(&g, x, w->step, w->step, 0, own, &y, &lean, &floor, &friction);
				part = parts;
			}
			own = clip(&walls, own);
			own.y = 0;
			if (held) x.y = y;
		}
		w->next = x;
		w->next_v = b3Add(own, g.floor_v);
		w->next_ground = held;
		w->next_left = held ? 0 : dt;
		if (held) {
			/* What a slope makes is smooth. The rest is a step, and the picture follows a little later. */
			float slope = -(w->normal.x * (x.x - start.x) + w->normal.z * (x.z - start.z)) / b3MaxFloat(w->normal.y, 0.3f), jump = x.y - was_y - slope;
			w->next_floor = floor;
			w->next_normal = lean;
			if (fabsf(jump) > 0.01f) w->next_sag = b3ClampFloat(w->next_sag + jump, -1.2f * w->step, 1.2f * w->step);
			if (floor != NOBODY && s->things[floor].kind == FREE3 && w->n_blows < 8) {
				/* It has a weight. A body that sleeps under it sleeps on. */
				float weight = b3MinFloat(w->mass, 4 * b3Body_GetMass(s->things[floor].id));
				w->blows[w->n_blows].at = floor;
				w->blows[w->n_blows].point = x;
				w->blows[w->n_blows].blow = (b3Vec3){ 0, b3MinFloat(pull, 0) * dt * weight, 0 };
				w->blows[w->n_blows++].wake = floor != w->floor;
			}
		}
	} else {
		b3Vec3 x = p;
		int parts;
		float bend = w->fly ? 0 : 0.5f * pull * dt * dt, fell;
		g.was = p;
		v = w->next_v;
		fell = -v.y;
		parts = b3ClampInt((int)ceilf(b3Length(v) * dt / (0.4f * w->r)), 1, 64);
		for (int part = 0; part < parts; part++) {
			Walls walls = { .n = 0 };
			b3Vec3 d = b3MulSV(dt / (float)parts, v);
			/* The speed is the one at the end of the step. */
			d.y -= bend / (float)parts;
			w->next_v = v;
			x = go_free(&g, &walls, b3Add(x, d));
			v = clip(&walls, w->next_v);
		}
		w->next = x;
		w->next_v = v;
		w->next_ground = 0;
		w->next_left = w->left + dt;
		if (!w->fly && v.y <= 0.3f) {
			b3Vec3 lean = { 0, 1, 0 };
			unsigned floor = NOBODY;
			float y;
			if (stand(&g, x, 0.1f, 0.03f, 1, (b3Vec3){ wish.x, 0, wish.z }, &y, &lean, &floor, &friction) && (y <= x.y + 0.01f || fits(&g, (b3Vec3){ x.x, y, x.z }))) {
				b3Vec3 fv = b3Vec3_zero;
				if (floor != NOBODY && s->things[floor].kind != FIXED3) fv = b3Body_GetWorldPointVelocity(s->things[floor].id, x);
				/* A floor that goes down faster does not hold it. */
				if (v.y <= fv.y + 0.3f) {
					w->next.y = y;
					w->next_ground = 1;
					w->next_left = 0;
					w->next_floor = floor;
					w->next_normal = lean;
					w->fell = b3MaxFloat(fell + fv.y, 0);
					w->next_v.y = fv.y;
					if (floor != NOBODY && s->things[floor].kind == FREE3 && w->n_blows < 8) {
						float m = b3Body_GetMass(s->things[floor].id), both = w->mass * m / (w->mass + m);
						w->blows[w->n_blows].at = floor;
						w->blows[w->n_blows].point = x;
						w->blows[w->n_blows].blow = (b3Vec3){ 0, -both * w->fell, 0 };
						w->blows[w->n_blows++].wake = 1;
					}
				}
			}
		}
	}
	if (!fine3(w->next) || !fine3(w->next_v)) w->next = w->p, w->next_v = b3Vec3_zero;
	w->next = bound3(w->next, FAR3);
}
static void take(Space *s, Walker *w, float dt) {
	Thing *t = s->things + w->at;
	for (int k = 0; k < w->n_blows; k++) {
		Thing *o = s->things + w->blows[k].at;
		if (o->serial) b3Body_ApplyLinearImpulse(o->id, w->blows[k].blow, w->blows[k].point, w->blows[k].wake);
	}
	if (w->next_ground && !w->ground && w->fell > 0.5f) b2d_hear(s, w->at, w->next_floor, w->next, w->next_normal, w->fell);
	w->p = w->next, w->v = w->next_v, w->turn = w->next_turn, w->ground = w->next_ground, w->floor = w->next_floor, w->normal = w->next_normal, w->left = w->next_left, w->sag = w->next_sag, w->dazed = w->next_dazed;
	w->jump = 0, w->thrown = 0;
	(void)t;
	(void)dt;
}

typedef struct { Space *s; float dt; } Walk;
static void walk_some(void *to, int from, int end) {
	Walk *k = to;
	for (int i = from; i < end; i++) if (k->s->walkers[i].used) walk(k->s, k->s->walkers + i, k->dt);
}
void b2d_walkers_step(Space *s, float dt) {
	Walk k = { s, dt };
	if (!s->n_walkers) return;
	b2d_spread(s, walk_some, s->n_walkers, 4, &k);
	for (int i = 0; i < s->n_walkers; i++) {
		Walker *w = s->walkers + i;
		if (!w->used) continue;
		take(s, w, dt);
		b3Body_SetTargetTransform(s->things[w->at].id, (b3Transform){ w->p, b3Quat_identity }, dt, true);
	}
}
static Place picture(const Walker *w) { return (Place){ { w->p.x, w->p.y - w->sag, w->p.z }, w->turn }; }
void b2d_walkers_after(Space *s, Pose *poses, int n) {
	for (int i = 0; i < s->n_walkers; i++) {
		Walker *w = s->walkers + i;
		if (!w->used || w->at >= (unsigned)n) continue;
		poses[w->at].was = poses[w->at].now;
		poses[w->at].now = picture(w);
	}
}
void b2d_walkers_done(Space *s) { free(s->walkers); }
void b2d_walker_gone(Space *s, int i) {
	s->walkers[i].used = 0;
	for (int k = 0; k < s->n_walkers; k++) if (s->walkers[k].floor == s->walkers[i].at) s->walkers[k].floor = NOBODY;
}
static void put(Space *s, Walker *w, b3Vec3 p) {
	w->p = p, w->sag = 0;
	b3Body_SetTransform(s->things[w->at].id, p, b3Quat_identity);
	b3Body_SetLinearVelocity(s->things[w->at].id, b3Vec3_zero);
}
void b2d_walker_to(Space *s, int i, Place to) {
	s->walkers[i].turn = to.turn;
	s->walkers[i].ground = 0;
	put(s, s->walkers + i, to.at);
}
b3Vec3 b2d_walker_speed(Space *s, int i) { return s->walkers[i].v; }
void b2d_walker_set_speed(Space *s, int i, b3Vec3 v) {
	Walker *w = s->walkers + i;
	float x = v.x - w->v.x, z = v.z - w->v.z, change = sqrtf(x * x + z * z);
	if (v.y > w->v.y + 0.3f) w->thrown = 1;
	if (change > 1) w->dazed = b3MaxFloat(w->dazed, b3MinFloat(0.05f * change, 0.5f));
	w->v = v;
}

typedef struct { float radius, height, step, slope, mass, grip, air, strength, gravity; unsigned group, hits; } How;

static void proxy(Space *s, Walker *w, const How *how) {
	Thing *t = s->things + w->at;
	Solid solid = { .kind = DRIVEN3, .density = 1000, .friction = 0.3f, .group = how->group, .hits = how->hits };
	b3ShapeDef d = b2d_solid_shape(&solid);
	b3ShapeId old[4];
	int n = b3Body_GetShapes(t->id, old, 4);
	float r = b3MaxFloat(w->r - SLIM, 0.5f * w->r);
	b3Capsule c = { { 0, r + SLIM, 0 }, { 0, b3MaxFloat(w->h - SLIM - r, r + SLIM + 0.01f), 0 }, r };
	b3CreateCapsuleShape(t->id, &d, &c);
	for (int k = 0; k < n; k++) b3DestroyShape(old[k], false);
}
/* Make a body that has no shape yet to a walker. */
int b2d_walker(unsigned w, unsigned at, const How *how, const Place *p) {
	Space *s = b2d_space(w);
	Walker *k;
	int i = 0;
	if (!s || at >= (unsigned)s->n_things || !s->things[at].serial || s->things[at].kind != DRIVEN3) return 0;
	while (i < s->n_walkers && s->walkers[i].used) i++;
	if (i == s->n_walkers) { MORE(s->walkers, s->n_walkers, s->room_walkers); s->n_walkers++; }
	k = s->walkers + i;
	*k = (Walker){ .used = 1, .at = at, .p = bound3(p->at, FAR3), .turn = turn_of(p->turn), .floor = NOBODY, .normal = { 0, 1, 0 }, .left = 1 };
	k->r = bound(how->radius, 0.05f, 20);
	k->h = bound(how->height, 2 * k->r, 100);
	k->step = bound(how->step, 0.02f, b3MaxFloat(k->h - 2 * k->r, 0.02f));
	k->steep = b3ComputeCosSin(bound(how->slope, 0.05f, 1.5f)).cosine;
	k->mass = bound(how->mass, 0.1f, 1e6f);
	k->grip = bound(how->grip, 0, 1e5f), k->air = bound(how->air, 0, 1e5f);
	k->push = bound(how->strength, 0, 1e7f);
	k->gravity = bound(how->gravity, -100, 100);
	k->group = 1ull << (how->group & 31), k->hits = mask_of(how->hits);
	s->things[at].walker = i, s->things[at].kind = WALKER3;
	proxy(s, k, how);
	return 1;
}
static Walker *walker(unsigned w, unsigned at) {
	Space *s = b2d_space(w);
	return s && at < (unsigned)s->n_things && s->things[at].serial && s->things[at].walker >= 0 ? s->walkers + s->things[at].walker : NULL;
}
void b2d_walker_wish(unsigned w, unsigned at, const b3Vec3 *v) { Walker *k = walker(w, at); if (k && fine3(*v)) k->wish = bound3(*v, 200); }
void b2d_walker_face(unsigned w, unsigned at, const b3Quat *turn) { Walker *k = walker(w, at); if (k) k->turn = turn_of(*turn); }
void b2d_walker_fly(unsigned w, unsigned at, int on) { Walker *k = walker(w, at); if (k) k->fly = on != 0; }
/* Jump so high. A moment after the end of the ground is not too late. */
int b2d_walker_jump(unsigned w, unsigned at, float high) {
	Space *s = b2d_space(w);
	Walker *k = walker(w, at);
	if (!k || !(high > 0) || k->jump > 0 || k->left > 0.1f || k->fly) return 0;
	k->jump = sqrtf(2 * b3MaxFloat(-s->gravity.y * k->gravity, 0) * bound(high, 0, 1000));
	if (!(k->jump > 0)) return 0;
	/* Not two times in the same moment. */
	k->left = 1;
	if (!k->ground) k->v.y = b3MaxFloat(k->v.y, 0) * 0;
	return 1;
}
/* What it stands on: 0 nothing, 1 something. */
int b2d_walker_stands(unsigned w, unsigned at, Seen *to) {
	Walker *k = walker(w, at);
	*to = (Seen){ .body = { NOBODY, 0 } };
	if (!k || !k->ground) return 0;
	*to = (Seen){ body_of(b2d_space(w), k->floor), 0, k->p, k->normal, 0 };
	return 1;
}
/* Another height, for somebody who ducks. It does not work when there is no room above. */
int b2d_walker_height(unsigned w, unsigned at, float height) {
	Space *s = b2d_space(w);
	Walker *k = walker(w, at);
	How how = { 0 };
	float was;
	if (!k || !fine(height)) return 0;
	was = k->h;
	height = bound(height, 2 * k->r, 100);
	if (height == was) return 1;
	k->h = height;
	if (height > was) {
		Thing3 near[MOST_NEAR];
		Go g = { .w = k };
		g.all = (Around){ .s = s, .w = k, .n = 0, .all = near, .dt = 0, .box = { b3Sub(k->p, (b3Vec3){ k->r, 0, k->r }), b3Add(k->p, (b3Vec3){ k->r, height, k->r }) } };
		for (int i = 0; i < 3; i++) b3DynamicTree_Query(&s->world->broadPhase.trees[i], g.all.box, k->hits, false, shape_near, &g.all);
		if (!fits(&g, k->p)) { k->h = was; return 0; }
	}
	how.group = (unsigned)__builtin_ctzll(k->group), how.hits = k->hits == ~0ull ? 0xFFFFFFFFu : (unsigned)k->hits;
	proxy(s, k, &how);
	return 1;
}

/* All that a walker needs to go on from here, for a game that goes back in time. */
typedef struct { b3Vec3 at, speed; b3Quat turn; b3Vec3 normal; float left, sag, dazed; unsigned ground, floor; } State;
int b2d_walker_state(unsigned w, unsigned at, State *to) {
	Walker *k = walker(w, at);
	if (!k) return 0;
	*to = (State){ k->p, k->v, k->turn, k->normal, k->left, k->sag, k->dazed, (unsigned)k->ground, k->floor };
	return 1;
}
void b2d_walker_set_state(unsigned w, unsigned at, const State *from) {
	Space *s = b2d_space(w);
	Walker *k = walker(w, at);
	if (!k || !fine3(from->at) || !fine3(from->speed) || !fine3(from->normal)) return;
	put(s, k, bound3(from->at, FAR3));
	k->v = bound3(from->speed, 400), k->turn = turn_of(from->turn), k->normal = from->normal;
	k->left = bound(from->left, 0, 1000), k->sag = bound(from->sag, -2, 2), k->dazed = bound(from->dazed, 0, 1);
	k->ground = from->ground != 0, k->floor = from->floor < (unsigned)s->n_things ? from->floor : NOBODY;
}
/* One step of this walker alone. The rest of the world stands still. */
void b2d_walker_alone(unsigned w, unsigned at, float dt, Pose *pose) {
	Space *s = b2d_space(w);
	Walker *k = walker(w, at);
	if (!k || !(dt > 0 && dt < 1)) return;
	walk(s, k, dt);
	take(s, k, dt);
	{
		float sag = k->sag;
		put(s, k, k->p);
		k->sag = sag;
	}
	pose->was = pose->now;
	pose->now = picture(k);
}
