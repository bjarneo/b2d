/* WebAssembly platform shim for b2d: exact wasm32 ABI matching src/host.blood (`size_t` = slice len, `uint64_t`/`int64_t` = u64/i64). */
#include <SDL3/SDL.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned int GLenum;
extern void glBufferSubData(GLenum, int64_t, int64_t, const void *);
extern void glBindVertexBuffer(GLenum, GLenum, int64_t, int);
extern void glDrawArraysInstanced(GLenum, int, int, int);
extern void glBufferData(GLenum, int64_t, const void *, GLenum);
extern void glBindTexture(GLenum, unsigned);
extern void glActiveTexture(GLenum);
extern void glTexSubImage2D(GLenum, int, int, int, int, int, GLenum, GLenum, const void *);
extern void glGetIntegerv(GLenum, int *);
extern const unsigned char *glGetString(GLenum);

extern uint64_t SDL_GL_CreateContext(uint64_t window);
uint64_t b2d_context(uint64_t window) { return SDL_GL_CreateContext(window); }
uint64_t b2d_restore_context(uint64_t window, uint64_t old_context) { (void)window; return old_context ? old_context : 1; }
void b2d_mic_set_permission(int mode) { (void)mode; }

void b2d_sorry(const char *why, size_t n) { (void)why; (void)n; }

/* JS bridge imports (in tools/web/b2d.js). */
extern uint64_t js_face(const unsigned char *data, size_t n);
extern void js_face_done(uint64_t at);
extern void js_face_info(uint64_t at, float *ascent, float *line, int *kerned);
extern int js_letter(uint64_t at, unsigned pixels, unsigned code, unsigned sub, void *to, unsigned char *out, size_t cap);
extern float js_kern(uint64_t at, unsigned a, unsigned b);
extern uint64_t js_file(const char *path, size_t n, uint64_t *size);
extern int js_save(const char *path, size_t n, const char *data, size_t size);
extern int js_remove(const char *path, size_t n);
extern uint64_t js_list(const char *dir, size_t n, char *to, size_t cap);
extern int js_decode_audio(const unsigned char *data, size_t n, int *rate, int *channels, short **out_pcm, size_t *out_len);
extern double js_now_ms(void);
static double web_gpu_start[16];
static float web_gpu_ms[16];
void b2d_gpu_pass_begin(int slot) { if (slot >= 0 && slot < 16) web_gpu_start[slot] = js_now_ms(); }
void b2d_gpu_pass_end(int slot) { if (slot >= 0 && slot < 16) web_gpu_ms[slot] = (float)(js_now_ms() - web_gpu_start[slot]); }
float b2d_gpu_pass_ms(int slot) { return (slot >= 0 && slot < 16) ? web_gpu_ms[slot] : 0.0f; }
void b2d_mem_stats(uint64_t *rss_bytes, uint64_t *heap_bytes, uint64_t *os_allocs) {
	uint64_t linear = (uint64_t)__builtin_wasm_memory_size(0) * 65536ull;
	*rss_bytes = linear;
	*heap_bytes = linear;
	*os_allocs = 0;
}
extern uint64_t js_random_u64(void);
extern uint64_t js_net_open(unsigned port);
extern void js_net_close(uint64_t net);
extern int js_net_resolve(uint64_t net, const char *text, size_t len, unsigned *ip, unsigned *port);
extern void js_net_send(uint64_t net, unsigned ip, unsigned port, const unsigned char *data, size_t len);
extern int js_net_recv(uint64_t net, unsigned *ip, unsigned *port, unsigned char *to, size_t cap);
extern unsigned js_bound_buf(GLenum target);

extern const unsigned char b2d_vera[];
extern const unsigned long b2d_vera_size;

