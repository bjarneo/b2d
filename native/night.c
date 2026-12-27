/* How far each lamp of a night sees, in 1024 directions around it. */
#include <math.h>
#include <string.h>

typedef struct { float x0, y0, x1, y1, thick; } Edge;
typedef struct { float left, top, cell; unsigned across, down; } Grid;
typedef struct { float x, y, reach, size, deep; } Lamp;

/* The directions go around a square: 256 on each of its four sides. Along one side, one divided by the distance to a straight wall grows by the same
   amount from direction to direction. So a row first has these numbers, and a wall needs no division for each direction. */
enum { SIDE = 256, ALL = SIDE * 4, WIDE = 32 };
static float slant[SIDE];
static unsigned stamp;

/* The side in which a point is: 0 right, 1 down, 2 left, 3 up. */
static inline unsigned side_of(float x, float y) {
	unsigned a = x + y > 0, b = x - y > 0;
	return a ? b ^ 1 : 2 + b;
}
static void one_wall(float *restrict row, const Edge *e, const Lamp *l, float scale) {
	float ax = (e->x0 - l->x) * scale, ay = (e->y0 - l->y) * scale, bx = (e->x1 - l->x) * scale, by = (e->y1 - l->y) * scale;
	float c = ax * by - ay * bx, nx, ny;
	unsigned side, many;
	if (fabsf(c) < 1e-9f) return;
	/* From now on, the wall goes clockwise around the lamp. */
	if (c < 0) {
		float x = ax, y = ay;
		ax = bx; ay = by; bx = x; by = y;
		c = -c;
		/* The front of a box lets the light in as far as a line beside it, so that its face can be seen. The back of a box ends the light. */
		if (e->thick != 0) c += l->deep * scale * sqrtf((bx - ax) * (bx - ax) + (by - ay) * (by - ay));
	}
	nx = by - ay;
	ny = ax - bx;
	c = 1 / c;
	side = side_of(ax, ay);
	many = (side_of(bx, by) - side) & 3;
	for (unsigned i = 0; i <= many; i++, side = (side + 1) & 3) {
		/* Look at it as if this side were the right one: `t` goes from -1 to 1 along it. */
		float px = side == 0 ? nx : side == 1 ? ny : side == 2 ? -nx : -ny, py = side == 0 ? ny : side == 1 ? -nx : side == 2 ? -ny : nx;
		float t0 = i ? -1 : side & 1 ? -ax / ay : ay / ax, t1 = i < many ? 1 : side & 1 ? -bx / by : by / bx;
		float step = py * c * (2.0f / SIDE), from = (px + py * (1.0f / SIDE - 1)) * c, *restrict to = row + side * SIDE;
		int k0, k1;
		/* The middle of a box side can lie on a corner of the square, where a division has no meaning. */
		if (!(t0 >= -1)) t0 = -1;
		if (!(t1 <= 1)) t1 = 1;
		if (t1 <= t0) continue;
		k0 = (int)((t0 + 1) * (SIDE / 2) + 0.5f);
		k1 = (int)((t1 + 1) * (SIDE / 2) + 0.5f);
		/* A thin thing far away still takes one direction. */
		if (k1 <= k0) { k0 = (int)((t0 + t1 + 2) * (SIDE / 4)); k1 = k0 + 1; }
		if (k1 > SIDE) k1 = SIDE;
		for (int k = k0; k < k1; k++) {
			float d = (from + step * (float)k) * slant[k];
			to[k] = d > to[k] ? d : to[k];
		}
	}
}
static int near_it(const Edge *e, const Lamp *l) {
	float x0 = e->x0 < e->x1 ? e->x0 : e->x1, x1 = e->x0 < e->x1 ? e->x1 : e->x0, y0 = e->y0 < e->y1 ? e->y0 : e->y1, y1 = e->y0 < e->y1 ? e->y1 : e->y0;
	float x = l->x < x0 ? x0 - l->x : l->x > x1 ? l->x - x1 : 0, y = l->y < y0 ? y0 - l->y : l->y > y1 ? l->y - y1 : 0;
	return x * x + y * y <= l->reach * l->reach;
}

