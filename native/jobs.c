/* Background worker pool for asset reads, image prep, world generation, and parallel game logic. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <SDL3/SDL.h>
#include <limits.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

extern uint64_t b2d_file(const char *path, size_t n, uint64_t *size);
extern void b2d_file_look(void);

enum {
	JOB_READ_FILE = 1,
	JOB_PREMULTIPLY = 2,
	JOB_HEIGHTMAP = 3,
	JOB_COMPUTE = 4
};

enum {
	STATE_PENDING = 0,
	STATE_RUNNING = 1,
	STATE_DONE = 2,
	STATE_CANCELLED = 3,
	STATE_FAILED = 4
};

#ifdef __wasm__
typedef struct { int value; } JobAtomic;
static inline int job_atomic_get(JobAtomic *a) { return a->value; }
static inline void job_atomic_set(JobAtomic *a, int v) { a->value = v; }
#else
typedef SDL_AtomicInt JobAtomic;
static inline int job_atomic_get(JobAtomic *a) { return SDL_GetAtomicInt(a); }
static inline void job_atomic_set(JobAtomic *a, int v) { SDL_SetAtomicInt(a, v); }
#endif

typedef struct JobItem {
	uint64_t id;
	int kind;
	int state;
	JobAtomic cancelled;
	JobAtomic progress_milli; /* 0..1000 */
	/* Inputs */
	char *path;
	size_t path_len;
	unsigned char *in_bytes;
	size_t in_len;
	int w, h, octaves, compute_kind;
	uint64_t seed;
	float param0, param1;
	/* Outputs */
	unsigned char *out_bytes;
	size_t out_len;
	struct JobItem *q_next;   /* pending queue link */
	struct JobItem *all_next; /* master list link from submission until take/free */
} JobItem;

static inline int job_is_cancelled(JobItem *j) { return job_atomic_get(&j->cancelled) != 0; }
static inline void job_set_progress(JobItem *j, float frac) {
	int m = (int)(frac * 1000.0f);
	if (m < 0) m = 0;
	if (m > 1000) m = 1000;
	job_atomic_set(&j->progress_milli, m);
}

/* Deterministic 2D value noise for background heightmap generation. */
static float hash2(int x, int y, uint64_t seed) {
	uint64_t h = (uint64_t)(uint32_t)x * 374761393ull + (uint64_t)(uint32_t)y * 668265263ull + seed * 1442695040888963407ull;
	h = (h ^ (h >> 13)) * 1274126177ull;
	h ^= (h >> 16);
	return (float)(h & 0xFFFFFFu) / 16777215.0f;
}

static float smooth_noise(float x, float y, uint64_t seed) {
	int xi = (int)floorf(x);
	int yi = (int)floorf(y);
	float fx = x - (float)xi;
	float fy = y - (float)yi;
	float ux = fx * fx * (3.0f - 2.0f * fx);
	float uy = fy * fy * (3.0f - 2.0f * fy);
	float a = hash2(xi, yi, seed);
	float b = hash2(xi + 1, yi, seed);
	float c = hash2(xi, yi + 1, seed);
	float d = hash2(xi + 1, yi + 1, seed);
	float ab = a + (b - a) * ux;
	float cd = c + (d - c) * ux;
	return ab + (cd - ab) * uy;
}

