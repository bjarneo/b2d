/* Box3D for b2d: worlds with physics in 3D. Bodies are numbers, and all that moved comes out in one go. */
#include "solid3.h"
#include "../vendor/box3d/src/scheduler.h"
#include "../vendor/box3d/src/platform.h"
#include <float.h>
#ifdef __x86_64__
#include <immintrin.h>
#endif

static Space spaces[B3_MAX_WORLDS];
static unsigned serials;

Space *b2d_space(unsigned w) { return w < B3_MAX_WORLDS && spaces[w].used ? spaces + w : NULL; }
static Thing *thing(Space *s, unsigned at) { return s && at < (unsigned)s->n_things && s->things[at].serial ? s->things + at : NULL; }

void *b2d_grow(void *list, int *room, int n, size_t size) {
	int more = *room ? *room * 2 : 64;
	while (more <= n) more *= 2;
	list = realloc(list, (size_t)more * size);
	if (!list) abort();
	memset((char *)list + (size_t)*room * size, 0, (size_t)(more - *room) * size);
	*room = more;
	return list;
}

/* Threads */

typedef struct { b3AtomicInt next; void (*job)(void *, int, int); int n, grain; void *to; } Spread;
static void spread_one(void *to) {
	Spread *s = to;
	for (;;) {
		int from = b3AtomicFetchAddInt(&s->next, s->grain);
		if (from >= s->n) return;
		s->job(s->to, from, b3MinInt(from + s->grain, s->n));
	}
}
void b2d_spread(Space *s, void (*job)(void *, int, int), int n, int grain, void *to) {
	b3World *w = s->world;
	int cores = b3MinInt(w->workerCount, (n + grain - 1) / grain);
	Spread all = { .job = job, .n = n, .grain = grain, .to = to };
	void *tasks[B3_MAX_WORKERS];
	if (cores < 2 || !w->scheduler) {
		if (n > 0) job(to, 0, n);
		return;
	}
	b3ResetScheduler(w->scheduler);
	b3AtomicStoreInt(&all.next, 0);
	for (int i = 1; i < cores; i++) tasks[i] = b3SchedulerEnqueueTask(spread_one, &all, w->scheduler, b3_taskSolver);
	spread_one(&all);
	for (int i = 1; i < cores; i++) b3SchedulerFinishTask(tasks[i], w->scheduler);
}

/* The world */

static void quiet(const char *text) { (void)text; }
unsigned b2d_solid_world(const b3Vec3 *gravity, int cores) {
	b3WorldDef d = b3DefaultWorldDef();
	unsigned w = 0;
	Space *s;
	while (w < B3_MAX_WORLDS && spaces[w].used) w++;
	if (w == B3_MAX_WORLDS) return NOBODY;
	s = spaces + w;
	memset(s, 0, sizeof *s);
	b3SetLogFcn(quiet);
	s->gravity = d.gravity = bound3(*gravity, 1000);
#ifdef __wasm__
	cores = 1;
#endif
	d.workerCount = (uint32_t)b3ClampInt(cores, 1, B3_MAX_WORKERS);
	/* Box3D measures the speed of a hit only for its own list of hits. b2d takes it from the contact, and the list stays empty. */
	d.hitEventThreshold = 1e6f;
	s->id = b3CreateWorld(&d);
	if (!b3World_IsValid(s->id)) return NOBODY;
	s->world = b3GetWorldFromId(s->id);
	s->used = 1;
	return w;
}
static void drop_grid(Thing *t) {
	if (t->grid && t->is_blocks) {
		BlockWorld *b = t->grid;
		for (int i = 0; i < b->n; i++) free(b->pieces[i].b);
		free(b->pieces), free(b->table), free(b);
	} else if (t->grid) {
		Ground *g = t->grid;
		free(g->at), free(g->low), free(g->high), free(g);
	}
	if (t->mesh) b3DestroyMesh(t->mesh);
	t->grid = NULL, t->mesh = NULL;
}
void b2d_solid_world_done(unsigned w) {
	Space *s = b2d_space(w);
	if (!s) return;
	b3DestroyWorld(s->id);
	for (int i = 0; i < s->n_things; i++) if (s->things[i].serial) drop_grid(s->things + i);
	b2d_walkers_done(s);
	b2d_cars_done(s);
	free(s->things), free(s->free), free(s->moved), free(s->touches), free(s->parted), free(s->glides), free(s->block_worlds);
	memset(s, 0, sizeof *s);
}
void b2d_solid_gravity(unsigned w, const b3Vec3 *g) {
	Space *s = b2d_space(w);
	if (!s || !fine3(*g)) return;
	s->gravity = bound3(*g, 1000);
	b3World_SetGravity(s->id, s->gravity);
}

/* Bodies */

unsigned b2d_solid_body(unsigned w, Place *at, const Solid *s, unsigned *serial) {
	Space *sp = b2d_space(w);
	b3BodyDef d = b3DefaultBodyDef();
	Place p = *at = place_of(at);
	b3BodyId id;
	unsigned i;
	*serial = 0;
	if (!sp) return NOBODY;
	d.type = s->kind == FREE3 ? b3_dynamicBody : s->kind == FIXED3 ? b3_staticBody : b3_kinematicBody;
	d.position = p.at;
	d.rotation = p.turn;
	d.linearDamping = bound(s->drag, 0, 1000);
	d.angularDamping = bound(s->spin_drag, 0, 1000);
	d.gravityScale = bound(s->gravity, -1000, 1000);
	d.fixedRotation = s->upright != 0;
	d.isBullet = s->bullet != 0;
	if (sp->n_free) i = sp->free[sp->n_free - 1];
	else i = (unsigned)sp->n_things;
	d.userData = (void *)(uintptr_t)i;
	id = b3CreateBody(sp->id, &d);
	if (B3_IS_NULL(id)) return NOBODY;
	if (sp->n_free) sp->n_free--;
	else { MORE(sp->things, sp->n_things, sp->room_things); sp->n_things++; }
	if (++serials == 0) serials = 1;
	sp->things[i] = (Thing){ .id = id, .serial = serials, .kind = s->kind, .walker = -1, .car = -1, .glide = -1 };
	*serial = serials;
	return i;
}
b3ShapeDef b2d_solid_shape(const Solid *s) {
	b3ShapeDef d = b3DefaultShapeDef();
	d.density = bound(s->density, 0.001f, 1e6f);
	d.baseMaterial.friction = bound(s->friction, 0, 100);
	d.baseMaterial.restitution = bound(s->bounce, 0, 1);
	d.baseMaterial.rollingResistance = bound(s->roll, 0, 1);
	d.baseMaterial.tangentVelocity = bound3(s->belt, 1000);
	d.isSensor = s->sensor != 0;
	/* Ground and walls do not visit a sensor. */
	d.enableSensorEvents = s->sensor || s->kind != FIXED3;
	d.enableContactEvents = !s->sensor;
	d.enableHitEvents = !s->sensor;
	d.updateBodyMass = false;
	d.filter.categoryBits = 1ull << (s->group & 31);
	d.filter.maskBits = mask_of(s->hits);
	return d;
}

/* A body that moves is not larger than this. */
#define LARGE 1000.0f