/* --- Memory streaming & WebGL2 buffer mapping emulation --- */
void b2d_stream(uint64_t to, const void *from, uint64_t n) { memcpy((void *)(uintptr_t)to, from, (size_t)n); }
void b2d_spots(uint64_t to, const void *from, uint64_t at, uint64_t n) { memcpy((void *)(uintptr_t)to, (const char *)from + (size_t)at * 24, (size_t)n * 24); }
void b2d_give(unsigned kind, uint64_t to, const void *from, uint64_t at, uint64_t n) {
	glBufferSubData(kind, (int64_t)(to * 24), (int64_t)(n * 24), (const char *)from + (size_t)at * 24);
}
uint64_t b2d_room(uint64_t n) { return (uint64_t)(uintptr_t)malloc((size_t)n + 64); }
void b2d_room_done(uint64_t at) { free((void *)(uintptr_t)at); }
void b2d_copy(uint64_t to, const void *from, uint64_t n) { memcpy((void *)(uintptr_t)to, from, (size_t)n); }
void b2d_send(uint64_t room, uint64_t at, uint64_t n) {
	glBufferSubData(0x8892, (int64_t)at, (int64_t)n, (const char *)(uintptr_t)room + (size_t)at);
}

/* Emulate glMapBufferRange / glFlushMappedBufferRange / glUnmapBuffer per GL buffer ID (multiple 3D staging buffers are mapped concurrently!). */
#define MAP_SLOTS 64
typedef struct { unsigned id; char *buf; size_t cap; int64_t offset; int64_t len; int active; int flushed; } MapSlot;
static MapSlot map_slots[MAP_SLOTS];
static MapSlot *map_slot_for(unsigned id, int create) {
	MapSlot *free_s = 0;
	for (int i = 0; i < MAP_SLOTS; i++) {
		if (map_slots[i].id == id && id != 0) return &map_slots[i];
		if (!free_s && map_slots[i].id == 0) free_s = &map_slots[i];
	}
	if (!create || !id) return 0;
	if (!free_s) {
		for (int i = 0; i < MAP_SLOTS; i++) if (!map_slots[i].active) { free_s = &map_slots[i]; break; }
	}
	if (free_s) free_s->id = id;
	return free_s;
}
void *glMapBufferRange(GLenum target, int64_t offset, int64_t length, unsigned access) {
	(void)access;
	if (length <= 0) return 0;
	unsigned bid = js_bound_buf(target);
	MapSlot *s = map_slot_for(bid, 1);
	if (!s) return 0;
	if ((size_t)length > s->cap) {
		char *nb = realloc(s->buf, (size_t)length);
		if (!nb) return 0;
		s->buf = nb;
		s->cap = (size_t)length;
	}
	s->offset = offset;
	s->len = length;
	s->active = 1;
	s->flushed = 0;
	return s->buf;
}
void glFlushMappedBufferRange(GLenum target, int64_t offset, int64_t length) {
	if (length <= 0) return;
	MapSlot *s = map_slot_for(js_bound_buf(target), 0);
	if (!s || !s->active) return;
	glBufferSubData(target, s->offset + offset, length, s->buf + (size_t)offset);
	s->flushed = 1;
}
unsigned char glUnmapBuffer(GLenum target) {
	MapSlot *s = map_slot_for(js_bound_buf(target), 0);
	if (s && s->active) {
		if (!s->flushed && s->len > 0) glBufferSubData(target, s->offset, s->len, s->buf);
		s->active = 0;
	}
	return 1;
}
uint64_t b2d_map_range(GLenum target, uint64_t offset, uint64_t length, unsigned access) {
	return (uint64_t)(uintptr_t)glMapBufferRange(target, (int64_t)offset, (int64_t)length, access);
}
void glBufferStorage(GLenum kind, int64_t n, const void *data, GLenum flags) {
	(void)flags;
	glBufferData(kind, n, data, 0x88E0);
}

/* Always select the OpenGL ES 3.1 / WebGL2 rendering path on the web. */
int b2d_want_gl(void) { return 31; }