static int run_job_work(JobItem *j) {
	if (job_is_cancelled(j)) return STATE_CANCELLED;
	if (j->kind == JOB_READ_FILE) {
		uint64_t sz = 0;
		uint64_t ptr = b2d_file(j->path, j->path_len, &sz);
		if (job_is_cancelled(j)) {
			if (ptr) SDL_free((void *)(uintptr_t)ptr);
			return STATE_CANCELLED;
		}
		if (!ptr || sz > SIZE_MAX) {
			if (ptr) SDL_free((void *)(uintptr_t)ptr);
			return STATE_FAILED;
		}
		unsigned char *copy = malloc(sz ? (size_t)sz : 1);
		if (!copy) {
			SDL_free((void *)(uintptr_t)ptr);
			return STATE_FAILED;
		}
		if (sz) memcpy(copy, (void *)(uintptr_t)ptr, (size_t)sz);
		SDL_free((void *)(uintptr_t)ptr);
		j->out_bytes = copy;
		j->out_len = (size_t)sz;
		job_set_progress(j, 1.0f);
		return STATE_DONE;
	}
	if (j->kind == JOB_PREMULTIPLY) {
		size_t n = j->in_len;
		unsigned char *out = malloc(n ? n : 1);
		if (!out) return STATE_FAILED;
		size_t pixels = n / 4;
		for (size_t i = 0; i < pixels; i++) {
			if ((i & 4095) == 0) {
				if (job_is_cancelled(j)) { free(out); return STATE_CANCELLED; }
				job_set_progress(j, pixels ? (float)i / (float)pixels : 1.0f);
			}
			unsigned a = j->in_bytes[i * 4 + 3];
			if (a == 255) {
				memcpy(out + i * 4, j->in_bytes + i * 4, 4);
			} else {
				out[i * 4 + 0] = (unsigned char)((j->in_bytes[i * 4 + 0] * a + 127) / 255);
				out[i * 4 + 1] = (unsigned char)((j->in_bytes[i * 4 + 1] * a + 127) / 255);
				out[i * 4 + 2] = (unsigned char)((j->in_bytes[i * 4 + 2] * a + 127) / 255);
				out[i * 4 + 3] = (unsigned char)a;
			}
		}
		j->out_bytes = out;
		j->out_len = pixels * 4;
		job_set_progress(j, 1.0f);
		return STATE_DONE;
	}
	if (j->kind == JOB_HEIGHTMAP) {
		int w = j->w, h = j->h, oct = j->octaves;
		if (w <= 0 || h <= 0) return STATE_FAILED;
		uint64_t count64 = (uint64_t)w * (uint64_t)h;
		if (count64 > SIZE_MAX / sizeof(float) || count64 > 67108864ull) return STATE_FAILED;
		if (oct < 1) oct = 1;
		if (oct > 8) oct = 8;
		float scale = (isfinite(j->param0) && j->param0 > 1e-6f) ? j->param0 : 0.05f;
		size_t count = (size_t)count64;
		float *out = malloc(count * sizeof(float));
		if (!out) return STATE_FAILED;
		for (int y = 0; y < h; y++) {
			if ((y & 15) == 0) {
				if (job_is_cancelled(j)) { free(out); return STATE_CANCELLED; }
				job_set_progress(j, (float)y / (float)h);
			}
			for (int x = 0; x < w; x++) {
				float amp = 1.0f, freq = scale, sum = 0.0f, norm = 0.0f;
				for (int o = 0; o < oct; o++) {
					sum += smooth_noise((float)x * freq, (float)y * freq, j->seed + (uint64_t)o * 97ull) * amp;
					norm += amp;
					amp *= 0.5f;
					freq *= 2.0f;
				}
				out[(size_t)y * (size_t)w + (size_t)x] = norm > 0.0f ? sum / norm : 0.0f;
			}
		}
		j->out_bytes = (unsigned char *)out;
		j->out_len = count * sizeof(float);
		job_set_progress(j, 1.0f);
		return STATE_DONE;
	}
	if (j->kind == JOB_COMPUTE) {
		if (!isfinite(j->param0) || !isfinite(j->param1)) return STATE_FAILED;
		size_t n = j->in_len / sizeof(float);
		const float *in = (const float *)j->in_bytes;
		float *out = malloc((n ? n : 1) * sizeof(float));
		if (!out) return STATE_FAILED;
		if (j->compute_kind == 0) {
			for (size_t i = 0; i < n; i++) {
				if ((i & 4095) == 0 && job_is_cancelled(j)) { free(out); return STATE_CANCELLED; }
				out[i] = in[i] * j->param0 + j->param1;
			}
		} else if (j->compute_kind == 1) {
			int w = (j->param0 >= 1.0f && j->param0 <= (float)INT_MAX) ? (int)j->param0 : 0;
			int h = w > 0 ? (int)(n / (size_t)w) : 0;
			float k = j->param1;
			if (w <= 0 || h <= 0) {
				if (n) memcpy(out, in, n * sizeof(float));
			} else {
				for (int y = 0; y < h; y++) {
					if ((y & 15) == 0 && job_is_cancelled(j)) { free(out); return STATE_CANCELLED; }
					for (int x = 0; x < w; x++) {
						float cur = in[(size_t)y * (size_t)w + (size_t)x];
						float sum = 0.0f;
						int cnt = 0;
						if (x > 0) { sum += in[(size_t)y * (size_t)w + (size_t)(x - 1)]; cnt++; }
						if (x + 1 < w) { sum += in[(size_t)y * (size_t)w + (size_t)(x + 1)]; cnt++; }
						if (y > 0) { sum += in[(size_t)(y - 1) * (size_t)w + (size_t)x]; cnt++; }
						if (y + 1 < h) { sum += in[(size_t)(y + 1) * (size_t)w + (size_t)x]; cnt++; }
						float avg = cnt ? sum / (float)cnt : cur;
						out[(size_t)y * (size_t)w + (size_t)x] = cur + (avg - cur) * k;
					}
				}
				size_t covered = (size_t)w * (size_t)h;
				if (covered < n) memcpy(out + covered, in + covered, (n - covered) * sizeof(float));
			}
		} else {
			int w = (j->param0 >= 1.0f && j->param0 <= (float)INT_MAX) ? (int)j->param0 : 0;
			int h = w > 0 ? (int)(n / (size_t)w) : 0;
			int thresh = (j->param1 >= 1.0f && j->param1 <= 9.0f) ? (int)j->param1 : 4;
			if (w <= 0 || h <= 0) {
				if (n) memcpy(out, in, n * sizeof(float));
			} else {
				for (int y = 0; y < h; y++) {
					if ((y & 15) == 0 && job_is_cancelled(j)) { free(out); return STATE_CANCELLED; }
					for (int x = 0; x < w; x++) {
						int walls = 0;
						for (int dy = -1; dy <= 1; dy++) {
							for (int dx = -1; dx <= 1; dx++) {
								if (dx == 0 && dy == 0) continue;
								int nx = x + dx, ny = y + dy;
								if (nx < 0 || ny < 0 || nx >= w || ny >= h || in[(size_t)ny * (size_t)w + (size_t)nx] > 0.5f) walls++;
							}
						}
						out[(size_t)y * (size_t)w + (size_t)x] = walls >= thresh ? 1.0f : 0.0f;
					}
				}
				size_t covered = (size_t)w * (size_t)h;
				if (covered < n) memcpy(out + covered, in + covered, (n - covered) * sizeof(float));
			}
		}
		j->out_bytes = (unsigned char *)out;
		j->out_len = n * sizeof(float);
		job_set_progress(j, 1.0f);
		return STATE_DONE;
	}
	return STATE_FAILED;
}