typedef struct { unsigned kind; Place p; float a, b, c; } Part;
/* 0 a box of a, b, c; 1 a ball of radius a; 2 a capsule of radius a and height b; 3 a cylinder of radius a (below), c (above) and height b. */
int b2d_solid_part(unsigned w, unsigned at, const Part *q, const Solid *s) {
	Thing *t = thing(b2d_space(w), at);
	b3ShapeDef d = b2d_solid_shape(s);
	Place p = place_of(&q->p);
	float most = t && t->kind == FREE3 ? LARGE : 2 * FAR3, a = bound(q->a, 0.01f, most), b = bound(q->b, 0.01f, most), c = bound(q->c, 0, most);
	b3ShapeId id = b3_nullShapeId;
	if (!t) return 0;
	p.at = bound3(p.at, most);
	if (q->kind == 0) {
		b3BoxHull h = b3MakeTransformedBoxHull(a / 2, b / 2, b3MaxFloat(c, 0.01f) / 2, xf(p));
		id = b3CreateHullShape(t->id, &d, &h.base);
	} else if (q->kind == 1 || (q->kind == 2 && b - 2 * a < 0.011f)) {
		b3Sphere h = { p.at, a };
		id = b3CreateSphereShape(t->id, &d, &h);
	} else if (q->kind == 2) {
		b3Vec3 up = b3RotateVector(p.turn, (b3Vec3){ 0, b / 2 - a, 0 });
		b3Capsule h = { b3Sub(p.at, up), b3Add(p.at, up), a };
		id = b3CreateCapsuleShape(t->id, &d, &h);
	} else {
		b3Vec3 v[32];
		b3HullData *h;
		int n = c < 0.01f ? 17 : 32;
		for (int i = 0; i < 16; i++) {
			b3CosSin r = b3ComputeCosSin(((float)i + 0.5f) * (B3_PI / 8));
			v[i] = (b3Vec3){ r.cosine * a, -b / 2, r.sine * a };
			v[n == 17 ? 16 : 16 + i] = n == 17 ? (b3Vec3){ 0, b / 2, 0 } : (b3Vec3){ r.cosine * c, b / 2, r.sine * c };
		}
		for (int i = 0; i < n; i++) v[i] = b3TransformPoint(xf(p), v[i]);
		h = b3CreateHull(v, n, 32);
		if (!h) return 0;
		id = b3CreateHullShape(t->id, &d, h);
		b3DestroyHull(h);
	}
	return !B3_IS_NULL(id);
}
/* A shape without dents around these points. Each has `step` floats, and x, y and z are the first. */
int b2d_solid_hull(unsigned w, unsigned at, const float *xyz, size_t n, unsigned step, const Place *q, const b3Vec3 *scale, const Solid *s) {
	Thing *t = thing(b2d_space(w), at);
	b3ShapeDef d = b2d_solid_shape(s);
	Place p = place_of(q);
	b3Vec3 *v;
	b3HullData *h;
	int m = 0;
	b3ShapeId id = b3_nullShapeId;
	if (!t || step < 3 || n < 4 || n > 1000000) return 0;
	v = malloc(n * sizeof *v);
	if (!v) return 0;
	for (uint64_t k = 0; k < n; k++) {
		uint64_t i = k * step;
		b3Vec3 o = { xyz[i] * scale->x, xyz[i + 1] * scale->y, xyz[i + 2] * scale->z };
		if (fine3(o)) v[m++] = b3TransformPoint(xf(p), bound3(o, t->kind == FREE3 ? LARGE / 2 : FAR3));
	}
	h = m >= 4 ? b3CreateHull(v, m, 48) : NULL;
	free(v);
	if (!h) return 0;
	id = b3CreateHullShape(t->id, &d, h);
	b3DestroyHull(h);
	return !B3_IS_NULL(id);
}
/* Triangles. `points` has `step` floats for each corner. */
int b2d_solid_mesh(unsigned w, unsigned at, const float *points, size_t n, unsigned step, const unsigned *order, size_t m, const b3Vec3 *scale, const Solid *s) {
	Thing *t = thing(b2d_space(w), at);
	b3ShapeDef d = b2d_solid_shape(s);
	b3MeshDef def = { 0 };
	b3Vec3 *v;
	int *index;
	int corners, k = 0;
	b3ShapeId id = b3_nullShapeId;
	if (!t || t->mesh || t->kind == FREE3 || step < 3 || n < 3 || m < 3 || n > 0x3FFFFFFF || m > 0x3FFFFFFF) return 0;
	corners = (int)n;
	v = malloc((size_t)corners * sizeof *v), index = malloc(m * sizeof *index);
	if (!v || !index) { free(v), free(index); return 0; }
	for (int i = 0; i < corners; i++) {
		b3Vec3 o = { points[(size_t)i * step] * scale->x, points[(size_t)i * step + 1] * scale->y, points[(size_t)i * step + 2] * scale->z };
		v[i] = fine3(o) ? bound3(o, FAR3) : b3Vec3_zero;
	}
	for (uint64_t i = 0; i + 2 < m; i += 3) {
		unsigned a = order[i], b = order[i + 1], c = order[i + 2];
		b3Vec3 cross;
		if (a >= (unsigned)corners || b >= (unsigned)corners || c >= (unsigned)corners) continue;
		cross = b3Cross(b3Sub(v[b], v[a]), b3Sub(v[c], v[a]));
		if (!(b3LengthSquared(cross) > 1e-14f)) continue;
		/* A mirrored shape turns its triangles around. */
		if (scale->x * scale->y * scale->z < 0) { unsigned e = b; b = c, c = e; }
		index[k++] = (int)a, index[k++] = (int)b, index[k++] = (int)c;
	}
	if (k) {
		def.vertices = v;
		def.indices = index;
		def.vertexCount = corners;
		def.triangleCount = k / 3;
		def.weldVertices = true;
		def.weldTolerance = 0.0005f;
		def.identifyEdges = true;
		def.useMedianSplit = k > 3 * 20000;
		t->mesh = b3CreateMesh(&def, NULL, 0);
	}
	free(v), free(index);
	if (!t->mesh) return 0;
	id = b3CreateMeshShape(t->id, &d, t->mesh, b3Vec3_one);
	return !B3_IS_NULL(id);
}
/* All shapes are there: weigh the body. */
void b2d_solid_weigh(unsigned w, unsigned at, float mass) {
	Thing *t = thing(b2d_space(w), at);
	if (!t) return;
	b3Body_ApplyMassFromShapes(t->id);
	if (t->kind == FREE3) {
		b3MassData m = b3Body_GetMassData(t->id);
		float want = bound(mass > 0 ? mass : m.mass, 1e-4f, 1e9f);
		if (m.mass > 0) {
			float k = want / m.mass, i = b3MaxFloat(b3MaxFloat(m.inertia.cx.x, m.inertia.cy.y), m.inertia.cz.z) * k;
			/* The solver takes the third power of this number, and that must not be too large. */
			if (i > 1e11f) k *= 1e11f / i;
			m.mass = want;
			m.inertia = b3MulSM(k, m.inertia);
			b3Body_SetMassData(t->id, m);
		}
	}
}
void b2d_solid_body_done(unsigned w, unsigned at) {
	Space *s = b2d_space(w);
	Thing *t = thing(s, at);
	if (!t) return;
	if (t->walker >= 0) b2d_walker_gone(s, t->walker);
	if (t->car >= 0) b2d_car_gone(s, t->car);
	if (t->glide >= 0) s->glides[t->glide].at = NOBODY;
	if (t->is_blocks && t->grid) {
		BlockWorld *b = t->grid;
		s->block_shapes -= b->n_shown;
		for (int i = 0; i < s->n_block_worlds; i++) if (s->block_worlds[i] == at) {
			s->block_worlds[i] = s->block_worlds[--s->n_block_worlds];
			break;
		}
	}
	b3DestroyBody(t->id);
	drop_grid(t);
	t->serial = 0;
	MORE(s->free, s->n_free, s->room_free);
	s->free[s->n_free++] = at;
}

/* Blocks */

static int piece_hash(int x, int y, int z) { return (int)(((unsigned)x * 73856093u ^ (unsigned)y * 19349663u ^ (unsigned)z * 83492791u) >> 4); }
static Piece *piece_at(const BlockWorld *b, int x, int y, int z) {
	if (!b->table_size) return NULL;
	for (int k = piece_hash(x, y, z) & (b->table_size - 1);; k = (k + 1) & (b->table_size - 1)) {
		Piece *p;
		if (!b->table[k]) return NULL;
		p = b->pieces + b->table[k] - 1;
		if (p->x == x && p->y == y && p->z == z) return p;
	}
}
static Piece *make_piece(Thing *t, int x, int y, int z) {
	BlockWorld *b = t->grid;
	b3ShapeDef d = b2d_solid_shape(&b->s);
	Piece *p;
	if (2 * (b->n + 1) > b->table_size) {
		int size = b->table_size ? b->table_size * 2 : 256;
		int *table = calloc((size_t)size, sizeof *table);
		if (!table) abort();
		for (int i = 0; i < b->n; i++) {
			int k = piece_hash(b->pieces[i].x, b->pieces[i].y, b->pieces[i].z) & (size - 1);
			while (table[k]) k = (k + 1) & (size - 1);
			table[k] = i + 1;
		}
		free(b->table);
		b->table = table, b->table_size = size;
	}
	MORE(b->pieces, b->n, b->room);
	p = b->pieces + b->n++;
	*p = (Piece){ .x = x, .y = y, .z = z, .shape = b3_nullShapeId, .b = calloc(1, sizeof(Blocks)) };
	if (!p->b) abort();
	p->b->size = b->size;
	p->b->x = x * PIECE, p->b->y = y * PIECE, p->b->z = z * PIECE;
	b2d_blocks_ready(p->b);
	if (b->n == 1) {
		b->min_x = b->max_x = x;
		b->min_y = b->max_y = y;
		b->min_z = b->max_z = z;
	} else {
		if (x < b->min_x) b->min_x = x;
		if (x > b->max_x) b->max_x = x;
		if (y < b->min_y) b->min_y = y;
		if (y > b->max_y) b->max_y = y;
		if (z < b->min_z) b->min_z = z;
		if (z > b->max_z) b->max_z = z;
	}
	{
		int k = piece_hash(x, y, z) & (b->table_size - 1);
		while (b->table[k]) k = (k + 1) & (b->table_size - 1);
		b->table[k] = b->n;
	}
	/* The blocks beside it that are there already. */
	for (int dy = -1; dy <= 1; dy++) for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
		Piece *o = dx || dy || dz ? piece_at(b, x + dx, y + dy, z + dz) : NULL;
		if (!o || !o->b->count) continue;
		for (int cy = dy < 0 ? 15 : 0; cy <= (dy > 0 ? 0 : 15); cy++) for (int cz = dz < 0 ? 15 : 0; cz <= (dz > 0 ? 0 : 15); cz++) {
			unsigned r = o->b->rows[cy + 1][cz + 1] >> 1 & 0xFFFF, *mine = &p->b->rows[cy + dy * 16 + 1][cz + dz * 16 + 1];
			*mine |= dx < 0 ? r >> 15 : dx > 0 ? (r & 1) << 17 : r << 1;
		}
	}
	(void)d;
	return p;
}
/* The shape is there only while the piece has a block. */
static void show_piece(Space *s, Thing *t, Piece *p) {
	BlockWorld *b = t->grid;
	if (p->b->count && B3_IS_NULL(p->shape)) {
		b3ShapeDef d = b2d_solid_shape(&b->s);
		d.invokeContactCreation = true;
		p->shape = b3CreateHeightFieldShape(t->id, &d, &p->b->base);
		if (!B3_IS_NULL(p->shape)) b->n_shown++, s->block_shapes++;
	} else if (!p->b->count && !B3_IS_NULL(p->shape)) {
		b3DestroyShape(p->shape, false);
		p->shape = b3_nullShapeId;
		b->n_shown--, s->block_shapes--;
	}
}
/* Something of a grid changed in this box of the world: bodies there look at it again, and wake. */
static void grid_changed(Space *s, Thing *t, b3AABB box) {
	b3World *w = s->world;
	b3Body *body = b3GetBodyFullId(w, t->id);
	int key = body->headContactKey;
	b3Vec3 more = { 0.1f, 0.1f, 0.1f };
	box.lowerBound = b3Sub(box.lowerBound, more), box.upperBound = b3Add(box.upperBound, more);
	w->locked = true;
	while (key != B3_NULL_INDEX) {
		b3Contact *c = w->contacts.data + (key >> 1);
		int other;
		b3Shape *shape;
		key = c->edges[key & 1].nextKey;
		other = w->shapes.data[c->shapeIdA].bodyId == body->id ? c->shapeIdB : c->shapeIdA;
		shape = w->shapes.data + other;
		if (!b3AABB_Overlaps(shape->aabb, box)) continue;
		c->flags &= ~(unsigned)b3_relativeTransformValid;
		if (c->flags & b3_simMeshContact) c->meshContact.queryBounds = (b3AABB){ { 1, 1, 1 }, { -1, -1, -1 } };
		b3WakeBody(w, w->bodies.data + shape->bodyId);
	}
	w->locked = false;
}
/* Bodies whose middle is in the ground now go up to the air. */
typedef struct { Space *s; b3AABB box; unsigned list[256]; int n; } Inside;
static bool inside_one(int proxy, uint64_t shape, void *to) {
	Inside *i = to;
	const b3Shape *sh = i->s->world->shapes.data + shape;
	unsigned at = thing_of(i->s->world, sh);
	(void)proxy;
	for (int k = 0; k < i->n; k++) if (i->list[k] == at) return true;
	if (sh->sensorIndex == B3_NULL_INDEX && i->n < 256) i->list[i->n++] = at;
	return true;
}
static int block_solid(const BlockWorld *b, int x, int y, int z) {
	Piece *p = piece_at(b, x >> 4, y >> 4, z >> 4);
	return p && block_at(p->b, x & 15, y & 15, z & 15);
}
static void lift_out(Space *s, Thing *t, b3AABB box) {
	b3Transform home = b3Body_GetTransform(t->id);
	Inside in = { .s = s, .box = box, .n = 0 };
	b3DynamicTree_Query(&s->world->broadPhase.trees[b3_dynamicBody], box, ~0ull, false, inside_one, &in);
	for (int i = 0; i < in.n; i++) {
		Thing *o = s->things + in.list[i];
		b3Vec3 at = b3InvTransformPoint(home, b3Body_GetWorldCenter(o->id)), up = { 0, 0, 0 };
		if (t->is_blocks) {
			BlockWorld *b = t->grid;
			int x = (int)floorf(at.x / b->size), y = (int)floorf(at.y / b->size), z = (int)floorf(at.z / b->size), n = 0;
			if (!block_solid(b, x, y, z)) continue;
			while (n < 256 && block_solid(b, x, y + n, z)) n++;
			up.y = (float)(y + n) * b->size - at.y + b3Body_GetMinExtent(o->id);
		} else {
			float h = b2d_ground_height(t->grid, at.x, at.z);
			if (h < NONE_BELOW || at.y >= h) continue;
			up.y = h - at.y + b3Body_GetMinExtent(o->id);
		}
		b3Body_SetTransform(o->id, b3Add(b3Body_GetPosition(o->id), b3RotateVector(home.q, up)), b3Body_GetRotation(o->id));
		b3Body_SetAwake(o->id, true);
	}
}
static b3AABB world_box(Thing *t, b3Vec3 low, b3Vec3 high) { return b3AABB_Transform(b3Body_GetTransform(t->id), (b3AABB){ low, high }); }

