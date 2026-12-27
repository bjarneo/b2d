/* Particles in 3D: a step for all of them, and the pictures that show them. */
#include <math.h>
#include <string.h>

/* These are the same in src/grains.blood. */
typedef struct { float at[3], age, speed[3], pace, angle, spin, size; } Grain;
typedef struct { float pull[3], drag, floor, bounce, size, size_end, size_middle, color[4], color_end[4]; unsigned has_floor; } Rules;
typedef struct { float at[3], size, angle; unsigned tint; } Spot;

/* Moves all of them, takes out those that are over, and returns how many are left. */
unsigned long b2d_grains(Grain *g, unsigned long n, const Rules *r, float dt, Spot *to) {
	const float slow = 1 / (1 + r->drag * dt), px = r->pull[0] * dt, py = r->pull[1] * dt, pz = r->pull[2] * dt;
	unsigned long left = 0;
	for (unsigned long i = 0; i < n; i++) {
		Grain q = g[i];
		q.age += q.pace * dt;
		if (q.age >= 1) continue;
		q.speed[0] = (q.speed[0] + px) * slow;
		q.speed[1] = (q.speed[1] + py) * slow;
		q.speed[2] = (q.speed[2] + pz) * slow;
		q.at[0] += q.speed[0] * dt;
		q.at[1] += q.speed[1] * dt;
		q.at[2] += q.speed[2] * dt;
		q.angle += q.spin * dt;
		if (r->has_floor && q.at[1] < r->floor && q.speed[1] < 0) {
			q.at[1] = r->floor;
			q.speed[1] *= -r->bounce;
			q.speed[0] *= 0.7f;
			q.speed[2] *= 0.7f;
			q.spin *= 0.6f;
		}
		{
			/* The size goes from the first one over the middle one to the last one. */
			float a = q.age, k = a < 0.5f ? r->size + (r->size_middle - r->size) * a * 2 : r->size_middle + (r->size_end - r->size_middle) * (a * 2 - 1);
			unsigned c = 0;
			for (int j = 0; j < 4; j++) {
				float v = r->color[j] + (r->color_end[j] - r->color[j]) * a;
				v = v < 0 ? 0 : v > 1 ? 1 : v;
				c |= (unsigned)(v * 255 + 0.5f) << (j * 8);
			}
			memcpy(to[left].at, q.at, 12);
			to[left].size = k * q.size;
			to[left].angle = q.angle;
			to[left].tint = c;
		}
		g[left++] = q;
	}
	return left;
}