static void job_item_free(JobItem *j) {
	if (!j) return;
	free(j->path);
	free(j->in_bytes);
	free(j->out_bytes);
	free(j);
}

#ifdef __wasm__

typedef struct {
	uint64_t next_id;
	JobItem *all;
} JobPool;

uint64_t b2d_jobs_open(int threads) {
	(void)threads;
	JobPool *p = calloc(1, sizeof *p);
	return (uint64_t)(uintptr_t)p;
}
void b2d_jobs_close(uint64_t handle) {
	JobPool *p = (JobPool *)(uintptr_t)handle;
	if (!p) return;
	JobItem *it = p->all;
	while (it) { JobItem *nx = it->all_next; job_item_free(it); it = nx; }
	free(p);
}
int b2d_jobs_workers(uint64_t handle) { return handle ? 1 : 0; }
int b2d_jobs_pending(uint64_t handle) { (void)handle; return 0; }

static uint64_t submit_item(JobPool *p, JobItem *j) {
	if (!p || !j) { job_item_free(j); return 0; }
	j->id = ++p->next_id;
	j->state = run_job_work(j);
	j->all_next = p->all;
	p->all = j;
	return j->id;
}

bool b2d_jobs_cancel(uint64_t handle, uint64_t job_id) {
	JobPool *p = (JobPool *)(uintptr_t)handle;
	if (!p) return false;
	for (JobItem *it = p->all; it; it = it->all_next) {
		if (it->id == job_id) {
			if (it->state == STATE_PENDING || it->state == STATE_RUNNING) {
				job_atomic_set(&it->cancelled, 1);
				it->state = STATE_CANCELLED;
				return true;
			}
			return false;
		}
	}
	return false;
}

