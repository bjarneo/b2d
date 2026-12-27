/* Ground from heights and pieces of blocks, as shapes for Box3D. They lie in the memory as a height field with the field `grid` set. */
#pragma once
#include "../vendor/box3d/src/shape.h"
#include "box3d/collision.h"

#define GRID_BLOCKS 1
#define GRID_GROUND 2
#define PIECE 16
/* Everything below this is no ground, as in src/ground.blood. */
#define NONE_BELOW -0.5e9f

/* 16 by 16 by 16 blocks. One bit for each, and one more block on each side: those belong to the pieces beside this one. */
typedef struct {
	b3HeightFieldData base;
	float size;
	int x, y, z;
	int count;
	/* One bit for each 4 by 4 by 4 of them: is there a block? Rays go over the empty ones in one step. */
	unsigned long long coarse;
	unsigned rows[PIECE + 2][PIECE + 2]; /* [y + 1][z + 1], bit x + 1 */
} Blocks;

/* The same triangles as Heights.shape of src/ground.blood. */
typedef struct {
	b3HeightFieldData base;
	int w, d;
	float cell, x, z;
	float *at;
	/* The lowest and the highest point of each 8 by 8 cells, for long rays. */
	int bw, bd;
	float *low, *high;
} Ground;

static inline int block_at(const Blocks *b, int x, int y, int z) { return b->rows[y + 1][z + 1] >> (x + 1) & 1; }

static inline int coarse_bit(int x, int y, int z) { return (y >> 2) << 4 | (z >> 2) << 2 | x >> 2; }

b3Triangle b2d_grid_triangle(const b3HeightFieldData *h, int index);
bool b2d_grid_neighbor(const b3HeightFieldData *h, int index, int edge, b3Vec3 *normal);
bool b2d_grid_convex(const b3HeightFieldData *h, int index, int corner);
/* Blocks only: does this direction leave the corner of a triangle without going into a block or along one? */
bool b2d_grid_cone(const b3HeightFieldData *h, int index, int corner, b3Vec3 way, float slack);
int b2d_grid_fan(const b3HeightFieldData *h, int corner, int to[6]);
b3CastOutput b2d_grid_ray(const b3HeightFieldData *h, const b3RayCastInput *in);
b3CastOutput b2d_grid_cast(const b3HeightFieldData *h, const b3ShapeCastInput *in);
bool b2d_grid_overlap(const b3HeightFieldData *h, b3Transform at, const b3ShapeProxy *proxy);
void b2d_grid_query(const b3HeightFieldData *h, b3AABB box, b3MeshQueryFcn *f, void *to);

/* Get the box around the grid ready, after its numbers are there. */
void b2d_blocks_ready(Blocks *b);
/* Look again at the 4 by 4 by 4 blocks around this one. */
void b2d_blocks_look(Blocks *b, int x, int y, int z);
void b2d_ground_ready(Ground *g, int i0, int j0, int i1, int j1);
/* The height of the ground at a place, or -1e9. */
float b2d_ground_height(const Ground *g, float x, float z);
