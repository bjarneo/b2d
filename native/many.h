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

/* 0: the box is outside of these walls. 1: a part of it is inside. 2: all of it is. */
static unsigned IN(touches)(const Walls *w, const float *c, const float *h) {
	F8 x, y, z, d;
	memcpy(&x, w->x, 32); memcpy(&y, w->y, 32); memcpy(&z, w->z, 32); memcpy(&d, w->w, 32);
	F8 at = x * c[0] + y * c[1] + z * c[2] + d;
	F8 r = LARGER(x, -x) * h[0] + LARGER(y, -y) * h[1] + LARGER(z, -z) * h[2];
#ifdef WIDE
	if (_mm256_movemask_ps((__m256)(at < -r))) return 0;
	return _mm256_movemask_ps((__m256)(at < r)) ? 1 : 2;
#else
	I8 out = at < -r, cut = at < r;
	unsigned long a[4], b[4];
	memcpy(a, &out, 32);
	memcpy(b, &cut, 32);
	if (a[0] | a[1] | a[2] | a[3]) return 0;
	return b[0] | b[1] | b[2] | b[3] ? 1 : 2;
#endif
}

static inline unsigned IN(seen_by)(const Walls *w, const float *r, const float *c, const float *h) {
	F8 x, y, z, d;
	memcpy(&x, w->x, 32); memcpy(&y, w->y, 32); memcpy(&z, w->z, 32); memcpy(&d, w->w, 32);
	F8 a = (x * r[0] + y * r[4] + z * r[8]) * h[0], b = (x * r[1] + y * r[5] + z * r[9]) * h[1], k = (x * r[2] + y * r[6] + z * r[10]) * h[2];
	F8 dist = x * c[0] + y * c[1] + z * c[2] + d;
	F8 rad = LARGER(a, -a) + LARGER(b, -b) + LARGER(k, -k);
#ifdef WIDE
	return !_mm256_movemask_ps((__m256)(dist < -rad));
#else
	I8 out = dist < -rad;
	unsigned long q[4];
	memcpy(q, &out, 32);
	return !(q[0] | q[1] | q[2] | q[3]);
#endif
}

static inline unsigned IN(judge)(const View *v, const float *box, Put *o, float reach_hint) {
	const float *r = o->row, *m = box, *h = box + 3;
	float c[3], ax, ay, az;
	if (m[0] == 0.0f && m[1] == 0.0f && m[2] == 0.0f) {
		c[0] = r[3]; c[1] = r[7]; c[2] = r[11];
	} else {
		for (int i = 0; i < 3; i++) c[i] = r[i * 4] * m[0] + r[i * 4 + 1] * m[1] + r[i * 4 + 2] * m[2] + r[i * 4 + 3];
	}
	unsigned seen = IN(seen_by)(&v->picture, r, c, h);
	if (seen && __builtin_expect(b2d_hides, 0)) {
		float wide[3];
		for (int i = 0; i < 3; i++) wide[i] = fabsf(r[i * 4]) * h[0] + fabsf(r[i * 4 + 1]) * h[1] + fabsf(r[i * 4 + 2]) * h[2];
		if (b2d_hidden(c, wide)) seen = 0;
	}
	for (unsigned k = 0; k < v->maps; k++) seen |= IN(seen_by)(&v->map[k], r, c, h) << (k + 1);
	if (!seen) return 0;
	ax = c[0] - v->eye[0]; ay = c[1] - v->eye[1]; az = c[2] - v->eye[2];
	o->far = sqrtf(ax * ax + ay * ay + az * az);
	if (reach_hint >= 0.0f) {
		o->reach = reach_hint;
	} else {
		ax = 0;
		for (int i = 0; i < 3; i++) ax += (r[i] * r[i] + r[i + 4] * r[i + 4] + r[i + 8] * r[i + 8]) * h[i] * h[i];
		o->reach = sqrtf(ax);
	}
	return seen;
}