int b2d_jobs_status(uint64_t handle, uint64_t job_id, float *progress, uint64_t *out_len) {
	JobPool *p = (JobPool *)(uintptr_t)handle;
	*progress = 0.0f;
	*out_len = 0;
	if (!p) return STATE_FAILED;
	for (JobItem *it = p->all; it; it = it->all_next) {
		if (it->id == job_id) {
			*progress = (float)job_atomic_get(&it->progress_milli) / 1000.0f;
			*out_len = (uint64_t)it->out_len;
			return it->state;
		}
	}
	return STATE_FAILED;
}

uint64_t b2d_jobs_take(uint64_t handle, uint64_t job_id, unsigned char *out, size_t cap) {
	JobPool *p = (JobPool *)(uintptr_t)handle;
	if (!p) return 0;
	JobItem **pp = &p->all;
	while (*pp) {
		JobItem *it = *pp;
		if (it->id == job_id) {
			*pp = it->all_next;
			size_t n = it->out_len < cap ? it->out_len : cap;
			if (n && out && it->out_bytes) memcpy(out, it->out_bytes, n);
			job_item_free(it);
			return (uint64_t)n;
		}
		pp = &it->all_next;
	}
	return 0;
}

#else

typedef struct {
	SDL_Mutex *mu;
	SDL_Condition *cv;
	SDL_Thread **threads;
	int n_threads;
	int stopping;
	int active;
	uint64_t next_id;
	JobItem *q_head;
	JobItem *q_tail;
	/* Master list holding every live job from submit through running and completion until b2d_jobs_take. */
	JobItem *all;
} JobPool;

static int SDLCALL job_worker_main(void *arg) {
	JobPool *p = (JobPool *)arg;
	for (;;) {
		SDL_LockMutex(p->mu);
		while (!p->stopping && !p->q_head) SDL_WaitCondition(p->cv, p->mu);
		if (p->stopping && !p->q_head) {
			SDL_UnlockMutex(p->mu);
			break;
		}
		JobItem *j = p->q_head;
		p->q_head = j->q_next;
		if (!p->q_head) p->q_tail = 0;
		j->q_next = 0;
		if (!job_is_cancelled(j)) j->state = STATE_RUNNING;
		p->active++;
		SDL_UnlockMutex(p->mu);

		int final_state = run_job_work(j);

		SDL_LockMutex(p->mu);
		j->state = final_state;
		p->active--;
		SDL_UnlockMutex(p->mu);
	}
	return 0;
}

uint64_t b2d_jobs_open(int threads) {
	b2d_file_look();
	if (threads <= 0) {
		int cores = SDL_GetNumLogicalCPUCores();
		threads = cores > 2 ? cores - 1 : 2;
		if (threads > 8) threads = 8;
	}
	if (threads > 32) threads = 32;
	JobPool *p = calloc(1, sizeof *p);
	if (!p) return 0;
	p->mu = SDL_CreateMutex();
	p->cv = SDL_CreateCondition();
	p->threads = calloc((size_t)threads, sizeof(SDL_Thread *));
	if (!p->mu || !p->cv || !p->threads) {
		if (p->mu) SDL_DestroyMutex(p->mu);
		if (p->cv) SDL_DestroyCondition(p->cv);
		free(p->threads);
		free(p);
		return 0;
	}
	int spawned = 0;
	for (int i = 0; i < threads; i++) {
		SDL_Thread *t = SDL_CreateThread(job_worker_main, "b2d-job", p);
		if (t) p->threads[spawned++] = t;
	}
	if (spawned == 0) {
		SDL_DestroyCondition(p->cv);
		SDL_DestroyMutex(p->mu);
		free(p->threads);
		free(p);
		return 0;
	}
	p->n_threads = spawned;
	return (uint64_t)(uintptr_t)p;
}