int b2d_solid_blocks(unsigned w, unsigned at, float size, const Solid *s) {
	Space *sp = b2d_space(w);
	Thing *t = thing(sp, at);
	BlockWorld *b;
	if (!t || t->grid || t->kind != FIXED3) return 0;
	b = calloc(1, sizeof *b);
	if (!b) return 0;
	b->size = bound(size, 0.05f, 100);
	b->s = *s;
	t->grid = b, t->is_blocks = 1;
	MORE(sp->block_worlds, sp->n_block_worlds, sp->room_block_worlds);
	sp->block_worlds[sp->n_block_worlds++] = at;
	return 1;
}
/* A block belongs to its piece, and as a neighbour to up to seven more when on a border of the 16x16x16 piece. */
static void put_block(BlockWorld *b, Piece *own, int x, int y, int z, int on) {
	int lx = x & 15, ly = y & 15, lz = z & 15;
	unsigned *row = &own->b->rows[ly + 1][lz + 1];
	*row = on ? (*row | (1u << (lx + 1))) : (*row & ~(1u << (lx + 1)));
	/* Interior blocks touch no neighbouring piece: skip the 27-way lookup completely. */
	if (lx > 0 && lx < 15 && ly > 0 && ly < 15 && lz > 0 && lz < 15) return;
	int px0 = x >> 4, py0 = y >> 4, pz0 = z >> 4;
	int dx0 = lx == 0 ? -1 : 0, dx1 = lx == 15 ? 1 : 0;
	int dy0 = ly == 0 ? -1 : 0, dy1 = ly == 15 ? 1 : 0;
	int dz0 = lz == 0 ? -1 : 0, dz1 = lz == 15 ? 1 : 0;
	for (int dy = dy0; dy <= dy1; dy++) for (int dz = dz0; dz <= dz1; dz++) for (int dx = dx0; dx <= dx1; dx++) {
		if (!(dx | dy | dz)) continue;
		Piece *p = piece_at(b, px0 + dx, py0 + dy, pz0 + dz);
		if (!p) continue;
		int cx = lx - dx * 16, cy = ly - dy * 16, cz = lz - dz * 16;
		unsigned *r = &p->b->rows[cy + 1][cz + 1];
		*r = on ? (*r | (1u << (cx + 1))) : (*r & ~(1u << (cx + 1)));
	}
}
#define FAR_BLOCK 1000000
int b2d_solid_block(unsigned w, unsigned at, int x, int y, int z, int on) {
	Space *s = b2d_space(w);
	Thing *t = thing(s, at);
	BlockWorld *b;
	Piece *p;
	b3AABB box;
	if (!t || !t->is_blocks || abs(x) > FAR_BLOCK || abs(y) > FAR_BLOCK || abs(z) > FAR_BLOCK) return 0;
	b = t->grid;
	p = piece_at(b, x >> 4, y >> 4, z >> 4);
	if (!p) {
		if (!on) return 0;
		p = make_piece(t, x >> 4, y >> 4, z >> 4);
	}
	if (block_at(p->b, x & 15, y & 15, z & 15) == (on != 0)) return 0;
	put_block(b, p, x, y, z, on);
	p->b->count += on ? 1 : -1;
	b2d_blocks_look(p->b, x & 15, y & 15, z & 15);
	show_piece(s, t, p);
	box = world_box(t, (b3Vec3){ (float)x * b->size, (float)y * b->size, (float)z * b->size }, (b3Vec3){ (float)(x + 1) * b->size, (float)(y + 1) * b->size, (float)(z + 1) * b->size });
	grid_changed(s, t, box);
	if (on) lift_out(s, t, box);
	return 1;
}
int b2d_solid_block_at(unsigned w, unsigned at, int x, int y, int z) {
	Thing *t = thing(b2d_space(w), at);
	return t && t->is_blocks && abs(x) <= FAR_BLOCK && abs(y) <= FAR_BLOCK && abs(z) <= FAR_BLOCK && block_solid(t->grid, x, y, z);
}
/* A whole piece: 4096 bytes, and each that is not 0 is a block. The order is x, then z, then y. */
int b2d_solid_piece(unsigned w, unsigned at, int x, int y, int z, const unsigned char *of, size_t n) {
	Space *s = b2d_space(w);
	Thing *t = thing(s, at);
	BlockWorld *b;
	Piece *p;
	unsigned rows[16][16];
	int count = 0, more = 0;
	b3AABB box;
	if (!t || !t->is_blocks || n < 4096 || abs(x) > FAR_BLOCK / 16 || abs(y) > FAR_BLOCK / 16 || abs(z) > FAR_BLOCK / 16) return 0;
	b = t->grid;
	for (int cy = 0; cy < 16; cy++) for (int cz = 0; cz < 16; cz++) {
		unsigned r;
#ifdef __x86_64__
		__m128i v = _mm_loadu_si128((const __m128i *)of);
		r = (unsigned)(_mm_movemask_epi8(_mm_cmpeq_epi8(v, _mm_setzero_si128())) ^ 0xFFFF);
		of += 16;
#else
		r = 0;
		for (int cx = 0; cx < 16; cx++) r |= (unsigned)(*of++ != 0) << cx;
#endif
		rows[cy][cz] = r;
		count += __builtin_popcount(r);
	}
	p = piece_at(b, x, y, z);
	if (!p) {
		if (!count) return 1;
		p = make_piece(t, x, y, z);
	}
	for (int cy = 0; cy < 16; cy++) for (int cz = 0; cz < 16; cz++) {
		unsigned *mine = &p->b->rows[cy + 1][cz + 1], was = *mine >> 1 & 0xFFFF;
		more |= (rows[cy][cz] & ~was) != 0;
		*mine = (*mine & ~(0xFFFFu << 1)) | rows[cy][cz] << 1;
	}
	p->b->count = count;
	p->b->y_mask = 0;
	for (int cy = 0; cy < 16; cy++) {
		unsigned slice = 0;
		for (int cz = 0; cz < 16; cz++) slice |= rows[cy][cz];
		if (slice) p->b->y_mask |= (unsigned short)(1u << cy);
	}
	if (p->b->y_mask) {
		p->b->low_y = (unsigned char)__builtin_ctz((unsigned)p->b->y_mask);
		p->b->high_y = (unsigned char)(32 - __builtin_clz((unsigned)p->b->y_mask));
	} else {
		p->b->low_y = 16;
		p->b->high_y = 0;
	}
	p->b->coarse = 0;
	p->b->full = 0;
	for (int cy = 0; cy < 4; cy++) for (int cz = 0; cz < 4; cz++) {
		unsigned any = 0, all = 0xFFFFu;
		for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) {
			unsigned r = rows[cy * 4 + i][cz * 4 + j];
			any |= r;
			all &= r;
		}
		for (int cx = 0; cx < 4; cx++) {
			unsigned long long bit = 1ull << (cy << 4 | cz << 2 | cx);
			if (any >> (cx * 4) & 15) p->b->coarse |= bit;
			if ((all >> (cx * 4) & 15) == 15) p->b->full |= bit;
		}
	}
	/* The pieces beside it. */
	for (int dy = -1; dy <= 1; dy++) for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
		Piece *o = dx || dy || dz ? piece_at(b, x + dx, y + dy, z + dz) : NULL;
		if (!o) continue;
		for (int cy = dy > 0 ? 15 : 0; cy <= (dy < 0 ? 0 : 15); cy++) for (int cz = dz > 0 ? 15 : 0; cz <= (dz < 0 ? 0 : 15); cz++) {
			unsigned r = rows[cy][cz], *row = &o->b->rows[cy - dy * 16 + 1][cz - dz * 16 + 1];
			unsigned bits = dx > 0 ? 1u : dx < 0 ? 1u << 17 : 0xFFFFu << 1;
			*row = (*row & ~bits) | (dx > 0 ? r >> 15 : dx < 0 ? (r & 1) << 17 : r << 1);
		}
	}
	show_piece(s, t, p);
	box = world_box(t, p->b->base.aabb.lowerBound, p->b->base.aabb.upperBound);
	grid_changed(s, t, box);
	if (more) lift_out(s, t, box);
	return 1;
}
/* The block at a place of the world. */
int b2d_solid_cell(unsigned w, unsigned at, const b3Vec3 *point, int *x, int *y, int *z) {
	Thing *t = thing(b2d_space(w), at);
	b3Vec3 p;
	*x = *y = *z = 0;
	if (!t || !t->is_blocks || !fine3(*point)) return 0;
	p = b3MulSV(1 / ((BlockWorld *)t->grid)->size, b3InvTransformPoint(b3Body_GetTransform(t->id), bound3(*point, 2 * FAR3)));
	*x = (int)floorf(p.x), *y = (int)floorf(p.y), *z = (int)floorf(p.z);
	return 1;
}