static unsigned IN(put3)(const View *v, const Place *p, const float *box, const Skin *s, Put *o) {
	const float *q = p->v + 3, *t = p->v + 8;
	float x2 = q[0] + q[0], y2 = q[1] + q[1], z2 = q[2] + q[2];
	float xx = q[0] * x2, yy = q[1] * y2, zz = q[2] * z2, xy = q[0] * y2, xz = q[0] * z2, yz = q[1] * z2, wx_ = q[3] * x2, wy_ = q[3] * y2, wz_ = q[3] * z2;
	float sx = p->v[7] * t[0], sy = p->v[7] * t[1], sz = p->v[7] * t[2];
	float *r = o->row;
	unsigned tint;
	r[0] = (1.0f - yy - zz) * sx; r[1] = (xy - wz_) * sy; r[2] = (xz + wy_) * sz; r[3] = p->v[0];
	r[4] = (xy + wz_) * sx; r[5] = (1.0f - xx - zz) * sy; r[6] = (yz - wx_) * sz; r[7] = p->v[1];
	r[8] = (xz - wy_) * sx; r[9] = (yz + wx_) * sy; r[10] = (1.0f - xx - yy) * sz; r[11] = p->v[2];
	memcpy(&tint, p->v + 11, 4);
	o->skin = *s;
	o->skin.color = tinted(s->color, tint);
	float hx = sx * box[3], hy = sy * box[4], hz = sz * box[5];
	return IN(judge)(v, box, o, sqrtf(hx * hx + hy * hy + hz * hz));
}

static unsigned IN(put3_matrix)(const View *v, const float *m, unsigned tint, const float *box, const Skin *s, Put *o) {
	for (int i = 0; i < 3; i++) for (int k = 0; k < 4; k++) o->row[i * 4 + k] = m[k * 4 + i];
	o->skin = *s;
	o->skin.color = tinted(s->color, tint);
	return IN(judge)(v, box, o, -1.0f);
}

/* Which places can be seen, as a list of their numbers: a ball around the thing against each wall. Returns how many. `near` gets the least distance. */
static unsigned IN(sift)(const Walls *w, const float *eye, const Place *p, unsigned long from, unsigned long n, const float *box, unsigned *to, float *near) {
	const float reach = sqrtf(box[3] * box[3] + box[4] * box[4] + box[5] * box[5]);
	const int off = box[0] != 0 || box[1] != 0 || box[2] != 0;
	const F8 wx0 = ALL(w->x[0]), wy0 = ALL(w->y[0]), wz0 = ALL(w->z[0]), ww0 = ALL(w->w[0]);
	const F8 wx1 = ALL(w->x[1]), wy1 = ALL(w->y[1]), wz1 = ALL(w->z[1]), ww1 = ALL(w->w[1]);
	const F8 wx2 = ALL(w->x[2]), wy2 = ALL(w->y[2]), wz2 = ALL(w->z[2]), ww2 = ALL(w->w[2]);
	const F8 wx3 = ALL(w->x[3]), wy3 = ALL(w->y[3]), wz3 = ALL(w->z[3]), ww3 = ALL(w->w[3]);
	const F8 wx4 = ALL(w->x[4]), wy4 = ALL(w->y[4]), wz4 = ALL(w->z[4]), ww4 = ALL(w->w[4]);
	const F8 wx5 = ALL(w->x[5]), wy5 = ALL(w->y[5]), wz5 = ALL(w->z[5]), ww5 = ALL(w->w[5]);
	const F8 ex = ALL(eye[0]), ey = ALL(eye[1]), ez = ALL(eye[2]);
	const F8 vreach = ALL(reach);
	F8 low = ALL(*near);
	unsigned count = 0;
#ifdef WIDE
	const __m256i ramp = _mm256_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7);
