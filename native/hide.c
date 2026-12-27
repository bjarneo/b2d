/* Which things in a scene in 3D are behind solid boxes. The boxes go into a small picture of how near they are, on the processor. */
#include <math.h>
#include <string.h>

/* The picture has one number for each pixel: 1 / the distance to the nearest box. 0 is nothing. */
enum { W = 160, H = 96 };
static float map[H][W];
/* A row or a column of `most` tells the smallest number of a block of 8x8 pixels. */
static float least[H / 8][W / 8];
static float to[16];
int b2d_hides;
/* How long the rows for x and y are: how much one unit of the world changes them. */
static float wide[2];

/* From the world to the small picture: x and y in pixels, and 1 / the distance. Returns 0 for a point that is not in front of the camera. */
static int project(const float *p, float *q) {
	float w = to[3] * p[0] + to[7] * p[1] + to[11] * p[2] + to[15];
	if (w < 0.05f) return 0;
	w = 1 / w;
	q[0] = ((to[0] * p[0] + to[4] * p[1] + to[8] * p[2] + to[12]) * w * 0.5f + 0.5f) * W;
	q[1] = ((to[1] * p[0] + to[5] * p[1] + to[9] * p[2] + to[13]) * w * 0.5f + 0.5f) * H;
	q[2] = w;
	return 1;
}

void b2d_hide_start(const float *matrix) {
	memcpy(to, matrix, 64);
	for (int i = 0; i < 2; i++) wide[i] = sqrtf(to[i] * to[i] + to[4 + i] * to[4 + i] + to[8 + i] * to[8 + i]);
	memset(map, 0, sizeof map);
	memset(least, 0, sizeof least);
	b2d_hides = 0;
}

/* Is this part of the picture behind solid boxes, all of it, for a thing that starts at 1 / the distance `near`? */
static int covered(float x0, float x1, float y0, float y1, float near) {
	int xa = x0 < 0 ? 0 : (int)x0, xb = x1 > W - 1 ? W - 1 : (int)x1, ya = y0 < 0 ? 0 : (int)y0, yb = y1 > H - 1 ? H - 1 : (int)y1;
	if (xa > xb || ya > yb) return 0;
	for (int y = ya; y <= yb; ) {
		int next = (y | 7) + 1 < yb + 1 ? (y | 7) + 1 : yb + 1;
		for (int x = xa; x <= xb; ) {
			int end = (x | 7) + 1 < xb + 1 ? (x | 7) + 1 : xb + 1;
			if (least[y >> 3][x >> 3] <= near) for (int i = y; i < next; i++) for (int k = x; k < end; k++) if (map[i][k] <= near) return 0;
			x = end;
		}
		y = next;
	}
	return 1;
}
/* The four corners of each side. Bit 0 of a corner is x, bit 1 is y and bit 2 is z. The sides are -x, +x, -y, +y, -z, +z. */
static const unsigned char side[6][4] = { {0, 2, 6, 4}, {1, 3, 7, 5}, {0, 1, 5, 4}, {2, 3, 7, 6}, {0, 1, 3, 2}, {4, 5, 7, 6} };

void b2d_hide_stop(void) { b2d_hides = 0; }