/* Ground */

static float height_in(float v) { return v > NONE_BELOW && v < FAR3 ? b3MaxFloat(v, -FAR3) : -1e9f; }
int b2d_solid_ground(unsigned w, unsigned at, const float *heights, size_t n, unsigned wide, unsigned deep, float cell, float x, float z, const Solid *s) {
	Thing *t = thing(b2d_space(w), at);
	b3ShapeDef d = b2d_solid_shape(s);
	Ground *g;
	if (!t || t->grid || t->kind != FIXED3 || wide < 2 || deep < 2 || wide > 32768 || deep > 32768 || n < (uint64_t)wide * deep || !(cell > 0.001f && cell < 1000) || !fine(x) || !fine(z)) return 0;
	g = calloc(1, sizeof *g);
	if (!g) return 0;
	g->w = (int)wide, g->d = (int)deep, g->cell = cell, g->x = x, g->z = z;
	g->bw = (g->w + 6) >> 3, g->bd = (g->d + 6) >> 3;
	g->at = malloc((size_t)wide * deep * sizeof(float));
	g->low = malloc((size_t)g->bw * (size_t)g->bd * sizeof(float)), g->high = malloc((size_t)g->bw * (size_t)g->bd * sizeof(float));
	t->grid = g;
	if (!g->at || !g->low || !g->high) return 0;
	for (size_t i = 0; i < (size_t)wide * deep; i++) g->at[i] = height_in(heights[i]);
	b2d_ground_ready(g, 0, 0, g->w - 1, g->d - 1);
	return !B3_IS_NULL(b3CreateHeightFieldShape(t->id, &d, &g->base));
}
/* New heights for the points from (i, j), `n` by `m` of them. The list has all points of the ground. */
int b2d_solid_ground_new(unsigned w, unsigned at, const float *heights, size_t all, int i, int j, int n, int m) {
	Space *s = b2d_space(w);
	Thing *t = thing(s, at);
	Ground *g;
	b3AABB was, box;
	int i1, j1;
	float low = 1e9f, high = -1e9f;
	if (!t || !t->grid || t->is_blocks) return 0;
	g = t->grid;
	if (all < (uint64_t)g->w * (uint64_t)g->d || n <= 0 || m <= 0 || i >= g->w || j >= g->d) return 0;
	i1 = b3MinInt(i > 0 ? (n > g->w - i ? g->w - 1 : i + n - 1) : (n > g->w ? g->w - 1 : i + n - 1), g->w - 1);
	j1 = b3MinInt(j > 0 ? (m > g->d - j ? g->d - 1 : j + m - 1) : (m > g->d ? g->d - 1 : j + m - 1), g->d - 1);
	i = b3MaxInt(i, 0), j = b3MaxInt(j, 0);
	if (i1 < i || j1 < j) return 0;
	was = g->base.aabb;
	for (int b = j; b <= j1; b++) for (int a = i; a <= i1; a++) {
		float *mine = g->at + (size_t)b * (size_t)g->w + a, now = height_in(heights[(size_t)b * (size_t)g->w + (size_t)a]);
		if (*mine > NONE_BELOW) low = b3MinFloat(low, *mine), high = b3MaxFloat(high, *mine);
		if (now > NONE_BELOW) low = b3MinFloat(low, now), high = b3MaxFloat(high, now);
		*mine = now;
	}
	b2d_ground_ready(g, i, j, i1, j1);
	/* The box of the shape only grows, so that the tree and the contacts stay. */
	if (g->base.aabb.lowerBound.y < was.lowerBound.y || g->base.aabb.upperBound.y > was.upperBound.y) b3Body_SetTransform(t->id, b3Body_GetPosition(t->id), b3Body_GetRotation(t->id));
	else g->base.aabb = was;
	if (low > high) return 1;
	box = world_box(t, (b3Vec3){ g->x + (float)(i - 1) * g->cell, low - 1, g->z + (float)(j - 1) * g->cell }, (b3Vec3){ g->x + (float)(i1 + 1) * g->cell, high + 1, g->z + (float)(j1 + 1) * g->cell });
	grid_changed(s, t, box);
	lift_out(s, t, box);
	return 1;
}

/* Time */

void b2d_hear(Space *s, unsigned a, unsigned b, b3Vec3 at, b3Vec3 normal, float speed) {
	MORE(s->touches, s->n_touches, s->room_touches);
	s->touches[s->n_touches++] = (Touch){ body_of(s, a), body_of(s, b), at, normal, speed };
}
static void hear_all(Space *s) {
	b3ContactEvents c = b3World_GetContactEvents(s->id);
	b3SensorEvents e = b3World_GetSensorEvents(s->id);
	b3World *w = s->world;
	for (int i = 0; i < c.beginCount; i++) {
		b3ContactBeginTouchEvent *b = c.beginEvents + i;
		Touch t = { 0 };
		unsigned one, two;
		if (!b3Shape_IsValid(b->shapeIdA) || !b3Shape_IsValid(b->shapeIdB)) continue;
		one = thing_of(w, w->shapes.data + b->shapeIdA.index1 - 1);
		two = thing_of(w, w->shapes.data + b->shapeIdB.index1 - 1);
		if (b3Contact_IsValid(b->contactId)) {
			b3ContactData d = b3Contact_GetData(b->contactId);
			b3Vec3 m = b3Body_GetWorldCenter(b3Shape_GetBody(d.shapeIdA));
			for (int k = 0; k < d.manifoldCount; k++) for (int j = 0; j < d.manifolds[k].pointCount; j++) {
				const b3ManifoldPoint *p = d.manifolds[k].points + j;
				if ((k == 0 && j == 0) || -p->normalVelocity > t.speed) {
					t.speed = b3MaxFloat(-p->normalVelocity, 0);
					t.at = b3Add(m, p->anchorA);
					t.normal = d.manifolds[k].normal;
				}
			}
		}
		b2d_hear(s, one, two, t.at, t.normal, t.speed);
	}
	for (int i = 0; i < e.beginCount; i++) {
		b3SensorBeginTouchEvent *b = e.beginEvents + i;
		const b3Shape *v;
		if (!b3Shape_IsValid(b->sensorShapeId) || !b3Shape_IsValid(b->visitorShapeId)) continue;
		v = w->shapes.data + b->visitorShapeId.index1 - 1;
		if (v->sensorIndex != B3_NULL_INDEX) continue;
		b2d_hear(s, thing_of(w, w->shapes.data + b->sensorShapeId.index1 - 1), thing_of(w, v), b3AABB_Center(v->aabb), (b3Vec3){ 0, 1, 0 }, 0);
	}
#define PART(x, y) do { \
		if (b3Shape_IsValid(x) && b3Shape_IsValid(y)) { \
			const b3Shape *p = w->shapes.data + (x).index1 - 1, *q = w->shapes.data + (y).index1 - 1; \
			if (q->sensorIndex == B3_NULL_INDEX) { \
				MORE(s->parted, s->n_parted + 1, s->room_parted); \
				s->parted[s->n_parted++] = body_of(s, thing_of(w, p)), s->parted[s->n_parted++] = body_of(s, thing_of(w, q)); \
			} \
		} \
	} while (0)
	for (int i = 0; i < c.endCount; i++) PART(c.endEvents[i].shapeIdA, c.endEvents[i].shapeIdB);
	for (int i = 0; i < e.endCount; i++) PART(e.endEvents[i].sensorShapeId, e.endEvents[i].visitorShapeId);
}
/* The solver could not hold a body, such as one between joints that pull against each other. It forgets their pull and goes on. */
static void heal(Space *s, Thing *t) {
	b3World *w = s->world;
	b3Body *b = w->bodies.data + t->id.index1 - 1;
	for (int key = b->headContactKey; key != B3_NULL_INDEX;) {
		b3Contact *c = w->contacts.data + (key >> 1);
		key = c->edges[key & 1].nextKey;
		for (int i = 0; i < c->manifoldCount; i++) {
			b3Manifold *m = c->manifolds + i;
			m->frictionImpulse = m->rollingImpulse = b3Vec3_zero, m->twistImpulse = 0;
			for (int k = 0; k < m->pointCount; k++) m->points[k].normalImpulse = m->points[k].totalNormalImpulse = m->points[k].normalVelocity = 0;
		}
	}
	for (int key = b->headJointKey; key != B3_NULL_INDEX;) {
		b3Joint *j = w->joints.data + (key >> 1);
		b3JointSim *q = b3GetJointSim(w, j);
		key = j->edges[key & 1].nextKey;
		if (q->type == b3_weldJoint) q->weldJoint.linearImpulse = q->weldJoint.angularImpulse = b3Vec3_zero;
		if (q->type == b3_distanceJoint) q->distanceJoint.impulse = q->distanceJoint.lowerImpulse = q->distanceJoint.upperImpulse = q->distanceJoint.motorImpulse = 0;
		if (q->type == b3_sphericalJoint) {
			b3SphericalJoint *k = &q->sphericalJoint;
			k->linearImpulse = k->springImpulse = k->motorImpulse = b3Vec3_zero, k->lowerTwistImpulse = k->upperTwistImpulse = k->swingImpulse = 0;
		}
		if (q->type == b3_revoluteJoint) {
			b3RevoluteJoint *k = &q->revoluteJoint;
			k->linearImpulse = b3Vec3_zero, k->perpImpulse = (b3Vec2){ 0, 0 }, k->springImpulse = k->motorImpulse = k->lowerImpulse = k->upperImpulse = 0;
		}
		if (q->type == b3_prismaticJoint) {
			b3PrismaticJoint *k = &q->prismaticJoint;
			k->angularImpulse = b3Vec3_zero, k->perpImpulse = (b3Vec2){ 0, 0 }, k->springImpulse = k->motorImpulse = k->lowerImpulse = k->upperImpulse = 0;
		}
	}
}
/* One step of the world. The places of all bodies that moved go into the list of the game. */
void b2d_solid_step(unsigned w, float dt, Pose *poses, size_t n) {
	Space *s = b2d_space(w);
	b3BodyEvents e;
	if (!s || !(dt > 0 && dt < 1)) return;
	s->n_touches = s->n_parted = 0;
	/* What moved is now where it was. */
	for (int i = 0; i < s->n_moved; i++) if (s->moved[i] < n) poses[s->moved[i]].was = poses[s->moved[i]].now;
	s->n_moved = 0;
	for (int i = 0; i < s->n_glides; i++) {
		Glide *g = s->glides + i;
		Thing *t = g->at == NOBODY ? NULL : s->things + g->at;
		if (!t || g->step >= g->steps) {
			if (t) t->glide = -1, b3Body_SetLinearVelocity(t->id, b3Vec3_zero), b3Body_SetAngularVelocity(t->id, b3Vec3_zero);
			*g = s->glides[--s->n_glides];
			if (i < s->n_glides && g->at != NOBODY) s->things[g->at].glide = i;
			i--;
		} else {
			float k = (float)++g->step / (float)g->steps;
			b3Body_SetTargetTransform(t->id, (b3Transform){ b3Lerp(g->from.at, g->to.at, k), b3NLerp(g->from.turn, g->to.turn, k) }, dt, true);
		}
	}
	b2d_cars_step(s, dt);
	b2d_walkers_step(s, dt);
	b3World_Step(s->id, dt, 4);
	e = b3World_GetBodyEvents(s->id);
	if (e.moveCount > s->room_moved) s->moved = b2d_grow(s->moved, &s->room_moved, e.moveCount, sizeof *s->moved);
	for (int i = 0; i < e.moveCount; i++) {
		const b3BodyMoveEvent *m = e.moveEvents + i;
		unsigned at = (unsigned)(uintptr_t)m->userData;
		if (at >= n) continue;
		if (m->broken) heal(s, s->things + at);
		s->moved[s->n_moved++] = at;
		poses[at].now = (Place){ m->transform.p, m->transform.q };
		/* What falls out of the world stops there. */
		if (!(fabsf(m->transform.p.x) < FAR3 && fabsf(m->transform.p.y) < FAR3 && fabsf(m->transform.p.z) < FAR3)) b3Body_Disable(m->bodyId);
	}
	hear_all(s);
	b2d_walkers_after(s, poses, (int)n);
}
int b2d_solid_touch_count(unsigned w) { Space *s = b2d_space(w); return s ? s->n_touches : 0; }
int b2d_solid_touches(unsigned w, Touch *to, size_t room) {
	Space *s = b2d_space(w);
	int n = s ? b3MinInt(s->n_touches, room > 0x7FFFFFFF ? 0x7FFFFFFF : (int)room) : 0;
	if (n) memcpy(to, s->touches, (size_t)n * sizeof *to);
	return n;
}
int b2d_solid_parted_count(unsigned w) { Space *s = b2d_space(w); return s ? s->n_parted : 0; }
int b2d_solid_parted(unsigned w, Body *to, size_t room) {
	Space *s = b2d_space(w);
	int n = s ? b3MinInt(s->n_parted, room > 0x7FFFFFFF ? 0x7FFFFFFF : (int)room) : 0;
	if (n) memcpy(to, s->parted, (size_t)n * sizeof *to);
	return n;
}