/* The nearest wall in each direction, and the nearest and the farthest one in the directions beside it, where its soft shadow can fall.
   Returns how many walls the lamp has near it. */
unsigned b2d_lamp_row(const Lamp *l, const Edge *walls, unsigned long nw, const Grid *g, const unsigned *starts, unsigned long ns, const unsigned *list, unsigned long nl, unsigned *seen, unsigned long nn, const Edge *moving, unsigned long nm, unsigned short *restrict out, unsigned long no) {
	float row[ALL], low[ALL + WIDE * 4], high[ALL + WIDE * 4], first = 2;
	float scale = 1 / l->reach;
	unsigned found = 0;
	int wide = 2;
	if (no < ALL * 4) return 0;
	if (slant[0] == 0) for (int k = 0; k < SIDE; k++) { float t = ((float)k + 0.5f) * (2.0f / SIDE) - 1; slant[k] = 1 / sqrtf(1 + t * t); }
	for (int k = 0; k < ALL; k++) row[k] = 1 / 1.9f;
	if (nw && g->across && ns > (unsigned long)g->across * g->down) {
		float x0 = floorf((l->x - l->reach - g->left) / g->cell), x1 = floorf((l->x + l->reach - g->left) / g->cell);
		float y0 = floorf((l->y - l->reach - g->top) / g->cell), y1 = floorf((l->y + l->reach - g->top) / g->cell);
		if (x0 < 0) x0 = 0;
		if (y0 < 0) y0 = 0;
		if (x1 > (float)(g->across - 1)) x1 = (float)(g->across - 1);
		if (y1 > (float)(g->down - 1)) y1 = (float)(g->down - 1);
		if (++stamp == 0) { memset(seen, 0, nn * sizeof *seen); stamp = 1; }
		if (x1 >= x0) for (int y = (int)y0; y <= (int)y1; y++) {
			unsigned at = starts[(unsigned)y * g->across + (unsigned)x0], end = starts[(unsigned)y * g->across + (unsigned)x1 + 1];
			for (; at < end && at < nl; at++) {
				unsigned i = list[at];
				/* A long wall is in more than one cell. */
				if (i >= nw || i >= nn || seen[i] == stamp) continue;
				seen[i] = stamp;
				if (near_it(walls + i, l)) { one_wall(row, walls + i, l, scale); found++; }
			}
		}
	}
	for (unsigned long i = 0; i < nm; i++) if (near_it(moving + i, l)) { one_wall(row, moving + i, l, scale); found++; }
	for (int k = 0; k < ALL; k++) row[k] = 1 / row[k];
	for (int k = 0; k < ALL; k++) first = row[k] < first ? row[k] : first;
	/* How many directions the softest shadow is wide. */
	if (first < 1) {
		float w = l->size * scale / (first > 0.004f ? first : 0.004f) * SIDE + 2;
		while (wide < WIDE && (float)wide < w) wide *= 2;
	}
	/* The smallest and the largest number of `wide` neighbours, by doubling. The row goes around, so its start comes once more at its end. */
	memcpy(low + WIDE, row, sizeof row);
	memcpy(low, row + ALL - WIDE, WIDE * sizeof(float));
	memcpy(low + WIDE + ALL, row, WIDE * 3 * sizeof(float));
	memcpy(high, low, sizeof low);
	for (int s = 1; s < wide; s *= 2) for (int k = 0; k < ALL + WIDE * 4 - WIDE; k++) {
		low[k] = low[k + s] < low[k] ? low[k + s] : low[k];
		high[k] = high[k + s] > high[k] ? high[k + s] : high[k];
	}
	for (int k = 0; k < ALL; k++) {
		const float *a = low + WIDE + k, *b = high + WIDE + k;
		float n = a[-wide] < a[1] ? a[-wide] : a[1], f = b[-wide] > b[1] ? b[-wide] : b[1];
		n = row[k] < n ? row[k] : n;
		f = row[k] > f ? row[k] : f;
		out[k * 4] = (unsigned short)(row[k] * 32767.0f);
		out[k * 4 + 1] = (unsigned short)(n * 32767.0f);
		out[k * 4 + 2] = (unsigned short)(f * 32767.0f + 1);
		out[k * 4 + 3] = (unsigned short)wide;
	}
	return found;
}