/* Add solid boxes: the middle, and half of the size. */
static void hide_box(const float *box, const float *eye) {
	{
		float q[8][3], line[12][3], plane[3][3], x0 = W, x1 = 0, y0 = H, y1 = 0;
		int front[6], lines = 0, planes = 0, ok = 1;
		float mx, my, near;
		for (int i = 0; i < 8 && ok; i++) {
			float p[3];
			for (int k = 0; k < 3; k++) p[k] = box[k] + (i >> k & 1 ? box[k + 3] : -box[k + 3]);
			ok = project(p, q[i]);
		}
		/* A box that goes past the camera hides nothing here. That is always right, and seldom a loss. */
		if (!ok) return;
		mx = my = near = 0;
		for (int i = 0; i < 8; i++) {
			mx += q[i][0] / 8; my += q[i][1] / 8; near = fmaxf(near, q[i][2]);
			x0 = fminf(x0, q[i][0]); x1 = fmaxf(x1, q[i][0]);
			y0 = fminf(y0, q[i][1]); y1 = fmaxf(y1, q[i][1]);
		}
		if (x1 - x0 < 2 || y1 - y0 < 2 || x1 <= 0 || y1 <= 0 || x0 >= W || y0 >= H) return;
		/* The boxes come from near to far, so many are behind others already. */
		if (b2d_hides && covered(x0, x1, y0, y1, near)) return;
		for (int k = 0; k < 3; k++) {
			front[k * 2] = eye[k] < box[k] - box[k + 3];
			front[k * 2 + 1] = eye[k] > box[k] + box[k + 3];
		}
		for (int s = 0; s < 6; s++) {
			if (!front[s]) continue;
			/* 1 / the distance is the same slope everywhere on a side. A ray goes into the box at the last side that it meets. */
			const float *a = q[side[s][0]], *b = q[side[s][1]], *c = q[side[s][3]];
			float ux = b[0] - a[0], uy = b[1] - a[1], vx = c[0] - a[0], vy = c[1] - a[1], uz = b[2] - a[2], vz = c[2] - a[2], d = ux * vy - uy * vx;
			if (fabsf(d) < 1e-3f || planes == 3) { ok = 0; break; }
			plane[planes][0] = (uz * vy - vz * uy) / d;
			plane[planes][1] = (vz * ux - uz * vx) / d;
			plane[planes][2] = a[2] - plane[planes][0] * a[0] - plane[planes][1] * a[1];
			planes++;
			/* Its lines that the camera sees only from one side are the outline of the box. */
			for (int e = 0; e < 4; e++) {
				int i = side[s][e], j = side[s][(e + 1) & 3], both = 0;
				for (int o = 0; o < 6; o++) {
					int has = 0;
					if (o == s || !front[o]) continue;
					for (int k = 0; k < 4; k++) has += side[o][k] == i || side[o][k] == j;
					both |= has == 2;
				}
				if (both) continue;
				float A = q[i][1] - q[j][1], B = q[j][0] - q[i][0], C = -(A * q[i][0] + B * q[i][1]);
				if (A * mx + B * my + C < 0) { A = -A; B = -B; C = -C; }
				/* Only pixels that the box covers completely count. */
				C -= (fabsf(A) + fabsf(B)) * 0.5f;
				line[lines][0] = A; line[lines][1] = B; line[lines][2] = C;
				lines++;
			}
		}
		if (!ok || !planes) return;
		int xa = x0 < 0 ? 0 : (int)x0, xb = x1 > W - 1 ? W - 1 : (int)x1, ya = y0 < 0 ? 0 : (int)y0, yb = y1 > H - 1 ? H - 1 : (int)y1;
		for (int y = ya; y <= yb; y++) {
			float from = (float)xa + 0.5f, end = (float)xb + 0.5f, py = (float)y + 0.5f;
			/* The part of this row that is inside of all lines. */
			for (int i = 0; i < lines; i++) {
				float rest = line[i][1] * py + line[i][2];
				if (fabsf(line[i][0]) < 1e-6f) { if (rest < 0) end = -1; continue; }
				if (line[i][0] > 0) from = fmaxf(from, -rest / line[i][0]); else end = fminf(end, -rest / line[i][0]);
			}
			if (from > end) continue;
			int a = (int)ceilf(from - 0.5f), b = (int)floorf(end - 0.5f);
			if (a < 0) a = 0;
			if (b > W - 1) b = W - 1;
			float p[3][2];
			for (int i = 0; i < 3; i++) {
				const float *s = plane[i < planes ? i : 0];
				/* The far edge of the pixel, to be sure. */
				p[i][0] = s[0];
				p[i][1] = s[1] * py + s[2] - (fabsf(s[0]) + fabsf(s[1])) * 0.5f + s[0] * 0.5f;
			}
			float *row = map[y];
			for (int x = a; x <= b; x++) {
				float v0 = p[0][0] * (float)x + p[0][1], v1 = p[1][0] * (float)x + p[1][1], v2 = p[2][0] * (float)x + p[2][1];
				float v = v0 < v1 ? v0 : v1;
				v = v < v2 ? v : v2;
				row[x] = row[x] > v ? row[x] : v;
			}
		}
		b2d_hides = 1;
		for (int y = ya >> 3; y <= yb >> 3; y++) for (int x = xa >> 3; x <= xb >> 3; x++) {
			float low[8];
			memcpy(low, map[y * 8] + x * 8, sizeof low);
			for (int i = 1; i < 8; i++) for (int k = 0; k < 8; k++) low[k] = low[k] < map[y * 8 + i][x * 8 + k] ? low[k] : map[y * 8 + i][x * 8 + k];
			for (int k = 4; k; k >>= 1) for (int i = 0; i < k; i++) low[i] = low[i] < low[i + k] ? low[i] : low[i + k];
			least[y][x] = low[0];
		}
	}
}
void b2d_hide_boxes(const float *box, unsigned long n, const float *eye) {
	static struct { float far; unsigned at; } order[1024];
	if (n > 1024) n = 1024;
	for (unsigned i = 0; i < n; i++) {
		float d = 0;
		unsigned k = i;
		for (int j = 0; j < 3; j++) { float v = fmaxf(fabsf(box[i * 6 + (unsigned)j] - eye[j]) - box[i * 6 + 3 + (unsigned)j], 0); d += v * v; }
		for (; k && order[k - 1].far > d; k--) order[k] = order[k - 1];
		order[k].far = d; order[k].at = i;
	}
	for (unsigned i = 0; i < n; i++) hide_box(box + order[i].at * 6, eye);
}

/* Is a ball behind solid boxes? This is quicker than a box, and right for small things. */
int b2d_hidden_ball(const float *p, float r) {
	float w, x, y, a, b;
	if (!b2d_hides) return 0;
	w = to[3] * p[0] + to[7] * p[1] + to[11] * p[2] + to[15];
	if (w - r < 0.05f) return 0;
	x = (to[0] * p[0] + to[4] * p[1] + to[8] * p[2] + to[12]) / w;
	y = (to[1] * p[0] + to[5] * p[1] + to[9] * p[2] + to[13]) / w;
	/* No point of the ball is farther than this from its middle in the picture. */
	a = r * (wide[0] + fabsf(x)) / (w - r);
	b = r * (wide[1] + fabsf(y)) / (w - r);
	return covered(((x - a) * 0.5f + 0.5f) * W, ((x + a) * 0.5f + 0.5f) * W, ((y - b) * 0.5f + 0.5f) * H, ((y + b) * 0.5f + 0.5f) * H, 1 / (w - r));
}

/* Is all of this box behind solid ones? */
int b2d_hidden(const float *middle, const float *half) {
	float x0 = 1e30f, x1 = -1e30f, y0 = 1e30f, y1 = -1e30f, near = 0;
	if (!b2d_hides) return 0;
	for (int i = 0; i < 8; i++) {
		float p[3], q[3];
		for (int k = 0; k < 3; k++) p[k] = middle[k] + (i >> k & 1 ? half[k] : -half[k]);
		if (!project(p, q)) return 0;
		x0 = fminf(x0, q[0]); x1 = fmaxf(x1, q[0]);
		y0 = fminf(y0, q[1]); y1 = fmaxf(y1, q[1]);
		near = fmaxf(near, q[2]);
	}
	return covered(x0, x1, y0, y1, near);
}