/* All bodies that this one touches now. A sensor gives all that are in it. */
int b2d_solid_touching(unsigned w, unsigned at, Body *to, size_t room) {
	Space *s = b2d_space(w);
	Thing *t = thing(s, at);
	b3World *world;
	b3Body *body;
	int n = 0;
	if (!t) return 0;
	world = s->world;
	body = world->bodies.data + t->id.index1 - 1;
	s->mark++;
	for (int i = body->headShapeId; i != B3_NULL_INDEX; i = world->shapes.data[i].nextShapeId) {
		b3ShapeId in[256];
		int m;
		if (world->shapes.data[i].sensorIndex == B3_NULL_INDEX) continue;
		m = b3Shape_GetSensorData((b3ShapeId){ i + 1, t->id.world0, world->shapes.data[i].generation }, in, 256);
		for (int k = 0; k < m; k++) if (b3Shape_IsValid(in[k])) {
			unsigned o = thing_of(world, world->shapes.data + in[k].index1 - 1);
			if (s->things[o].mark == s->mark) continue;
			s->things[o].mark = s->mark;
			if ((uint64_t)n < room) to[n] = body_of(s, o);
			n++;
		}
	}
	for (int key = body->headContactKey; key != B3_NULL_INDEX;) {
		b3Contact *c = world->contacts.data + (key >> 1);
		unsigned o = thing_of(world, world->shapes.data + (key & 1 ? c->shapeIdA : c->shapeIdB));
		key = c->edges[key & 1].nextKey;
		if (!(c->flags & b3_contactTouchingFlag) || s->things[o].mark == s->mark) continue;
		s->things[o].mark = s->mark;
		if ((uint64_t)n < room) to[n] = body_of(s, o);
		n++;
	}
	return n;
}

/* The places to draw, between two steps, for a list of bodies. The rest of each place stays as it is. */
typedef struct { b3Vec3 at; b3Quat turn; float size; b3Vec3 stretch; unsigned tint; } Place3;
void b2d_solid_places(const Pose *poses, size_t n, float k, const Body *who, size_t many, Place3 *to, size_t room) {
	if (many > room) many = room;
	if (k == 1.0f) {
		for (uint64_t i = 0; i < many; i++) {
			unsigned idx = who[i].at;
			if (idx >= n) continue;
			const Pose *p = poses + idx;
			if (p->serial != who[i].serial) continue;
			to[i].at = p->now.at;
			to[i].turn = p->now.turn;
		}
		return;
	}
	if (k == 0.0f) {
		for (uint64_t i = 0; i < many; i++) {
			unsigned idx = who[i].at;
			if (idx >= n) continue;
			const Pose *p = poses + idx;
			if (p->serial != who[i].serial) continue;
			to[i].at = p->was.at;
			to[i].turn = p->was.turn;
		}
		return;
	}
	for (uint64_t i = 0; i < many; i++) {
		unsigned idx = who[i].at;
		if (idx >= n) continue;
		const Pose *p = poses + idx;
		if (p->serial != who[i].serial) continue;
		to[i].at = b3Lerp(p->was.at, p->now.at, k);
		if (p->was.turn.s == p->now.turn.s && p->was.turn.v.x == p->now.turn.v.x && p->was.turn.v.y == p->now.turn.v.y && p->was.turn.v.z == p->now.turn.v.z) {
			to[i].turn = p->now.turn;
		} else {
			to[i].turn = b3NLerp(p->was.turn, p->now.turn, k);
		}
	}
}

/* Move */

void b2d_solid_move(unsigned w, unsigned at, Place *to) {
	Space *s = b2d_space(w);
	Thing *t = thing(s, at);
	Place p = *to = place_of(to);
	if (!t) return;
	if (t->glide >= 0) s->glides[t->glide].at = NOBODY, t->glide = -1;
	if (t->walker >= 0) { b2d_walker_to(s, t->walker, p); return; }
	if (!b3Body_IsEnabled(t->id)) b3Body_Enable(t->id);
	b3Body_SetTransform(t->id, p.at, p.turn);
	b3Body_SetAwake(t->id, true);
}
void b2d_solid_glide(unsigned w, unsigned at, const Place *from, const Place *to, int steps) {
	Space *s = b2d_space(w);
	Thing *t = thing(s, at);
	if (!t || t->kind != DRIVEN3) return;
	if (t->glide < 0) {
		MORE(s->glides, s->n_glides, s->room_glides);
		t->glide = s->n_glides++;
	}
	s->glides[t->glide] = (Glide){ at, place_of(from), place_of(to), 0, b3MaxInt(steps, 1) };
}
void b2d_solid_speed(unsigned w, unsigned at, b3Vec3 *v, b3Vec3 *spin) {
	Space *s = b2d_space(w);
	Thing *t = thing(s, at);
	*v = *spin = b3Vec3_zero;
	if (!t) return;
	if (t->walker >= 0) { *v = b2d_walker_speed(s, t->walker); return; }
	*v = b3Body_GetLinearVelocity(t->id);
	*spin = b3Body_GetAngularVelocity(t->id);
}
static void stop_glide(Space *s, Thing *t) { if (t->glide >= 0) s->glides[t->glide].at = NOBODY, t->glide = -1; }
void b2d_solid_set_speed(unsigned w, unsigned at, const b3Vec3 *v) {
	Space *s = b2d_space(w);
	Thing *t = thing(s, at);
	if (!t || !fine3(*v)) return;
	stop_glide(s, t);
	if (t->walker >= 0) b2d_walker_set_speed(s, t->walker, bound3(*v, 400));
	else b3Body_SetLinearVelocity(t->id, bound3(*v, 400)), b3Body_SetAwake(t->id, true);
}
void b2d_solid_set_spin(unsigned w, unsigned at, const b3Vec3 *v) {
	Space *s = b2d_space(w);
	Thing *t = thing(s, at);
	if (!t || !fine3(*v) || t->walker >= 0) return;
	stop_glide(s, t);
	b3Body_SetAngularVelocity(t->id, bound3(*v, 47));
	b3Body_SetAwake(t->id, true);
}
/* `v` is a change of the speed, at a point of the body. */
void b2d_solid_kick_at(unsigned w, unsigned at, const b3Vec3 *point, const b3Vec3 *v) {
	Space *s = b2d_space(w);
	Thing *t = thing(s, at);
	if (!t || !fine3(*v) || !fine3(*point)) return;
	if (t->walker >= 0) { b2d_walker_set_speed(s, t->walker, b3Add(b2d_walker_speed(s, t->walker), bound3(*v, 400))); return; }
	b3Body_ApplyLinearImpulse(t->id, b3MulSV(b3Body_GetMass(t->id), bound3(*v, 400)), bound3(*point, FAR3), true);
}
/* `a` is an acceleration for the next step. */
void b2d_solid_push(unsigned w, unsigned at, const b3Vec3 *a, float dt) {
	Space *s = b2d_space(w);
	Thing *t = thing(s, at);
	if (!t || !fine3(*a)) return;
	if (t->walker >= 0) b2d_walker_set_speed(s, t->walker, b3Add(b2d_walker_speed(s, t->walker), b3MulSV(dt, bound3(*a, 10000))));
	else b3Body_ApplyForceToCenter(t->id, b3MulSV(b3Body_GetMass(t->id), bound3(*a, 10000)), true);
}
void b2d_solid_twist(unsigned w, unsigned at, const b3Vec3 *torque) {
	Thing *t = thing(b2d_space(w), at);
	if (t && fine3(*torque) && t->walker < 0) b3Body_ApplyTorque(t->id, bound3(*torque, 1e9f), true);
}
float b2d_solid_mass(unsigned w, unsigned at) { Thing *t = thing(b2d_space(w), at); return t ? b3Body_GetMass(t->id) : 0; }
int b2d_solid_sleeps(unsigned w, unsigned at) { Thing *t = thing(b2d_space(w), at); return t && !b3Body_IsAwake(t->id); }
void b2d_solid_wake(unsigned w, unsigned at) { Thing *t = thing(b2d_space(w), at); if (t) b3Body_SetAwake(t->id, true); }
int b2d_solid_awake(unsigned w) { Space *s = b2d_space(w); return s ? b3World_GetAwakeBodyCount(s->id) : 0; }
void b2d_solid_groups(unsigned w, unsigned at, unsigned group, unsigned hits) {
	Thing *t = thing(b2d_space(w), at);
	b3ShapeId few[64], *list = few;
	int n;
	if (!t) return;
	n = b3Body_GetShapeCount(t->id);
	if (n > 64 && !(list = malloc((size_t)n * sizeof *list))) return;
	n = b3Body_GetShapes(t->id, list, n);
	for (int i = 0; i < n; i++) b3Shape_SetFilter(list[i], (b3Filter){ 1ull << (group & 31), mask_of(hits), 0 }, true);
	if (t->is_blocks) ((BlockWorld *)t->grid)->s.group = group, ((BlockWorld *)t->grid)->s.hits = hits;
	if (list != few) free(list);
}