void b2d_light(unsigned full, const char *v, size_t nv, const char *p, size_t np, int sharp) {
	(void)full; (void)v; (void)nv; (void)p; (void)np; (void)sharp;
}
void b2d_light_done(unsigned full) { (void)full; }
void b2d_light_view(float x, float y, float z, float w) { (void)x; (void)y; (void)z; (void)w; }
void b2d_light_value(unsigned full, int i, float x, float y, float z, float w) { (void)full; (void)i; (void)x; (void)y; (void)z; (void)w; }
void b2d_forget(void) {
	for (int i = 0; i < MAP_SLOTS; i++) {
		map_slots[i].id = 0;
		map_slots[i].active = 0;
		map_slots[i].flushed = 0;
	}
}
void b2d_crates_frame(void) {}
void b2d_put_all(void) {}
void b2d_put(unsigned tex, int x, int y, int w, int h, int bytes, const unsigned char *p) {
	int prev_unit = 0;
	glGetIntegerv(0x84E0, &prev_unit);
	glActiveTexture(0x84C0 + 16);
	glBindTexture(0x0DE1, tex);
	glTexSubImage2D(0x0DE1, 0, x, y, w, h, bytes == 1 ? 0x1903 : 0x1908, 0x1401, p);
	glActiveTexture((GLenum)prev_unit);
}
void b2d_draw_es(unsigned full, unsigned buffer, uint64_t ring, uint64_t first, uint64_t n, unsigned blend) {
	(void)full; (void)blend;
	if (!n) return;
	b2d_send(ring, first * 40, (n + 1) * 40);
	glBindVertexBuffer(0, buffer, (int64_t)(first * 40), 40);
	glDrawArraysInstanced(5, 0, 4, (int)n);
}

/* --- Shader compilation helpers --- */
extern GLenum glCreateShader(GLenum);
extern void glShaderSource(GLenum, int, const char *const *, const int *);
extern void glCompileShader(GLenum);
extern void glGetShaderiv(GLenum, GLenum, int *);
extern void glGetShaderInfoLog(GLenum, int, int *, char *);
extern void glDeleteShader(GLenum);
extern void glLinkProgram(GLenum);
extern void glGetProgramiv(GLenum, GLenum, int *);
extern void glGetProgramInfoLog(GLenum, int, int *, char *);

unsigned b2d_shader(GLenum kind, const char *src, size_t n, char *log, size_t cap, int *len) {
	GLenum s = glCreateShader(kind);
	int size = (int)n, ok = 0;
	glShaderSource(s, 1, &src, &size);
	glCompileShader(s);
	glGetShaderiv(s, 0x8B81, &ok);
	*len = 0;
	if (ok) return s;
	glGetShaderInfoLog(s, (int)cap, len, log);
	glDeleteShader(s);
	return 0;
}
int b2d_link(GLenum p, char *log, size_t cap, int *len) {
	int ok = 0;
	glLinkProgram(p);
	glGetProgramiv(p, 0x8B82, &ok);
	*len = 0;
	if (!ok) glGetProgramInfoLog(p, (int)cap, len, log);
	return ok;
}

static uint64_t give(const char *s, char *to, size_t cap) {
	size_t n = s ? strlen(s) : 0;
	if (n > cap) n = cap;
	memcpy(to, s ? s : "", n);
	return (uint64_t)n;
}
uint64_t b2d_sdl_error(char *to, size_t cap) { return give("web error", to, cap); }
uint64_t b2d_gl_name(GLenum what, char *to, size_t cap) { return give((const char *)glGetString(what), to, cap); }

/* --- Fonts --- */
uint64_t b2d_face(const unsigned char *data, size_t n) {
	if (!n) { data = b2d_vera; n = (size_t)b2d_vera_size; }
	return js_face(data, n);
}
void b2d_face_done(uint64_t at) { if (at) js_face_done(at); }
void b2d_face_info(uint64_t at, float *ascent, float *line, int *kerned) { js_face_info(at, ascent, line, kerned); }
int b2d_letter(uint64_t at, unsigned pixels, unsigned code, unsigned sub, void *to, unsigned char *out, size_t cap) {
	return js_letter(at, pixels, code, sub, to, out, cap);
}
float b2d_kern(uint64_t at, unsigned a, unsigned b) { return js_kern(at, a, b); }

