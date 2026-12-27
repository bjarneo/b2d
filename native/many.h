/* The loops of many.c. That file takes them two times: for every processor, and for those with AVX2.
   A place is 12 numbers: 3 for its point, 4 for its turn, its size, 3 for its stretch, and its colour. */

static inline F8 IN(two)(const float *a, const float *b) {
	V4 x, y;
	memcpy(&x, a, 16);
	memcpy(&y, b, 16);
	return MIX(x, y, 0, 1, 2, 3, 4, 5, 6, 7);
}
/* Four rows of eight numbers: 4 by 4 of them change from rows to columns, in both halves. */
static inline void IN(across)(F8 *a, F8 *b, F8 *c, F8 *d) {
	F8 x = MIX(*a, *b, 0, 8, 1, 9, 4, 12, 5, 13), y = MIX(*a, *b, 2, 10, 3, 11, 6, 14, 7, 15);
	F8 z = MIX(*c, *d, 0, 8, 1, 9, 4, 12, 5, 13), w = MIX(*c, *d, 2, 10, 3, 11, 6, 14, 7, 15);
	*a = MIX(x, z, 0, 1, 8, 9, 4, 5, 12, 13);
	*b = MIX(x, z, 2, 3, 10, 11, 6, 7, 14, 15);
	*c = MIX(y, w, 0, 1, 8, 9, 4, 5, 12, 13);
	*d = MIX(y, w, 2, 3, 10, 11, 6, 7, 14, 15);
}
static inline void IN(give)(float *to, F8 v, int stream) {
#ifdef WIDE
	if (stream) { _mm256_stream_ps(to, (__m256)v); return; }
#elif defined(__x86_64__)
	if (stream) {
		_mm_stream_ps(to, (__m128)MIX(v, v, 0, 1, 2, 3));
		_mm_stream_ps(to + 4, (__m128)MIX(v, v, 4, 5, 6, 7));
		return;
	}
#endif
	(void)stream;
	memcpy(to, &v, 32);
}

/* Which places can be seen, as a list of their numbers: a ball around the thing against each wall. Returns how many. `near` gets the least distance. */
static unsigned IN(sift)(const Walls *w, const float *eye, const Place *p, unsigned long from, unsigned long n, const float *box, unsigned *to, float *near) {
	const float reach = sqrtf(box[3] * box[3] + box[4] * box[4] + box[5] * box[5]);
	const int off = box[0] != 0 || box[1] != 0 || box[2] != 0;
	F8 low = ALL(*near);
	unsigned count = 0;
	for (unsigned long i = from; i < n; i += 8) {
		const float *at[8];
		for (int k = 0; k < 8; k++) at[k] = p[i + k < n ? i + k : n - 1].v;
		F8 a = IN(two)(at[0], at[4]), b = IN(two)(at[1], at[5]), c = IN(two)(at[2], at[6]), qx = IN(two)(at[3], at[7]);
		F8 qy = IN(two)(at[0] + 4, at[4] + 4), qz = IN(two)(at[1] + 4, at[5] + 4), qw = IN(two)(at[2] + 4, at[6] + 4), size = IN(two)(at[3] + 4, at[7] + 4);
		F8 sx = IN(two)(at[0] + 8, at[4] + 8), sy = IN(two)(at[1] + 8, at[5] + 8), sz = IN(two)(at[2] + 8, at[6] + 8), tint = IN(two)(at[3] + 8, at[7] + 8);
		IN(across)(&a, &b, &c, &qx);
		IN(across)(&qy, &qz, &qw, &size);
		IN(across)(&sx, &sy, &sz, &tint);
		/* Where the middle of the thing goes. */
		if (off) {
			F8 x = size * sx * box[0], y = size * sy * box[1], z = size * sz * box[2];
			F8 tx = 2 * (qy * z - qz * y), ty = 2 * (qz * x - qx * z), tz = 2 * (qx * y - qy * x);
			a += x + qw * tx + (qy * tz - qz * ty);
			b += y + qw * ty + (qz * tx - qx * tz);
			c += z + qw * tz + (qx * ty - qy * tx);
		}
		sx = LARGER(sx, -sx); sy = LARGER(sy, -sy); sz = LARGER(sz, -sz); size = LARGER(size, -size);
		F8 most = LARGER(LARGER(sx, sy), sz);
		F8 r = size * most * reach;
		I8 in = (I8){-1, -1, -1, -1, -1, -1, -1, -1};
		for (int k = 0; k < 6; k++) in &= a * w->x[k] + b * w->y[k] + c * w->z[k] + w->w[k] >= -r;
		F8 dx = a - eye[0], dy = b - eye[1], dz = c - eye[2];
		F8 far = dx * dx + dy * dy + dz * dz;
		/* The distance to the ball is enough for the order. It is squared, so the root comes at the end. */
		F8 seen = (F8)((in & (I8)far) | (~in & (I8)ALL(1e30f)));
		low = SMALLER(low, seen);
		int s[8];
		memcpy(s, &in, 32);
		for (unsigned k = 0; k < 8; k++) { to[count] = (unsigned)(i + k); count += s[k] & (i + k < n); }
	}
	float l[8];
	memcpy(l, &low, 32);
	for (int k = 0; k < 8; k++) if (l[k] < *near) *near = l[k];
	return count;
}