#endif
	for (unsigned long i = from; i < n; i += 8) {
		const float *at[8];
		int full = i + 8 <= n;
		for (int k = 0; k < 8; k++) at[k] = p[full || i + k < n ? i + k : n - 1].v;
		F8 a = IN(two)(at[0], at[4]), b = IN(two)(at[1], at[5]), c = IN(two)(at[2], at[6]), qx = IN(two)(at[3], at[7]);
		F8 sx = IN(two)(at[0] + 8, at[4] + 8), sy = IN(two)(at[1] + 8, at[5] + 8), sz = IN(two)(at[2] + 8, at[6] + 8), tint = IN(two)(at[3] + 8, at[7] + 8);
		IN(across)(&a, &b, &c, &qx);
		IN(across)(&sx, &sy, &sz, &tint);
		F8 size;
		if (off) {
			F8 qy = IN(two)(at[0] + 4, at[4] + 4), qz = IN(two)(at[1] + 4, at[5] + 4), qw = IN(two)(at[2] + 4, at[6] + 4);
			size = IN(two)(at[3] + 4, at[7] + 4);
			IN(across)(&qy, &qz, &qw, &size);
			F8 x = size * sx * box[0], y = size * sy * box[1], z = size * sz * box[2];
			F8 tx = 2 * (qy * z - qz * y), ty = 2 * (qz * x - qx * z), tz = 2 * (qx * y - qy * x);
			a += x + qw * tx + (qy * tz - qz * ty);
			b += y + qw * ty + (qz * tx - qx * tz);
			c += z + qw * tz + (qx * ty - qy * tx);
		} else {
			size = (F8){ at[0][7], at[1][7], at[2][7], at[3][7], at[4][7], at[5][7], at[6][7], at[7][7] };
		}
		sx = LARGER(sx, -sx); sy = LARGER(sy, -sy); sz = LARGER(sz, -sz); size = LARGER(size, -size);
		F8 nr = -(size * LARGER(LARGER(sx, sy), sz) * vreach);
		I8 in = (a * wx0 + b * wy0 + c * wz0 + ww0 >= nr) & (a * wx1 + b * wy1 + c * wz1 + ww1 >= nr);
		in &= (a * wx2 + b * wy2 + c * wz2 + ww2 >= nr) & (a * wx3 + b * wy3 + c * wz3 + ww3 >= nr);
		in &= (a * wx4 + b * wy4 + c * wz4 + ww4 >= nr) & (a * wx5 + b * wy5 + c * wz5 + ww5 >= nr);
		F8 dx = a - ex, dy = b - ey, dz = c - ez;
		F8 far = dx * dx + dy * dy + dz * dz;
		low = SMALLER(low, PICK(in, far, ALL(1e30f)));
#ifdef WIDE
		/* Branchless 8-wide compaction via 256-entry LUT + vpermd: 2 instructions regardless of visibility pattern. */
		int mask = _mm256_movemask_ps((__m256)in);
		if (!full) mask &= (1 << (n - i)) - 1;
		__m256i perm = _mm256_load_si256((const __m256i *)compress_lut[mask]);
		__m256i idx = _mm256_add_epi32(_mm256_set1_epi32((int)i), perm);
		_mm256_storeu_si256((__m256i *)(to + count), idx);
		count += (unsigned)__builtin_popcount((unsigned)mask);
		(void)ramp;
#else
		int s[8];
		memcpy(s, &in, 32);
		for (unsigned k = 0; k < 8; k++) { to[count] = (unsigned)(i + k); count += s[k] & (i + k < n); }
#endif
	}
	float l[8];
	memcpy(l, &low, 32);
	for (int k = 0; k < 8; k++) if (l[k] < *near) *near = l[k];
	return count;
}