void b2d_jobs_close(uint64_t handle) {
	JobPool *p = (JobPool *)(uintptr_t)handle;
	if (!p) return;
	SDL_LockMutex(p->mu);
	p->stopping = 1;
	for (JobItem *it = p->all; it; it = it->all_next) job_atomic_set(&it->cancelled, 1);
	SDL_BroadcastCondition(p->cv);
	SDL_UnlockMutex(p->mu);
	for (int i = 0; i < p->n_threads; i++) {
		if (p->threads[i]) SDL_WaitThread(p->threads[i], 0);
	}
	JobItem *it = p->all;
	while (it) { JobItem *nx = it->all_next; job_item_free(it); it = nx; }
	SDL_DestroyCondition(p->cv);
	SDL_DestroyMutex(p->mu);
	free(p->threads);
	free(p);
}

int b2d_jobs_workers(uint64_t handle) {
	JobPool *p = (JobPool *)(uintptr_t)handle;
	return p ? p->n_threads : 0;
}

int b2d_jobs_pending(uint64_t handle) {
	JobPool *p = (JobPool *)(uintptr_t)handle;
	if (!p) return 0;
	SDL_LockMutex(p->mu);
	int n = p->active;
	for (JobItem *it = p->q_head; it; it = it->q_next) n++;
	SDL_UnlockMutex(p->mu);
	return n;
}

static uint64_t submit_item(JobPool *p, JobItem *j) {
	if (!p || !j) { job_item_free(j); return 0; }
	SDL_LockMutex(p->mu);
	j->id = ++p->next_id;
	j->state = STATE_PENDING;
	j->q_next = 0;
	j->all_next = p->all;
	p->all = j;
	if (p->q_tail) p->q_tail->q_next = j;
	else p->q_head = j;
	p->q_tail = j;
	uint64_t id = j->id;
	SDL_SignalCondition(p->cv);
	SDL_UnlockMutex(p->mu);
	return id;
}

bool b2d_jobs_cancel(uint64_t handle, uint64_t job_id) {
	JobPool *p = (JobPool *)(uintptr_t)handle;
	if (!p || !job_id) return false;
	bool found = false;
	SDL_LockMutex(p->mu);
	for (JobItem *it = p->all; it; it = it->all_next) {
		if (it->id == job_id) {
			if (it->state == STATE_PENDING || it->state == STATE_RUNNING) {
				job_atomic_set(&it->cancelled, 1);
				if (it->state == STATE_PENDING) it->state = STATE_CANCELLED;
				found = true;
			}
			break;
		}
	}
	SDL_UnlockMutex(p->mu);
	return found;
}

int b2d_jobs_status(uint64_t handle, uint64_t job_id, float *progress, uint64_t *out_len) {
	JobPool *p = (JobPool *)(uintptr_t)handle;
	*progress = 0.0f;
	*out_len = 0;
	if (!p || !job_id) return STATE_FAILED;
	SDL_LockMutex(p->mu);
	for (JobItem *it = p->all; it; it = it->all_next) {
		if (it->id == job_id) {
			int st = it->state;
			*progress = (float)job_atomic_get(&it->progress_milli) / 1000.0f;
			if (st == STATE_DONE) *out_len = (uint64_t)it->out_len;
			SDL_UnlockMutex(p->mu);
			return st;
		}
	}
	SDL_UnlockMutex(p->mu);
	return STATE_FAILED;
}