/* --- Files & Saves --- */
void b2d_file_look(void) {}
int b2d_pack(void) { return 0; }
uint64_t b2d_file(const char *path, size_t n, uint64_t *size) { return js_file(path, n, size); }
void b2d_file_take(uint64_t file, char *to, size_t n) {
	if (file && n) memcpy(to, (void *)(uintptr_t)file, n);
	if (file) free((void *)(uintptr_t)file);
}
int b2d_file_save(const char *path, size_t n, const char *data, size_t size) { return js_save(path, n, data, size); }
int b2d_file_swap(const char *path, size_t n, const char *data, size_t size) { return js_save(path, n, data, size); }
int b2d_file_remove(const char *path, size_t n) { return js_remove(path, n); }
uint64_t b2d_file_list(const char *dir, size_t n, char *to, size_t cap) { return js_list(dir, n, to, cap); }
uint64_t b2d_folder(const char *game, size_t n, char *to, size_t cap) {
	size_t out = 0;
	if (out + 5 + n < cap) {
		memcpy(to, "b2d:", 4); out += 4;
		memcpy(to + out, game, n); out += n;
		to[out++] = ':';
	}
	return (uint64_t)out;
}

/* --- Audio decoding & pan/filter --- */
typedef struct { short *pcm; size_t total, at; int rate, channels; } WebSong;
static unsigned u16le(const unsigned char *p) { return (unsigned)p[0] | ((unsigned)p[1] << 8); }
static unsigned u32le(const unsigned char *p) { return (unsigned)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24); }

static WebSong *parse_wav(const unsigned char *data, size_t n) {
	if (n < 44 || memcmp(data, "RIFF", 4) || memcmp(data + 8, "WAVE", 4)) return 0;
	int fmt = 0, ch = 0, rate = 0, bits = 0;
	const unsigned char *pcm = 0;
	size_t pcm_bytes = 0, pos = 12;
	while (pos + 8 <= n) {
		unsigned sz = u32le(data + pos + 4);
		if (sz > n - pos - 8) break;
		if (!memcmp(data + pos, "fmt ", 4) && sz >= 16) {
			fmt = (int)u16le(data + pos + 8);
			ch = (int)u16le(data + pos + 10);
			rate = (int)u32le(data + pos + 12);
			bits = (int)u16le(data + pos + 22);
		} else if (!memcmp(data + pos, "data", 4)) {
			pcm = data + pos + 8;
			pcm_bytes = sz;
		}
		size_t step = 8 + (size_t)sz + (size_t)(sz & 1);
		if (step < 8 || step > n - pos) break;
		pos += step;
	}
	if (!pcm || (ch != 1 && ch != 2) || rate <= 0 || pcm_bytes > (256u * 1024u * 1024u)) return 0;
	WebSong *s = calloc(1, sizeof *s);
	if (!s) return 0;
	s->rate = rate; s->channels = ch;
	if (fmt == 1 && bits == 16) {
		s->total = pcm_bytes / 2;
		s->pcm = malloc(s->total * 2 + 2);
		if (s->pcm) memcpy(s->pcm, pcm, s->total * 2);
	} else if (fmt == 1 && bits == 8) {
		s->total = pcm_bytes;
		s->pcm = malloc(s->total * 2 + 2);
		if (s->pcm) for (size_t i = 0; i < s->total; i++) s->pcm[i] = (short)(((int)pcm[i] - 128) << 8);
	} else if (fmt == 3 && bits == 32) {
		s->total = pcm_bytes / 4;
		s->pcm = malloc(s->total * 2 + 2);
		if (s->pcm) for (size_t i = 0; i < s->total; i++) {
			float f; memcpy(&f, pcm + i * 4, 4);
			int v = (int)(f * 32767.0f);
			s->pcm[i] = (short)(v < -32768 ? -32768 : v > 32767 ? 32767 : v);
		}
	}
	if (!s->pcm) { free(s); return 0; }
	return s;
}