/* The records of the places in a list. */
static void IN(lay)(float *to, const Place *p, const unsigned *list, unsigned long n, const Skin *skin, int stream) {
	const F8 one = ALL(1.0f);
	const int has_tint = skin->color != 0xFFFFFFFFu;
	const F8 look_v = (F8)ALLI(skin->look), p0_v = (F8)ALLI(skin->part0), p1_v = (F8)ALLI(skin->part1);
#ifdef WIDE
	const __m256i zero_i = _mm256_setzero_si256();
	const __m256i c128 = _mm256_set1_epi16(128);
	const __m256i skin_lo = _mm256_unpacklo_epi8(_mm256_set1_epi32((int)skin->color), zero_i);
#endif
	for (unsigned long i = 0; i < n; i += 8) {
		const float *at[8];
		float last[8 * 16] __attribute__((aligned(32)));
		int part = n - i < 8;
		float *out = part ? last : to + i * 16;
		int flow = stream && !part;
		for (int k = 0; k < 8; k++) at[k] = p[list[i + k < n ? i + k : n - 1]].v;
		if (i + 24 <= n) {
			__builtin_prefetch(p[list[i + 16]].v, 0, 1);
			__builtin_prefetch(p[list[i + 18]].v, 0, 1);
			__builtin_prefetch(p[list[i + 20]].v, 0, 1);
			__builtin_prefetch(p[list[i + 22]].v, 0, 1);
		}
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
		F8 color = tint, look = look_v, p0 = p0_v, p1 = p1_v;
		if (has_tint) {
#ifdef WIDE
			__m256i tv = _mm256_castps_si256((__m256)tint);
			__m256i lo = _mm256_add_epi16(_mm256_mullo_epi16(_mm256_unpacklo_epi8(tv, zero_i), skin_lo), c128);
			__m256i hi = _mm256_add_epi16(_mm256_mullo_epi16(_mm256_unpackhi_epi8(tv, zero_i), skin_lo), c128);
			lo = _mm256_srli_epi16(_mm256_add_epi16(lo, _mm256_srli_epi16(lo, 8)), 8);
			hi = _mm256_srli_epi16(_mm256_add_epi16(hi, _mm256_srli_epi16(hi, 8)), 8);
			color = (F8)_mm256_castsi256_ps(_mm256_packus_epi16(lo, hi));
#else
			unsigned t[8];
			memcpy(t, &tint, 32);
			for (int k = 0; k < 8; k++) t[k] = tinted(skin->color, t[k]);
			memcpy(&color, t, 32);
#endif
		}
		IN(across)(&m0, &m1, &m2, &m3);
		IN(across)(&m4, &m5, &m6, &m7);
		IN(across)(&m8, &m9, &m10, &m11);
		IN(across)(&color, &look, &p0, &p1);
		F8 r[4][4] = {{m0, m4, m8, color}, {m1, m5, m9, look}, {m2, m6, m10, p0}, {m3, m7, m11, p1}};
		for (int k = 0; k < 4; k++) {
			IN(give)(out + k * 16, MIX(r[k][0], r[k][1], 0, 1, 2, 3, 8, 9, 10, 11), flow);
			IN(give)(out + k * 16 + 8, MIX(r[k][2], r[k][3], 0, 1, 2, 3, 8, 9, 10, 11), flow);
		}
		for (int k = 0; k < 4; k++) {
			IN(give)(out + k * 16 + 64, MIX(r[k][0], r[k][1], 4, 5, 6, 7, 12, 13, 14, 15), flow);
			IN(give)(out + k * 16 + 72, MIX(r[k][2], r[k][3], 4, 5, 6, 7, 12, 13, 14, 15), flow);
		}
		if (part) memcpy(to + i * 16, last, (n - i) * 64);
	}
}

/* Stream records in the order of a list: 2 AVX2 streaming stores per 64-byte record. */
static void IN(copy_records)(float *out, const float *from, const unsigned *order, unsigned long n) {
	for (unsigned long i = 0; i < n; i++, out += 16) {
		const float *r = from + order[i] * 16ul;
#ifdef WIDE
		_mm256_stream_ps(out, _mm256_loadu_ps(r));
		_mm256_stream_ps(out + 8, _mm256_loadu_ps(r + 8));
#elif defined(__x86_64__)
		for (int k = 0; k < 16; k += 4) _mm_stream_ps(out + k, _mm_loadu_ps(r + k));
#else
		memcpy(out, r, 64);
#endif
	}
}