/* Look around */

static int wanted(const Space *s, const b3Shape *sh, const Seek *k) { return (sh->sensorIndex == B3_NULL_INDEX || k->sensors) && thing_of(s->world, sh) != k->skip; }

typedef struct { const Space *s; const Seek *k; b3Vec3 from, way; float best; const b3Shape *shape; b3CastOutput hit; b3ShapeCastInput *cast; int skip_blocks; } Look;
static float look_one(const b3RayCastInput *in, int proxy, uint64_t user, void *to) {
	Look *l = to;
	const b3Shape *sh = l->s->world->shapes.data + user;
	b3Transform x;
	b3CastOutput o;
	b3RayCastInput mine = *in;
	(void)proxy;
	if (l->skip_blocks && sh->type == b3_heightShape && sh->heightField->grid == GRID_BLOCKS) return l->best;
	if (!wanted(l->s, sh, l->k)) return in->maxFraction;
	x = b3GetBodyTransform(l->s->world, sh->bodyId);
	mine.origin = l->from, mine.translation = l->way, mine.maxFraction = l->best;
	o = b3RayCastShape(sh, x, &mine);
	if (o.hit && o.fraction < l->best) l->best = o.fraction, l->shape = sh, l->hit = o;
	return l->best;
}
/* Walk the 16x16x16 pieces of a BlockWorld strictly front-to-back along a 3D DDA and stop at the first hit. */
static void ray_block_world(const Space *s, unsigned at, Look *l) {
	const Thing *th = s->things + at;
	const BlockWorld *b = th->grid;
	if (!th->serial || !b || !b->n_shown || at == l->k->skip) return;
	if (b->s.sensor && !l->k->sensors) return;
	if (!((1ull << (b->s.group & 31)) & mask_of(l->k->hits))) return;
	const b3Body *body = s->world->bodies.data + (th->id.index1 - 1);
	if (body->setIndex == b3_disabledSet) return;
	b3Transform home = b3GetBodyTransform(s->world, th->id.index1 - 1);
	int ident = home.q.v.x == 0.0f && home.q.v.y == 0.0f && home.q.v.z == 0.0f && home.p.x == 0.0f && home.p.y == 0.0f && home.p.z == 0.0f;
	b3Vec3 lo = ident ? l->from : b3InvTransformPoint(home, l->from);
	b3Vec3 lw = ident ? l->way : b3InvRotateVector(home.q, l->way);
	float inv_size = 1.0f / b->size;
	float from_b[3] = { lo.x * inv_size, lo.y * inv_size, lo.z * inv_size };
	float way_b[3] = { lw.x * inv_size, lw.y * inv_size, lw.z * inv_size };
	float fc[3] = { from_b[0] * (1.0f / 16.0f), from_b[1] * (1.0f / 16.0f), from_b[2] * (1.0f / 16.0f) };
	float wc[3] = { way_b[0] * (1.0f / 16.0f), way_b[1] * (1.0f / 16.0f), way_b[2] * (1.0f / 16.0f) };
	float inv_b[3], inv[3], bias[3], next[3], t = 0.0f, end = l->best;
	int lo_p[3] = { b->min_x, b->min_y, b->min_z }, hi_p[3] = { b->max_x, b->max_y, b->max_z };
	int c[3], go[3], add[3], last = -1;
	for (int n = 0; n < 3; n++) {
		go[n] = way_b[n] > 0.0f ? 1 : way_b[n] < 0.0f ? -1 : 0;
		if (!go[n]) {
			if (!(fc[n] >= (float)lo_p[n] && fc[n] <= (float)(hi_p[n] + 1))) return;
			inv_b[n] = 0.0f, inv[n] = 0.0f, bias[n] = 0.0f;
		} else {
			inv_b[n] = 1.0f / way_b[n];
			inv[n] = inv_b[n] * 16.0f;
			bias[n] = -fc[n] * inv[n];
			float p = (float)lo_p[n] * inv[n] + bias[n], q = (float)(hi_p[n] + 1) * inv[n] + bias[n];
			float a = p < q ? p : q, z = p < q ? q : p;
			if (a > t) t = a, last = n;
			if (z < end) end = z;
		}
	}
	if (!(t <= end)) return;
	for (int n = 0; n < 3; n++) {
		float at_n = fc[n] + wc[n] * t;
		add[n] = go[n] > 0 ? 1 : 0;
		int v = n == last ? (go[n] > 0 ? lo_p[n] : hi_p[n]) : (at_n <= (float)lo_p[n] ? lo_p[n] : at_n >= (float)hi_p[n] ? hi_p[n] : (int)floorf(at_n));
		if (n != last && go[n] < 0 && at_n == (float)v && v > lo_p[n]) v--;
		c[n] = v;
		next[n] = go[n] ? (float)(c[n] + add[n]) * inv[n] + bias[n] : FLT_MAX;
	}
	b3RayCastInput in = { lo, lw, l->best };
	float t_in = t;
	int enter_axis = last;
	for (;;) {
		int n = next[0] < next[1] ? (next[0] < next[2] ? 0 : 2) : (next[1] < next[2] ? 1 : 2);
		float leave = next[n];
		float t_out = leave < end ? leave : end;
		const Piece *p = piece_at(b, c[0], c[1], c[2]);
		if (p && p->b->coarse && !B3_IS_NULL(p->shape)) {
			/* Skip the entire 16x16x16 piece if the ray passes strictly above or below its solid y-span. */
			float y0 = from_b[1] + way_b[1] * t_in - (float)p->b->y;
			float y1 = from_b[1] + way_b[1] * t_out - (float)p->b->y;
			float ymin = y0 < y1 ? y0 : y1, ymax = y0 < y1 ? y1 : y0;
			if (ymax >= (float)p->b->low_y && ymin <= (float)p->b->high_y) {
				in.maxFraction = l->best;
				b3CastOutput o = b2d_block_ray_fast(p->b, &in, from_b, way_b, inv_b, go, t_in, t_out, enter_axis);
				if (o.hit && o.fraction < l->best) {
					if (!ident) {
						o.point = b3TransformPoint(home, o.point);
						o.normal = b3RotateVector(home.q, o.normal);
					}
					l->best = o.fraction;
					l->shape = s->world->shapes.data + (p->shape.index1 - 1);
					l->hit = o;
					if (o.fraction <= leave + 1e-5f) return;
					end = l->best;
				}
			}
		}
		if (!(leave <= end) || leave > l->best) return;
		t_in = leave;
		enter_axis = n;
		c[n] += go[n];
		if (c[n] < lo_p[n] || c[n] > hi_p[n]) return;
		next[n] = (float)(c[n] + add[n]) * inv[n] + bias[n];
	}
}
static float sweep_one(const b3BoxCastInput *in, int proxy, uint64_t user, void *to) {
	Look *l = to;
	const b3Shape *sh = l->s->world->shapes.data + user;
	b3CastOutput o;
	(void)proxy;
	if (!wanted(l->s, sh, l->k)) return in->maxFraction;
	l->cast->maxFraction = l->best;
	o = b3ShapeCastShape(sh, b3GetBodyTransform(l->s->world, sh->bodyId), l->cast);
	if (o.hit && o.fraction < l->best) l->best = o.fraction, l->shape = sh, l->hit = o;
	return l->best;
}
static int seen(const Look *l, Seen *to) {
	if (!l->shape) return 0;
	*to = (Seen){ body_of(l->s, thing_of(l->s->world, l->shape)), l->shape->type == b3_meshShape || l->shape->type == b3_heightShape ? (unsigned)l->hit.triangleIndex : 0, l->hit.point, l->hit.normal, l->best * b3Length(l->way) };
	return 1;
}
int b2d_ray_on(const Space *s, b3Vec3 from, b3Vec3 to, const Seek *k, Seen *out) {
	Look l = { .s = s, .k = k, .from = from, .way = b3Sub(to, from), .best = 1.0f, .skip_blocks = s->n_block_worlds > 0 };
	if (!fine3(from) || !fine3(to)) return 0;
	from = l.from = bound3(from, 2 * FAR3), l.way = b3Sub(bound3(to, 2 * FAR3), from);
	if (!(b3LengthSquared(l.way) > 1e-12f)) return 0;
	/* Things that move first: they are few, and a hit makes the way through the still ones shorter. */
	for (int i = 2; i >= 1; i--) {
		b3RayCastInput in = { l.from, l.way, l.best };
		b3DynamicTree_RayCast(&s->world->broadPhase.trees[i], &in, mask_of(k->hits), false, look_one, &l);
	}
	/* BlockWorlds: traverse 16x16x16 pieces strictly front-to-back via hash DDA instead of out-of-order BVH leaves. */
	for (int i = 0; i < s->n_block_worlds; i++) ray_block_world(s, s->block_worlds[i], &l);
	if (s->world->broadPhase.trees[0].proxyCount > s->block_shapes) {
		b3RayCastInput in = { l.from, l.way, l.best };
		b3DynamicTree_RayCast(&s->world->broadPhase.trees[0], &in, mask_of(k->hits), false, look_one, &l);
	}
	return seen(&l, out);
}
int b2d_solid_ray(unsigned w, const b3Vec3 *from, const b3Vec3 *to, const Seek *k, Seen *out) {
	Space *s = b2d_space(w);
	return s ? b2d_ray_on(s, *from, *to, k, out) : 0;
}
typedef struct { b3Vec3 from, to; } Line;
typedef struct { Space *s; const Line *lines; const Seek *k; Seen *out; } Rays;
static void rays_some(void *to, int from, int end) {
	Rays *r = to;
	for (int i = from; i < end; i++) if (!b2d_ray_on(r->s, r->lines[i].from, r->lines[i].to, r->k, r->out + i)) r->out[i] = (Seen){ .body = { NOBODY, 0 }, .far = -1 };
}
void b2d_solid_rays(unsigned w, const Line *lines, size_t n, const Seek *k, Seen *out, size_t room) {
	Space *s = b2d_space(w);
	Rays r = { s, lines, k, out };
	if (n > room) n = room;
	if (s && n && n < 0x7FFFFFFF) b2d_spread(s, rays_some, (int)n, 64, &r);
}
/* The points of a shape for a question: a ball, a capsule that stands, or a box. */
static int points_of(const Part *q, b3Vec3 at, b3Vec3 v[8], float *r) {
	float a = bound(q->a, 0, FAR3), b = bound(q->b, 0, FAR3), c = bound(q->c, 0, FAR3);
	b3Quat t = turn_of(q->p.turn);
	*r = q->kind == 0 ? 0 : a;
	if (q->kind == 1 || (q->kind == 2 && b <= 2 * a)) { v[0] = at; return 1; }
	if (q->kind == 2) {
		b3Vec3 up = b3RotateVector(t, (b3Vec3){ 0, b / 2 - a, 0 });
		v[0] = b3Sub(at, up), v[1] = b3Add(at, up);
		return 2;
	}
	for (int i = 0; i < 8; i++) v[i] = b3Add(at, b3RotateVector(t, (b3Vec3){ i & 1 ? a / 2 : -a / 2, i & 2 ? b / 2 : -b / 2, i & 4 ? c / 2 : -c / 2 }));
	return 8;
}
int b2d_solid_sweep(unsigned w, const Part *q, const b3Vec3 *end, const Seek *k, Seen *out) {
	Space *s = b2d_space(w);
	b3Vec3 v[8];
	b3ShapeCastInput cast = { 0 };
	Look l = { .s = s, .k = k, .best = 1.0f, .cast = &cast };
	float r;
	if (!s || !fine3(q->p.at) || !fine3(*end)) return 0;
	l.from = bound3(q->p.at, FAR3), l.way = b3Sub(bound3(*end, FAR3), l.from);
	cast.proxy = (b3ShapeProxy){ v, points_of(q, l.from, v, &r), 0 };
	cast.proxy.radius = r;
	cast.translation = l.way;
	for (int i = 2; i >= 0; i--) {
		b3BoxCastInput in = { b3MakeAABB(v, cast.proxy.count, r), l.way, l.best };
		b3DynamicTree_BoxCast(&s->world->broadPhase.trees[i], &in, mask_of(k->hits), false, sweep_one, &l);
	}
	return seen(&l, out);
}
typedef struct { Space *s; const Seek *k; Body *to; uint64_t room; int n; b3ShapeProxy proxy; } Nears;
static bool near_body(int proxy, uint64_t user, void *to) {
	Nears *l = to;
	const b3Shape *sh = l->s->world->shapes.data + user;
	unsigned at = thing_of(l->s->world, sh);
	Thing *t = l->s->things + at;
	(void)proxy;
	if (t->mark == l->s->mark || !wanted(l->s, sh, l->k)) return true;
	if (!b3OverlapShape(sh, b3GetBodyTransform(l->s->world, sh->bodyId), &l->proxy)) return true;
	t->mark = l->s->mark;
	if ((uint64_t)l->n < l->room) l->to[l->n] = (Body){ at, t->serial };
	l->n++;
	return true;
}
/* All bodies that touch a shape. Returns how many they are, also when there is no room for all. */
int b2d_solid_near(unsigned w, const Part *q, const Seek *k, Body *to, size_t room) {
	Space *s = b2d_space(w);
	b3Vec3 v[8];
	Nears l = { s, k, to, room, 0, { v, 0, 0 } };
	if (!s || !fine3(q->p.at)) return 0;
	s->mark++;
	l.proxy.count = points_of(q, bound3(q->p.at, FAR3), v, &l.proxy.radius);
	for (int i = 0; i < 3; i++) b3DynamicTree_Query(&s->world->broadPhase.trees[i], b3MakeAABB(v, l.proxy.count, l.proxy.radius), mask_of(k->hits), false, near_body, &l);
	return l.n;
}
/* Kick everything in a ball away from its middle. */
void b2d_solid_blast(unsigned w, const b3Vec3 *at, float r, float speed, const Seek *k) {
	Space *s = b2d_space(w);
	Body few[256], *list = few;
	Part q = { 1, { *at, b3Quat_identity }, r, 0, 0 };
	int n;
	if (!s || !fine3(*at) || !(r > 0 && fine(r)) || !fine(speed)) return;
	n = b2d_solid_near(w, &q, k, few, 256);
	if (n > 256) {
		if (!(list = malloc((size_t)n * sizeof *list))) return;
		n = b3MinInt(n, b2d_solid_near(w, &q, k, list, (uint64_t)n));
	}
	for (int i = 0; i < n; i++) {
		Thing *t = s->things + list[i].at;
		b3Vec3 m, way, v, hit;
		float far, mass;
		if (t->kind != FREE3 && t->kind != WALKER3) continue;
		m = b3Body_GetWorldCenter(t->id);
		way = b3Sub(m, *at);
		far = b3Length(way);
		way = far > 0.001f ? b3MulSV(1 / far, way) : (b3Vec3){ 0, 1, 0 };
		/* A heavy thing gets less of it. 50 kg gets the whole speed. */
		mass = t->walker >= 0 ? 50 : b3Body_GetMass(t->id);
		v = b3MulSV(bound(speed, -400, 400) * b3MaxFloat(1 - far / r, 0.1f) * b3MinFloat(sqrtf(sqrtf(50 / b3MaxFloat(mass, 0.001f))), 2), way);
		/* The blow meets the side that looks at it, a little below the middle: things turn, and they fly up. */
		hit = b3MulAdd(m, -0.5f * b3Body_GetMinExtent(t->id), way);
		b2d_solid_kick_at(w, list[i].at, &hit, &v);
	}
	if (list != few) free(list);
}