/* The records of the places in a list. */
static void IN(lay)(float *to, const Place *p, const unsigned *list, unsigned long n, const Skin *skin, int stream) {
	const F8 one = ALL(1.0f);
	for (unsigned long i = 0; i < n; i += 8) {
		const float *at[8];
		float last[8 * 16] __attribute__((aligned(32)));
		int part = n - i < 8;
		float *out = part ? last : to + i * 16;
		int flow = stream && !part;
		for (int k = 0; k < 8; k++) at[k] = p[list[i + k < n ? i + k : n - 1]].v;
		F8 a = IN(two)(at[0], at[4]), b = IN(two)(at[1], at[5]), c = IN(two)(at[2], at[6]), qx = IN(two)(at[3], at[7]);
		F8 qy = IN(two)(at[0] + 4, at[4] + 4), qz = IN(two)(at[1] + 4, at[5] + 4), qw = IN(two)(at[2] + 4, at[6] + 4), size = IN(two)(at[3] + 4, at[7] + 4);
		F8 sx = IN(two)(at[0] + 8, at[4] + 8), sy = IN(two)(at[1] + 8, at[5] + 8), sz = IN(two)(at[2] + 8, at[6] + 8), tint = IN(two)(at[3] + 8, at[7] + 8);
		IN(across)(&a, &b, &c, &qx);
		IN(across)(&qy, &qz, &qw, &size);
		IN(across)(&sx, &sy, &sz, &tint);
		sx *= size; sy *= size; sz *= size;
		F8 x2 = qx + qx, y2 = qy + qy, z2 = qz + qz;
		F8 xx = qx * x2, yy = qy * y2, zz = qz * z2, xy = qx * y2, xz = qx * z2, yz = qy * z2, wx = qw * x2, wy = qw * y2, wz = qw * z2;
		F8 m0 = (one - yy - zz) * sx, m1 = (xy - wz) * sy, m2 = (xz + wy) * sz, m3 = a;
		F8 m4 = (xy + wz) * sx, m5 = (one - xx - zz) * sy, m6 = (yz - wx) * sz, m7 = b;
		F8 m8 = (xz - wy) * sx, m9 = (yz + wx) * sy, m10 = (one - xx - yy) * sz, m11 = c;
		F8 look, p0, p1, color = tint;
		if (skin->color != 0xFFFFFFFFu) {
			unsigned t[8];
			memcpy(t, &tint, 32);
			for (int k = 0; k < 8; k++) t[k] = tinted(skin->color, t[k]);
			memcpy(&color, t, 32);
		}
		look = (F8)ALLI(skin->look); p0 = (F8)ALLI(skin->part0); p1 = (F8)ALLI(skin->part1);
		IN(across)(&m0, &m1, &m2, &m3);
		IN(across)(&m4, &m5, &m6, &m7);
		IN(across)(&m8, &m9, &m10, &m11);
		IN(across)(&color, &look, &p0, &p1);
		F8 r[4][4] = {{m0, m4, m8, color}, {m1, m5, m9, look}, {m2, m6, m10, p0}, {m3, m7, m11, p1}};
		for (int k = 0; k < 4; k++) {
			IN(give)(out + k * 16, MIX(r[k][0], r[k][1], 0, 1, 2, 3, 8, 9, 10, 11), flow);
			IN(give)(out + k * 16 + 8, MIX(r[k][2], r[k][3], 0, 1, 2, 3, 8, 9, 10, 11), flow);
			IN(give)(out + k * 16 + 64, MIX(r[k][0], r[k][1], 4, 5, 6, 7, 12, 13, 14, 15), flow);
			IN(give)(out + k * 16 + 72, MIX(r[k][2], r[k][3], 4, 5, 6, 7, 12, 13, 14, 15), flow);
		}
		if (part) memcpy(to + i * 16, last, (n - i) * 64);
	}
}

/* Which pictures can be seen, and how far away they are in the direction of the camera. */
static unsigned IN(spots)(const Walls *w, const float *eye, const float *way, const Spot3 *p, unsigned long n, float reach, unsigned *to, float *far) {
	unsigned count = 0;
	F8 x, y, z, d;
	memcpy(&x, w->x, 32); memcpy(&y, w->y, 32); memcpy(&z, w->z, 32); memcpy(&d, w->w, 32);
	for (unsigned long i = 0; i < n; i++) {
		const Spot3 *s = p + i;
		F8 k = x * s->at[0] + y * s->at[1] + z * s->at[2] + d;
		I8 out = k < ALL(-s->size * reach);
		unsigned long q[4];
		memcpy(q, &out, 32);
		to[count] = (unsigned)i;
		far[count] = (s->at[0] - eye[0]) * way[0] + (s->at[1] - eye[1]) * way[1] + (s->at[2] - eye[2]) * way[2];
		count += !(q[0] | q[1] | q[2] | q[3]);
	}
	return count;
}