uint64_t b2d_song(const unsigned char *data, size_t n, int *rate, int *channels) {
	WebSong *s = parse_wav(data, n);
	if (!s) {
		short *pcm = 0; size_t len = 0; int r = 0, c = 0;
		if (js_decode_audio(data, n, &r, &c, &pcm, &len) && pcm && len) {
			s = calloc(1, sizeof *s);
			if (s) { s->pcm = pcm; s->total = len; s->rate = r; s->channels = c; }
			else free(pcm);
		}
	}
	if (!s) return 0;
	*rate = s->rate; *channels = s->channels;
	return (uint64_t)(uintptr_t)s;
}
uint64_t b2d_song_more(uint64_t at, short *to, size_t n) {
	WebSong *s = (WebSong *)(uintptr_t)at;
	if (!s || s->at >= s->total) return 0;
	size_t take = s->total - s->at;
	if (take > n) take = n;
	memcpy(to, s->pcm + s->at, take * 2);
	s->at += take;
	return (uint64_t)take;
}
void b2d_song_to(uint64_t at, int64_t to) {
	WebSong *s = (WebSong *)(uintptr_t)at;
	if (!s) return;
	size_t p = to > 0 ? (size_t)to * (size_t)s->channels : 0;
	s->at = p < s->total ? p : s->total;
}
void b2d_song_done(uint64_t at) {
	WebSong *s = (WebSong *)(uintptr_t)at;
	if (!s) return;
	free(s->pcm); free(s);
}
uint64_t b2d_song_ask(const char *path, size_t n) {
	uint64_t size = 0;
	uint64_t f = js_file(path, n, &size);
	if (!f) return 0;
	int r = 0, c = 0;
	uint64_t song = b2d_song((const unsigned char *)(uintptr_t)f, (size_t)size, &r, &c);
	free((void *)(uintptr_t)f);
	return song;
}
int b2d_song_asked(uint64_t ask) { (void)ask; return 1; }
uint64_t b2d_song_take(uint64_t ask, int *rate, int *channels) {
	WebSong *s = (WebSong *)(uintptr_t)ask;
	if (!s) return 0;
	*rate = s->rate; *channels = s->channels;
	return ask;
}

void b2d_pan(short *restrict to, const short *restrict from, uint64_t n, float left, float right) {
	const int l = (int)(left * 32767.0f + 0.5f), r = (int)(right * 32767.0f + 0.5f);
	for (size_t i = 0; i < (size_t)n; i++) {
		to[2 * i] = (short)((int)from[2 * i] * l >> 15);
		to[2 * i + 1] = (short)((int)from[2 * i + 1] * r >> 15);
	}
}
void b2d_pan_filter(short *restrict to, const short *restrict from, uint64_t n, float left, float right, float alpha) {
	float l0 = 0.0f, l1 = 0.0f, r0 = 0.0f, r1 = 0.0f;
	if (alpha >= 0.999f) { b2d_pan(to, from, n, left, right); return; }
	if (alpha < 0.002f) alpha = 0.002f;
	for (size_t i = 0; i < (size_t)n; i++) {
		float sl = (float)from[2 * i] * left, sr = (float)from[2 * i + 1] * right;
		l0 += (sl - l0) * alpha; l1 += (l0 - l1) * alpha;
		r0 += (sr - r0) * alpha; r1 += (r0 - r1) * alpha;
		int il = (int)l1, ir = (int)r1;
		to[2 * i] = (short)(il < -32768 ? -32768 : il > 32767 ? 32767 : il);
		to[2 * i + 1] = (short)(ir < -32768 ? -32768 : ir > 32767 ? 32767 : ir);
	}
}