uint64_t b2d_jobs_take(uint64_t handle, uint64_t job_id, unsigned char *out, size_t cap) {
	JobPool *p = (JobPool *)(uintptr_t)handle;
	if (!p || !job_id) return 0;
	JobItem *found = 0;
	SDL_LockMutex(p->mu);
	JobItem **pp = &p->all;
	while (*pp) {
		if ((*pp)->id == job_id) {
			/* Only unlink jobs that are no longer running or queued. */
			if ((*pp)->state == STATE_DONE || (*pp)->state == STATE_CANCELLED || (*pp)->state == STATE_FAILED) {
				/* Ensure not still in q_head (e.g. pending job cancelled before worker popped it). */
				int in_q = 0;
				for (JobItem *q = p->q_head; q; q = q->q_next) {
					if (q == *pp) { in_q = 1; break; }
				}
				if (!in_q) {
					found = *pp;
					*pp = found->all_next;
				}
			}
			break;
		}
		pp = &(*pp)->all_next;
	}
	SDL_UnlockMutex(p->mu);
	if (!found) return 0;
	size_t n = (found->state == STATE_DONE && found->out_bytes) ? (found->out_len < cap ? found->out_len : cap) : 0;
	if (n && out) memcpy(out, found->out_bytes, n);
	job_item_free(found);
	return (uint64_t)n;
}

#endif

uint64_t b2d_jobs_read_file(uint64_t handle, const char *path, size_t len) {
	JobPool *p = (JobPool *)(uintptr_t)handle;
	if (!p || !path || len == 0) return 0;
	JobItem *j = calloc(1, sizeof *j);
	if (!j) return 0;
	j->kind = JOB_READ_FILE;
	j->path = malloc(len + 1);
	if (!j->path) { free(j); return 0; }
	memcpy(j->path, path, len);
	j->path[len] = 0;
	j->path_len = len;
	return submit_item(p, j);
}

uint64_t b2d_jobs_premultiply(uint64_t handle, const unsigned char *rgba, size_t len) {
	JobPool *p = (JobPool *)(uintptr_t)handle;
	if (!p || !rgba || len == 0) return 0;
	JobItem *j = calloc(1, sizeof *j);
	if (!j) return 0;
	j->kind = JOB_PREMULTIPLY;
	j->in_bytes = malloc(len);
	if (!j->in_bytes) { free(j); return 0; }
	memcpy(j->in_bytes, rgba, len);
	j->in_len = len;
	return submit_item(p, j);
}

uint64_t b2d_jobs_gen_heightmap(uint64_t handle, int w, int h, uint64_t seed, float scale, int octaves) {
	JobPool *p = (JobPool *)(uintptr_t)handle;
	if (!p || w <= 0 || h <= 0) return 0;
	if ((uint64_t)w * (uint64_t)h > SIZE_MAX / sizeof(float) || (uint64_t)w * (uint64_t)h > 67108864ull) return 0;
	JobItem *j = calloc(1, sizeof *j);
	if (!j) return 0;
	j->kind = JOB_HEIGHTMAP;
	j->w = w;
	j->h = h;
	j->seed = seed;
	j->param0 = scale;
	j->octaves = octaves;
	return submit_item(p, j);
}

uint64_t b2d_jobs_compute(uint64_t handle, int compute_kind, const float *in_data, size_t count, float param0, float param1) {
	JobPool *p = (JobPool *)(uintptr_t)handle;
	if (!p || !in_data || count == 0 || count > SIZE_MAX / sizeof(float)) return 0;
	JobItem *j = calloc(1, sizeof *j);
	if (!j) return 0;
	j->kind = JOB_COMPUTE;
	j->compute_kind = compute_kind;
	size_t bytes = count * sizeof(float);
	j->in_bytes = malloc(bytes);
	if (!j->in_bytes) { free(j); return 0; }
	memcpy(j->in_bytes, in_data, bytes);
	j->in_len = bytes;
	j->param0 = param0;
	j->param1 = param1;
	return submit_item(p, j);
}
