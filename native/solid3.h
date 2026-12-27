/* Worlds with physics in 3D: what native/solid3.c, walker3.c and car3.c share. */
#pragma once
#include "grid3.h"
#include "../vendor/box3d/src/physics_world.h"
#include "../vendor/box3d/src/body.h"
#include "../vendor/box3d/src/contact.h"
#include "../vendor/box3d/src/joint.h"
#include "../vendor/box3d/src/broad_phase.h"
#include "box3d/box3d.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define NOBODY 0xFFFFFFFFu
/* Nothing goes farther than this from the middle of the world, and nothing is larger. */
#define FAR3 50000.0f

enum { FREE3, FIXED3, DRIVEN3, WALKER3 };

typedef struct { b3Vec3 at; b3Quat turn; } Place;
/* Where a body is now and where it was one step ago. src/solid3.blood keeps one for each body. */
typedef struct { unsigned serial, kind; Place now, was; } Pose;
typedef struct {
	unsigned kind, sensor, upright, bullet;
	float density, friction, bounce, roll, drag, spin_drag, gravity, mass;
	unsigned group, hits;
	b3Vec3 belt;
} Solid;
/* A body for the game: its number, and which one of all that had this number. */
typedef struct { unsigned at, serial; } Body;
typedef struct { Body a, b; b3Vec3 at, normal; float speed; } Touch;
typedef struct { Body body; unsigned part; b3Vec3 point, normal; float far; } Seen;
typedef struct { unsigned hits, skip, sensors; } Seek;

/* What b2d keeps for a body beside Box3D. */
typedef struct {
	b3BodyId id;
	unsigned serial, kind, mark;
	int walker, car, glide;
	void *grid; /* a World of blocks, or Ground */
	int is_blocks;
	b3MeshData *mesh;
} Thing;

typedef struct { int x, y, z; b3ShapeId shape; Blocks *b; } Piece;
/* Pieces of blocks, found by their place. */
typedef struct {
	float size;
	Solid s;
	Piece *pieces;
	int n, room;
	int *table; /* the number of a piece plus one */
	int table_size;
	/* Inclusive range of piece coordinates that exist, and count of shapes currently in Box3D's static tree. */
	int min_x, min_y, min_z, max_x, max_y, max_z, n_shown;
} BlockWorld;

typedef struct { unsigned at; Place from, to; int step, steps; } Glide;

typedef struct Walker Walker;
typedef struct Car Car;

typedef struct {
	int used;
	b3WorldId id;
	b3World *world;
	Thing *things;
	int n_things, room_things;
	unsigned *free;
	int n_free, room_free;
	/* The bodies that moved in the last step. */
	unsigned *moved;
	int n_moved, room_moved;
	Touch *touches;
	int n_touches, room_touches;
	Body *parted;
	int n_parted, room_parted;
	Glide *glides;
	int n_glides, room_glides;
	Walker *walkers;
	int n_walkers, room_walkers;
	Car *cars;
	int n_cars, room_cars;
	/* Bodies that hold a BlockWorld, and total piece shapes in trees[0] across all of them. */
	unsigned *block_worlds;
	int n_block_worlds, room_block_worlds, block_shapes;
	unsigned mark;
	b3Vec3 gravity;
} Space;

Space *b2d_space(unsigned w);

/* Make room for one more thing in a list. */
void *b2d_grow(void *list, int *room, int n, size_t size);
#define MORE(list, n, room) ((n) < (room) ? (void)0 : (void)((list) = b2d_grow((list), &(room), (n), sizeof *(list))))

static inline int fine(float v) { return v - v == 0; }
static inline int fine3(b3Vec3 v) { return fine(v.x) && fine(v.y) && fine(v.z); }
static inline float bound(float v, float low, float high) { return v > low ? v < high ? v : high : low; }
static inline b3Vec3 bound3(b3Vec3 v, float most) { return (b3Vec3){ bound(v.x, -most, most), bound(v.y, -most, most), bound(v.z, -most, most) }; }
static inline b3Quat turn_of(b3Quat q) {
	float n = q.v.x * q.v.x + q.v.y * q.v.y + q.v.z * q.v.z + q.s * q.s;
	return fine(n) && n > 1e-12f ? b3NormalizeQuat(q) : b3Quat_identity;
}
static inline Place place_of(const Place *p) { return (Place){ bound3(p->at, FAR3), turn_of(p->turn) }; }
static inline b3Transform xf(Place p) { return (b3Transform){ p.at, p.turn }; }
static inline unsigned thing_of(const b3World *w, const b3Shape *s) { return (unsigned)(uintptr_t)w->bodies.data[s->bodyId].userData; }
static inline unsigned long long mask_of(unsigned hits) { return hits == 0xFFFFFFFFu ? ~0ull : hits; }

/* Do a job for the numbers from 0 to n, on the threads of the world. Each piece gets `grain` numbers. */
void b2d_spread(Space *s, void (*job)(void *to, int from, int end), int n, int grain, void *to);

void b2d_hear(Space *s, unsigned a, unsigned b, b3Vec3 at, b3Vec3 normal, float speed);
static inline Body body_of(const Space *s, unsigned at) { return at < (unsigned)s->n_things ? (Body){ at, s->things[at].serial } : (Body){ NOBODY, 0 }; }
int b2d_ray_on(const Space *s, b3Vec3 from, b3Vec3 to, const Seek *k, Seen *out);

/* native/walker3.c */
void b2d_walkers_step(Space *s, float dt);
void b2d_walkers_after(Space *s, Pose *poses, int n);
void b2d_walkers_done(Space *s);
void b2d_walker_gone(Space *s, int i);
void b2d_walker_to(Space *s, int i, Place to);
b3Vec3 b2d_walker_speed(Space *s, int i);
void b2d_walker_set_speed(Space *s, int i, b3Vec3 v);
/* native/car3.c */
void b2d_cars_step(Space *s, float dt);
void b2d_cars_done(Space *s);
void b2d_car_gone(Space *s, int i);

/* The body is new, and it has no shape yet. A place that is none becomes one. */
unsigned b2d_solid_body(unsigned w, Place *at, const Solid *s, unsigned *serial);
b3ShapeDef b2d_solid_shape(const Solid *s);