void b2d_pan_one(short *restrict to, const short *restrict from, uint64_t n, float left, float right, float alpha) {
	float a = 0.0f, b = 0.0f;
	if (alpha < 0.002f) alpha = 0.002f;
	int clear = alpha >= 0.999f;
	for (uint64_t i = 0; i < n; i++) {
		float s = (float)from[i];
		if (!clear) { a += (s - a) * alpha; b += (a - b) * alpha; s = b; }
		float l = s * left, r = s * right;
		to[2 * i] = (short)(l < -32768.0f ? -32768.0f : l > 32767.0f ? 32767.0f : l);
		to[2 * i + 1] = (short)(r < -32768.0f ? -32768.0f : r > 32767.0f ? 32767.0f : r);
	}
}
/* The browser has its own measurements of a head, so there is nothing to test here. */
void b2d_ear_test(const short *data, uint64_t n, float x, float y, float z, short *to) { (void)data; (void)n; (void)x; (void)y; (void)z; (void)to; }
void b2d_touchpad(int always) { (void)always; }

/* --- Headless/recording/script stubs on web --- */
uint64_t b2d_shot(char *to, size_t cap, unsigned *frame) { (void)to; (void)cap; *frame = 0; return 0; }
void b2d_size(int *w, int *h) { (void)w; (void)h; }
unsigned b2d_film(int w, int h) { (void)w; (void)h; return 0; }
int b2d_film_add(const unsigned char *from, size_t size, int w, int h) { (void)from; (void)size; (void)w; (void)h; return 0; }
void b2d_film_end(void) {}
int b2d_tells(void) { return 0; }
int b2d_share_want(void) { return 0; }
void b2d_share_start(uint64_t window) { (void)window; }
void b2d_share_view(int *w, int *h) { (void)w; (void)h; }
float b2d_share_scale(void) { return 1.0f; }
void b2d_share_catch(bool on) { (void)on; }
bool b2d_share_give(void) { return 0; }
void b2d_share_end(void) {}
void b2d_thing(const unsigned char *name, size_t n, float x, float y, float w, float h) { (void)name; (void)n; (void)x; (void)y; (void)w; (void)h; }
float b2d_tune(const unsigned char *name, size_t n, float value, float low, float high) { (void)name; (void)n; (void)low; (void)high; return value; }
bool b2d_tunes(void) { return false; }
bool b2d_held(void) { return false; }
void b2d_act_frame(void) {}
int b2d_act(void *e, int w, int h) { (void)e; (void)w; (void)h; return 0; }
void b2d_no_screen(uint64_t ctx) { (void)ctx; }
void b2d_begin(void) {}
void b2d_turn_with(bool wide) { (void)wide; }
int b2d_left(void) { return 0; }
void b2d_type_at(uint64_t w, int x, int y, int ww, int hh) { (void)w; (void)x; (void)y; (void)ww; (void)hh; }
unsigned b2d_pad_kind(unsigned id) { (void)id; return 0; }
void b2d_net_awake(bool on) { (void)on; }

/* --- Network primitives (WebSocket relay transport + full X25519 / ChaCha20-Poly1305 AEAD) --- */
double b2d_net_now(void) { return js_now_ms() * 1e-3; }
uint64_t b2d_net_random(void) { return js_random_u64(); }
static void rand_bytes(unsigned char *to, size_t n) {
	size_t i = 0;
	while (i < n) {
		uint64_t r = js_random_u64();
		size_t take = n - i < 8 ? n - i : 8;
		memcpy(to + i, &r, take);
		i += take;
	}
}
#define ROL64(x, b) (((x) << (b)) | ((x) >> (64 - (b))))
#define SIP_ROUND do { a += b; b = ROL64(b, 13); b ^= a; a = ROL64(a, 32); c += d; d = ROL64(d, 16); d ^= c; a += d; d = ROL64(d, 21); d ^= a; c += b; b = ROL64(b, 17); b ^= c; c = ROL64(c, 32); } while (0)
uint64_t b2d_net_seal(uint64_t k0, uint64_t k1, const unsigned char *p, size_t n) {
	uint64_t a = k0 ^ 0x736f6d6570736575ull, b = k1 ^ 0x646f72616e646f6dull, c = k0 ^ 0x6c7967656e657261ull, d = k1 ^ 0x7465646279746573ull, m, last = (uint64_t)n << 56;
	size_t i = 0;
	for (; i + 8 <= n; i += 8) { memcpy(&m, p + i, 8); d ^= m; SIP_ROUND; a ^= m; }
	switch (n & 7) {
	case 7: last |= (uint64_t)p[i + 6] << 48; /* fallthrough */
	case 6: last |= (uint64_t)p[i + 5] << 40; /* fallthrough */
	case 5: last |= (uint64_t)p[i + 4] << 32; /* fallthrough */
	case 4: last |= (uint64_t)p[i + 3] << 24; /* fallthrough */
	case 3: last |= (uint64_t)p[i + 2] << 16; /* fallthrough */
	case 2: last |= (uint64_t)p[i + 1] << 8;  /* fallthrough */
	case 1: last |= (uint64_t)p[i];
	case 0: break;
	}
	d ^= last; SIP_ROUND; a ^= last;
	c ^= 0xff; SIP_ROUND; SIP_ROUND; SIP_ROUND;
	return a ^ b ^ c ^ d;
}
#include "../crypto.h"