/* Which pictures that look at the camera can be seen, and how far away they are, 8 at a time. Also computes min and max distance. */
static unsigned IN(spots)(const Walls *w, const float *eye, const float *way, const Spot3 *p, unsigned long n, float reach, unsigned *to, float *far, float *low_out, float *high_out) {
	unsigned count = 0;
	const F8 wx0 = ALL(w->x[0]), wy0 = ALL(w->y[0]), wz0 = ALL(w->z[0]), ww0 = ALL(w->w[0]);
	const F8 wx1 = ALL(w->x[1]), wy1 = ALL(w->y[1]), wz1 = ALL(w->z[1]), ww1 = ALL(w->w[1]);
	const F8 wx2 = ALL(w->x[2]), wy2 = ALL(w->y[2]), wz2 = ALL(w->z[2]), ww2 = ALL(w->w[2]);
	const F8 wx3 = ALL(w->x[3]), wy3 = ALL(w->y[3]), wz3 = ALL(w->z[3]), ww3 = ALL(w->w[3]);
	const F8 wx4 = ALL(w->x[4]), wy4 = ALL(w->y[4]), wz4 = ALL(w->z[4]), ww4 = ALL(w->w[4]);
	const F8 wx5 = ALL(w->x[5]), wy5 = ALL(w->y[5]), wz5 = ALL(w->z[5]), ww5 = ALL(w->w[5]);
	const F8 ex = ALL(eye[0]), ey = ALL(eye[1]), ez = ALL(eye[2]);
	const F8 vx = ALL(way[0]), vy = ALL(way[1]), vz = ALL(way[2]);
	const F8 nreach = ALL(-reach);
#ifdef WIDE
	F8 vmin = ALL(1e30f), vmax = ALL(-1e30f);
#endif
	for (unsigned long i = 0; i < n; i += 8) {
		int full = i + 8 <= n;
		const float *at[8];
		for (int k = 0; k < 8; k++) at[k] = p[full || i + k < n ? i + k : n - 1].at;
		F8 a = IN(two)(at[0], at[4]), b = IN(two)(at[1], at[5]), c = IN(two)(at[2], at[6]), sz = IN(two)(at[3], at[7]);
		IN(across)(&a, &b, &c, &sz);
		F8 nr = sz * nreach;
		I8 in = (a * wx0 + b * wy0 + c * wz0 + ww0 >= nr) & (a * wx1 + b * wy1 + c * wz1 + ww1 >= nr);
		in &= (a * wx2 + b * wy2 + c * wz2 + ww2 >= nr) & (a * wx3 + b * wy3 + c * wz3 + ww3 >= nr);
		in &= (a * wx4 + b * wy4 + c * wz4 + ww4 >= nr) & (a * wx5 + b * wy5 + c * wz5 + ww5 >= nr);
		F8 d = (a - ex) * vx + (b - ey) * vy + (c - ez) * vz;
#ifdef WIDE
		int mask = _mm256_movemask_ps((__m256)in);
		if (!full) {
			int keep = (1 << (n - i)) - 1;
			mask &= keep;
			in &= (I8)_mm256_load_si256((const __m256i *)tail_keep[n - i]);
		}
		vmin = SMALLER(vmin, PICK(in, d, ALL(1e30f)));
		vmax = LARGER(vmax, PICK(in, d, ALL(-1e30f)));
		__m256i perm = _mm256_load_si256((const __m256i *)compress_lut[mask]);
		_mm256_storeu_si256((__m256i *)(to + count), _mm256_add_epi32(_mm256_set1_epi32((int)i), perm));
		_mm256_storeu_ps(far + count, _mm256_permutevar8x32_ps((__m256)d, perm));
		count += (unsigned)__builtin_popcount((unsigned)mask);
#else
		float df[8];
		int s[8];
		memcpy(df, &d, 32);
		memcpy(s, &in, 32);
		for (unsigned k = 0; k < 8 && i + k < n; k++) if (s[k]) {
			to[count] = (unsigned)(i + k);
			far[count] = df[k];
			if (df[k] < *low_out) *low_out = df[k];
			if (df[k] > *high_out) *high_out = df[k];
			count++;
		}
#endif
	}
#ifdef WIDE
	if (count) {
		float lo[8], hi[8];
		_mm256_storeu_ps(lo, (__m256)vmin);
		_mm256_storeu_ps(hi, (__m256)vmax);
		for (int k = 0; k < 8; k++) {
			if (lo[k] < *low_out) *low_out = lo[k];
			if (hi[k] > *high_out) *high_out = hi[k];
		}
	}
#endif
	return count;
}