/* Joints. The z of the frame is the axis of a hinge and of a ball, and its x is the way of a slide. */

static b3Quat frame_of(b3Vec3 axis, int slide) {
	float n = b3Length(axis);
	b3Vec3 a = fine(n) && n > 1e-6f ? b3MulSV(1 / n, axis) : (b3Vec3){ 0, 1, 0 };
	return b3ComputeQuatBetweenUnitVectors(slide ? (b3Vec3){ 1, 0, 0 } : (b3Vec3){ 0, 0, 1 }, a);
}
/* Whether a point is near enough to a body to hold it there. The solver takes the third power of this, and that must not be too large. */
static int holds(const Thing *t, b3Vec3 at) {
	b3Matrix3 i;
	float least, far = b3DistanceSquared(at, b3Body_GetWorldCenter(t->id));
	if (t->kind != FREE3) return 1;
	i = b3Body_GetLocalRotationalInertia(t->id);
	least = b3MinFloat(b3MinFloat(i.cx.x, i.cy.y), i.cz.z);
	return far < 1e10f * least;
}
typedef struct { unsigned kind; b3Vec3 at, axis; float low, high, stiff; } Join;
/* 0 one body, 1 a ball, 2 a hinge, 3 a slide, 4 a rope, 5 a rod, 6 a spring. */
uint64_t b2d_solid_join(unsigned w, unsigned a, unsigned b, const Join *j) {
	Space *s = b2d_space(w);
	Thing *p = thing(s, a), *q = thing(s, b);
	b3JointId id = b3_nullJointId;
	b3Transform x, y, f, one, two;
	int limited = j->low < j->high;
	float stiff = bound(j->stiff, 0, 1e9f);
	if (!p || !q || p == q || p->walker >= 0 || q->walker >= 0 || (p->kind != FREE3 && q->kind != FREE3)) return 0;
	if (j->kind < 4 && (!fine3(j->at) || !holds(p, bound3(j->at, FAR3)) || !holds(q, bound3(j->at, FAR3)))) return 0;
	x = b3Body_GetTransform(p->id), y = b3Body_GetTransform(q->id);
	f = (b3Transform){ bound3(j->at, FAR3), frame_of(j->axis, j->kind == 3) };
	one = b3InvMulTransforms(x, f), two = b3InvMulTransforms(y, f);
#define BASE(d) d.base.bodyIdA = p->id, d.base.bodyIdB = q->id, d.base.localFrameA = one, d.base.localFrameB = two
	if (j->kind == 0) {
		b3WeldJointDef d = b3DefaultWeldJointDef();
		BASE(d);
		id = b3CreateWeldJoint(s->id, &d);
	} else if (j->kind == 1) {
		b3SphericalJointDef d = b3DefaultSphericalJointDef();
		BASE(d);
		if (j->low >= 0 && j->low < B3_PI) d.enableConeLimit = true, d.coneAngle = j->low;
		if (j->high >= 0 && j->high < B3_PI) d.enableTwistLimit = true, d.lowerTwistAngle = -j->high, d.upperTwistAngle = j->high;
		if (stiff > 0) d.enableMotor = true, d.maxMotorTorque = stiff;
		id = b3CreateSphericalJoint(s->id, &d);
	} else if (j->kind == 2) {
		b3RevoluteJointDef d = b3DefaultRevoluteJointDef();
		BASE(d);
		if (limited) d.enableLimit = true, d.lowerAngle = bound(j->low, -0.99f * B3_PI, 0.99f * B3_PI), d.upperAngle = bound(j->high, -0.99f * B3_PI, 0.99f * B3_PI);
		if (stiff > 0) d.enableMotor = true, d.maxMotorTorque = stiff;
		id = b3CreateRevoluteJoint(s->id, &d);
	} else if (j->kind == 3) {
		b3PrismaticJointDef d = b3DefaultPrismaticJointDef();
		BASE(d);
		if (limited) d.enableLimit = true, d.lowerTranslation = bound(j->low, -FAR3, FAR3), d.upperTranslation = bound(j->high, -FAR3, FAR3);
		if (stiff > 0) d.enableMotor = true, d.maxMotorForce = stiff;
		id = b3CreatePrismaticJoint(s->id, &d);
	} else {
		b3DistanceJointDef d = b3DefaultDistanceJointDef();
		b3Vec3 m = b3Body_GetWorldCenter(p->id), n = b3Body_GetWorldCenter(q->id);
		BASE(d);
		d.base.localFrameA = (b3Transform){ b3Body_GetLocalPoint(p->id, m), b3Quat_identity };
		d.base.localFrameB = (b3Transform){ b3Body_GetLocalPoint(q->id, n), b3Quat_identity };
		d.base.collideConnected = true;
		d.length = b3MaxFloat(b3Distance(m, n), 0.01f);
		if (j->kind == 4) d.enableLimit = true, d.minLength = 0, d.maxLength = d.length, d.enableSpring = true, d.hertz = 0;
		if (j->kind == 6) d.enableSpring = true, d.hertz = bound(j->low, 0, 60), d.dampingRatio = 0.3f;
		id = b3CreateDistanceJoint(s->id, &d);
	}
	return B3_IS_NULL(id) ? 0 : b3StoreJointId(id);
}
static b3JointId link_of(uint64_t id, int *ok) { b3JointId j = b3LoadJointId(id); *ok = id && b3Joint_IsValid(j); return j; }
int b2d_solid_linked(uint64_t id) { int ok; link_of(id, &ok); return ok; }
void b2d_solid_part_joint(uint64_t id) { int ok; b3JointId j = link_of(id, &ok); if (ok) b3DestroyJoint(j, true); }
/* Turn a hinge or move a slide with this speed, and at most this strength. */
void b2d_solid_motor(uint64_t id, float speed, float strength) {
	int ok;
	b3JointId j = link_of(id, &ok);
	if (!ok || !fine(speed) || !fine(strength)) return;
	speed = bound(speed, -1000, 1000), strength = bound(strength, 0, 1e9f);
	if (b3Joint_GetType(j) == b3_revoluteJoint) b3RevoluteJoint_EnableMotor(j, strength > 0), b3RevoluteJoint_SetMotorSpeed(j, speed), b3RevoluteJoint_SetMaxMotorTorque(j, strength);
	else if (b3Joint_GetType(j) == b3_prismaticJoint) b3PrismaticJoint_EnableMotor(j, strength > 0), b3PrismaticJoint_SetMotorSpeed(j, speed), b3PrismaticJoint_SetMaxMotorForce(j, strength);
	b3Joint_WakeBodies(j);
}
/* The angle of a hinge, or how far a slide is out. */
float b2d_solid_bend(uint64_t id) {
	int ok;
	b3JointId j = link_of(id, &ok);
	if (!ok) return 0;
	return b3Joint_GetType(j) == b3_revoluteJoint ? b3RevoluteJoint_GetAngle(j) : b3Joint_GetType(j) == b3_prismaticJoint ? b3PrismaticJoint_GetTranslation(j) : 0;
}
/* How strong the joint pulls now. */
float b2d_solid_strain(uint64_t id) {
	int ok;
	b3JointId j = link_of(id, &ok);
	return ok ? b3Length(b3Joint_GetConstraintForce(j)) : 0;
}