typedef struct { unsigned ip, port, at, len; double when; } WebSlip;
uint64_t b2d_net_open(unsigned port, unsigned many, unsigned *got, int *why) {
	(void)many;
	uint64_t id = js_net_open(port);
	*got = port ? port : 28700;
	*why = id ? 0 : 95;
	return id;
}
void b2d_net_close(uint64_t net) { js_net_close(net); }
void b2d_net_give(uint64_t net, const unsigned char *from, size_t size, const void *list, size_t count) {
	const WebSlip *sl = (const WebSlip *)list;
	for (size_t i = 0; i < count; i++) {
		if (sl[i].at <= size && sl[i].len <= size - sl[i].at && sl[i].len > 0)
			js_net_send(net, sl[i].ip, sl[i].port, from + sl[i].at, sl[i].len);
	}
}
uint64_t b2d_net_take(uint64_t net, unsigned char *to, size_t size, void *list, size_t count) {
	WebSlip *sl = (WebSlip *)list;
	size_t out = 0;
	double now = b2d_net_now();
	while (out < count && (out + 1) * 1280 <= size) {
		unsigned ip = 0, port = 0;
		int got = js_net_recv(net, &ip, &port, to + out * 1280, 1280);
		if (got <= 0) break;
		sl[out] = (WebSlip){ ip, port, (unsigned)(out * 1280), (unsigned)got, now };
		out++;
	}
	return (uint64_t)out;
}
void b2d_net_bad(uint64_t net, const void *b) { (void)net; (void)b; }
uint64_t b2d_net_cards(uint64_t net, void *to, size_t cap) { (void)net; (void)to; (void)cap; return 0; }
uint64_t b2d_net_near(uint64_t net, unsigned *to, size_t cap) { (void)net; (void)to; (void)cap; return 0; }
int b2d_net_resolve(uint64_t net, const char *text, size_t len, unsigned *ip, unsigned *port) {
	return js_net_resolve(net, text, len, ip, port);
}
uint64_t b2d_net_show(uint64_t net, unsigned ip, unsigned port, char *to, size_t cap) {
	(void)net;
	char tmp[64];
	unsigned a = ip >> 24, b = (ip >> 16) & 255, c = (ip >> 8) & 255, d = ip & 255;
	size_t pos = 0;
	unsigned parts[4] = { a, b, c, d };
	for (int k = 0; k < 4; k++) {
		if (k) tmp[pos++] = '.';
		unsigned v = parts[k];
		if (v >= 100) tmp[pos++] = (char)('0' + v / 100);
		if (v >= 10) tmp[pos++] = (char)('0' + (v / 10) % 10);
		tmp[pos++] = (char)('0' + v % 10);
	}
	if (port) {
		tmp[pos++] = ':';
		char pbuf[16]; int pn = 0;
		unsigned pv = port;
		do { pbuf[pn++] = (char)('0' + pv % 10); pv /= 10; } while (pv);
		while (pn > 0) tmp[pos++] = pbuf[--pn];
	}
	if (pos > cap) pos = cap;
	memcpy(to, tmp, pos);
	return (uint64_t)pos;
}