/* World-space collider AABBs for `World3.debug_draw`. */
typedef struct { float lo[3], hi[3]; unsigned flags; } DebugBox3;
int b2d_solid_debug(unsigned w, DebugBox3 *to, size_t cap) {
	Space *s = b2d_space(w);
	if (!s || !cap) return 0;
	int out = 0;
	for (int i = 0; i < s->n_things && (size_t)out < cap; i++) {
		Thing *t = s->things + i;
		if (!t->serial || t->is_blocks || t->grid) continue;
		b3AABB aabb = b3Body_ComputeAABB(t->id);
		if (!fine3(aabb.lowerBound) || !fine3(aabb.upperBound)) continue;
		if (aabb.lowerBound.x > aabb.upperBound.x) continue;
		b3BodyType bt = b3Body_GetType(t->id);
		unsigned fl = (bt == b3_staticBody ? 1u : bt == b3_kinematicBody ? 2u : 0u) | (b3Body_IsAwake(t->id) ? 4u : 0u);
		to[out].lo[0] = aabb.lowerBound.x; to[out].lo[1] = aabb.lowerBound.y; to[out].lo[2] = aabb.lowerBound.z;
		to[out].hi[0] = aabb.upperBound.x; to[out].hi[1] = aabb.upperBound.y; to[out].hi[2] = aabb.upperBound.z;
		to[out].flags = fl;
		out++;
	}
	return out;
}

/* 3D physics world state snapshot and restore for rollback, checkpoints, and replays. */
typedef struct {
	unsigned at, serial, awake;
	float px, py, pz;
	float qx, qy, qz, qw;
	float vx, vy, vz;
	float wx, wy, wz;
} SnapBody3;

int b2d_solid_snap_size(unsigned w) {
	Space *s = b2d_space(w);
	if (!s) return 0;
	int count = 0;
	for (int i = 0; i < s->n_things; i++) if (s->things[i].serial) count++;
	return (int)(sizeof(uint32_t) * 2 + (size_t)count * sizeof(SnapBody3));
}

int b2d_solid_snap_save(unsigned w, unsigned char *to, size_t cap) {
	Space *s = b2d_space(w);
	if (!s) return 0;
	int need = b2d_solid_snap_size(w);
	if (need <= 0 || (size_t)need > cap) return 0;
	uint32_t magic = 0x33505342u; /* 'BSP3' */
	uint32_t count = (uint32_t)(((size_t)need - sizeof(uint32_t) * 2) / sizeof(SnapBody3));
	memcpy(to, &magic, 4);
	memcpy(to + 4, &count, 4);
	size_t off = 8;
	for (int i = 0; i < s->n_things; i++) {
		Thing *t = s->things + i;
		if (!t->serial) continue;
		b3Transform xf = b3Body_GetTransform(t->id);
		b3Vec3 v = t->walker >= 0 ? b2d_walker_speed(s, t->walker) : b3Body_GetLinearVelocity(t->id);
		b3Vec3 av = b3Body_GetAngularVelocity(t->id);
		SnapBody3 rec = {
			(unsigned)i, t->serial, b3Body_IsAwake(t->id) ? 1u : 0u,
			xf.p.x, xf.p.y, xf.p.z,
			xf.q.v.x, xf.q.v.y, xf.q.v.z, xf.q.s,
			v.x, v.y, v.z,
			av.x, av.y, av.z
		};
		memcpy(to + off, &rec, sizeof rec);
		off += sizeof rec;
	}
	return need;
}

bool b2d_solid_snap_load(unsigned w, const unsigned char *from, size_t n, Pose *poses, size_t n_poses) {
	Space *s = b2d_space(w);
	if (!s || !from || n < 8) return false;
	uint32_t magic = 0, count = 0;
	memcpy(&magic, from, 4);
	memcpy(&count, from + 4, 4);
	/* Overflow-safe bounds check for 32-bit wasm32 and 64-bit targets. */
	if (magic != 0x33505342u || (size_t)count > (n - 8) / sizeof(SnapBody3) || 8 + (size_t)count * sizeof(SnapBody3) != n) return false;
	size_t off = 8;
	for (uint32_t k = 0; k < count; k++) {
		SnapBody3 rec;
		memcpy(&rec, from + off, sizeof rec);
		off += sizeof rec;
		Thing *t = thing(s, rec.at);
		if (!t || t->serial != rec.serial) continue;
		b3Pos pos = { rec.px, rec.py, rec.pz };
		b3Quat raw_q = { { rec.qx, rec.qy, rec.qz }, rec.qw };
		b3Vec3 vel = { rec.vx, rec.vy, rec.vz };
		b3Vec3 avel = { rec.wx, rec.wy, rec.wz };
		if (!fine3(pos) || !fine3(vel) || !fine3(avel) || !fine(raw_q.v.x) || !fine(raw_q.v.y) || !fine(raw_q.v.z) || !fine(raw_q.s)) continue;
		b3Quat rot = turn_of(raw_q);
		if (t->walker >= 0) {
			b2d_walker_to(s, t->walker, (Place){ pos, rot });
			b2d_walker_set_speed(s, t->walker, vel);
		} else {
			b3Body_SetTransform(t->id, pos, rot);
			if (t->kind == FREE3 || t->kind == DRIVEN3) {
				b3Body_SetLinearVelocity(t->id, vel);
				b3Body_SetAngularVelocity(t->id, avel);
				if (t->kind == FREE3) b3Body_SetAwake(t->id, rec.awake != 0);
			}
		}
		if (rec.at < n_poses) {
			Place st = { pos, rot };
			poses[rec.at].now = st;
			poses[rec.at].was = st;
		}
	}
	s->n_moved = 0;
	s->n_glides = 0;
	return true;
}
