/* The few things that need raw memory: b2d's own code has none. */
#include <SDL3/SDL.h>
#ifdef __x86_64__
#include <immintrin.h>
#endif
#include <string.h>
#ifdef _WIN32
#include <stddef.h>
#include <sys/types.h>
typedef ptrdiff_t ssize_t;
extern void b2d_gl_load(void);
#endif
#include <mpg123.h>
#include <vorbis/vorbisfile.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H
#include "head.h"

typedef unsigned int GLenum;
extern GLenum glCreateShader(GLenum);
extern void glShaderSource(GLenum, int, const char *const *, const int *);
extern void glCompileShader(GLenum);
extern void glGetShaderiv(GLenum, GLenum, int *);
extern void glGetShaderInfoLog(GLenum, int, int *, char *);
extern void glDeleteShader(GLenum);
extern void glLinkProgram(GLenum);
extern void glGetProgramiv(GLenum, GLenum, int *);
extern void glGetProgramInfoLog(GLenum, int, int *, char *);
extern const unsigned char *glGetString(GLenum);

extern void *glMapBufferRange(GLenum, int64_t, int64_t, unsigned);
extern void glBufferSubData(GLenum, int64_t, int64_t, const void *);
extern unsigned char glUnmapBuffer(GLenum);

void *b2d_map_range_ptr(GLenum target, int64_t offset, int64_t length, unsigned access) { return glMapBufferRange(target, offset, length, access); }
uint64_t b2d_map_range(GLenum target, uint64_t offset, uint64_t length, unsigned access) { return (uint64_t)glMapBufferRange(target, (int64_t)offset, (int64_t)length, access); }
#ifdef __x86_64__
__attribute__((target("avx2"))) static void stream_wide(char *to, const char *from, uint64_t n) {
	for (uint64_t i = 0; i < n; i += 64) {
		_mm256_stream_si256((__m256i *)(to + i), _mm256_loadu_si256((const __m256i *)(from + i)));
		_mm256_stream_si256((__m256i *)(to + i + 32), _mm256_loadu_si256((const __m256i *)(from + i + 32)));
	}
	_mm_sfence();
}
void b2d_stream(char *to, const char *from, uint64_t n) {
	static int wide = -1;
	if (wide < 0) wide = __builtin_cpu_supports("avx2") != 0;
	if (wide) { stream_wide(to, from, n); return; }
	for (uint64_t i = 0; i < n; i += 16) _mm_stream_si128((__m128i *)(to + i), _mm_loadu_si128((const __m128i *)(from + i)));
	_mm_sfence();
}
#else
void b2d_stream(char *to, const char *from, uint64_t n) { memcpy(to, from, n); }
#endif

/* The same for any size: the last few bytes go the usual way. */
static void pour(char *to, const char *from, uint64_t n) {
	uint64_t whole = n & ~63ull;
	if (whole) b2d_stream(to, from, whole);
	memcpy(to + whole, from + whole, n - whole);
}
/* Records of 24 bytes for many copies of a picture, and for particles. */
void b2d_spots(char *to, const char *from, uint64_t at, uint64_t n) { pour(to, from + at * 24, n * 24); }
/* The same records for a buffer that stays on the graphics card. */
void b2d_give(unsigned kind, uint64_t to, const char *from, uint64_t at, uint64_t n) { glBufferSubData(kind, (int64_t)to * 24, (int64_t)n * 24, from + at * 24); }

/* OpenGL ES: quads wait in normal memory. b2d_send copies a part of it to the same place in the buffer that is bound.
   The GPU never reads that place at the time, because the ring in stream.blood waits for it. */
uint64_t b2d_room(uint64_t n) { return (uint64_t)SDL_aligned_alloc(64, n); }
void b2d_room_done(uint64_t at) { SDL_aligned_free((void *)at); }
void b2d_copy(char *to, const char *from, uint64_t n) { memcpy(to, from, n); }
void b2d_send(const char *room, uint64_t at, uint64_t n) {
	/* GL_ARRAY_BUFFER, and WRITE, INVALIDATE_RANGE and UNSYNCHRONIZED. */
	void *to = glMapBufferRange(0x8892, (int64_t)at, (int64_t)n, 0x26);
	if (to) { memcpy(to, room + at, n); glUnmapBuffer(0x8892); }
}

/* B2D_GL=es or B2D_GL=45 asks for one kind of OpenGL. */
int b2d_want_gl(void) {
	const char *s = SDL_getenv("B2D_GL");
#ifdef __ANDROID__
	return 31;
#endif
	return !s ? 0 : strcmp(s, "es") == 0 ? 31 : strcmp(s, "45") == 0 ? 45 : 0;
}

/* Compile one stage. Returns 0 and a message in `log` if it fails. */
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

/* Text that a library keeps, copied out. Returns its length. */
static uint64_t give(const char *s, char *to, uint64_t cap) {
	uint64_t n = s ? strlen(s) : 0;
	if (n > cap) n = cap;
	memcpy(to, s ? s : "", n);
	return n;
}
uint64_t b2d_sdl_error(char *to, size_t cap) { return give(SDL_GetError(), to, cap); }
uint64_t b2d_gl_name(GLenum what, char *to, size_t cap) { return give((const char *)glGetString(what), to, cap); }

extern _Bool b2d_vr_owns_window(void);
uint64_t b2d_window(const char *title, size_t n, int w, int h, uint64_t flags) {
	char name[256];
	if (n > 255) n = 255;
	memcpy(name, title, n);
	name[n] = 0;
	if (b2d_vr_owns_window()) {
		/* SDL lets OpenGL alone when the window goes behind the headset. */
		SDL_PropertiesID p = SDL_CreateProperties();
		SDL_Window *window;
		SDL_SetStringProperty(p, SDL_PROP_WINDOW_CREATE_TITLE_STRING, name);
		SDL_SetNumberProperty(p, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, w);
		SDL_SetNumberProperty(p, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, h);
		SDL_SetNumberProperty(p, SDL_PROP_WINDOW_CREATE_FLAGS_NUMBER, (Sint64)flags);
		SDL_SetBooleanProperty(p, SDL_PROP_WINDOW_CREATE_EXTERNAL_GRAPHICS_CONTEXT_BOOLEAN, true);
		window = SDL_CreateWindowWithProperties(p);
		SDL_DestroyProperties(p);
		return (uint64_t)window;
	}
	return (uint64_t)SDL_CreateWindow(name, w, h, flags);
}
/* The context of OpenGL. On Windows, most of the functions of OpenGL are there only after this. */
uint64_t b2d_context(uint64_t window) {
	uint64_t context = (uint64_t)SDL_GL_CreateContext((SDL_Window *)window);
#ifdef _WIN32
	if (context) b2d_gl_load();
#endif
	return context;
}
/* Rebind or recreate the OpenGL context after a device reset when the platform permits it. */
uint64_t b2d_restore_context(uint64_t window, uint64_t old_context) {
	SDL_Window *w = (SDL_Window *)window;
	SDL_GLContext c = (SDL_GLContext)old_context;
	if (w && c && SDL_GL_MakeCurrent(w, c)) {
#ifdef _WIN32
		b2d_gl_load();
#endif
		return old_context;
	}
	if (c) SDL_GL_DestroyContext(c);
	if (!w) return 0;
	uint64_t next = (uint64_t)SDL_GL_CreateContext(w);
#ifdef _WIN32
	if (next) b2d_gl_load();
#endif
	return next;
}
/* The game cannot start, and why. Who starts a game on Windows with a double click sees no text, so there it is a small window. */
void b2d_sorry(const char *why, size_t n) {
#ifdef _WIN32
	char text[1024];
	if (n > sizeof text - 1) n = sizeof text - 1;
	memcpy(text, why, n);
	text[n] = 0;
	SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "The game cannot start", text, 0);
#else
	(void)why; (void)n;
#endif
}
int b2d_retitle(uint64_t window, const char *title, size_t n) {
	char name[256];
	if (n > 255) n = 255;
	memcpy(name, title, n);
	name[n] = 0;
	return SDL_SetWindowTitle((SDL_Window *)window, name);
}
int b2d_is_fullscreen(uint64_t window) {
	return (SDL_GetWindowFlags((SDL_Window *)window) & SDL_WINDOW_FULLSCREEN) != 0;
}
void b2d_resize(uint64_t window, int w, int h) {
	if (w > 0 && h > 0) SDL_SetWindowSize((SDL_Window *)window, w, h);
}
int b2d_set_icon(uint64_t window, int w, int h, const unsigned char *rgba, size_t n) {
	SDL_Surface *surf;
	int ok;
	if (!rgba || w <= 0 || h <= 0 || w > 16384 || h > 16384 || n < (uint64_t)w * (uint64_t)h * 4) return 0;
	surf = SDL_CreateSurfaceFrom(w, h, SDL_PIXELFORMAT_RGBA32, (void *)rgba, w * 4);
	if (!surf) return 0;
	ok = SDL_SetWindowIcon((SDL_Window *)window, surf);
	SDL_DestroySurface(surf);
	return ok;
}
static SDL_Cursor *cursors[8];
static unsigned cursor;
/* The shape of the mouse pointer, as in `b2d.Cursor`. */
unsigned b2d_cursor(void) { return cursor; }
void b2d_set_cursor(unsigned kind) {
	static const SDL_SystemCursor map[8] = {
		SDL_SYSTEM_CURSOR_DEFAULT, SDL_SYSTEM_CURSOR_POINTER, SDL_SYSTEM_CURSOR_TEXT, SDL_SYSTEM_CURSOR_CROSSHAIR,
		SDL_SYSTEM_CURSOR_MOVE, SDL_SYSTEM_CURSOR_EW_RESIZE, SDL_SYSTEM_CURSOR_NS_RESIZE, SDL_SYSTEM_CURSOR_NOT_ALLOWED
	};
	if (kind >= 8) kind = 0;
	cursor = kind;
	if (!cursors[kind]) cursors[kind] = SDL_CreateSystemCursor(map[kind]);
	if (cursors[kind]) SDL_SetCursor(cursors[kind]);
}
int b2d_set_clipboard(const char *text, size_t n) {
	char *buf = SDL_malloc(n + 1);
	int ok;
	if (!buf) return 0;
	memcpy(buf, text, n);
	buf[n] = 0;
	ok = SDL_SetClipboardText(buf);
	SDL_free(buf);
	return ok;
}

/* The rest of a file that b2d_file in files.c opened. */
void b2d_file_take(uint64_t file, char *to, size_t n) { memcpy(to, (void *)file, n); SDL_free((void *)file); }
int b2d_file_save(const char *path, size_t n, const char *data, size_t size) {
	char name[4096];
	if (n > 4095) return 0;
	memcpy(name, path, n);
	name[n] = 0;
	return SDL_SaveFile(name, data, size);
}

/* What b2d needs to know of an event. */
typedef struct { unsigned kind, code, down, which; float x, y, dx, dy; unsigned char text[32]; } Event;
enum { NOTHING, QUIT, KEY, BUTTON, MOTION, WHEEL, SIZED, FOCUS, PAD, AXIS, PAD_ADDED, PAD_GONE, TEXT, FINGER, LEAVE, RESET, TEXT_EDIT };

/* Drag-and-drop file paths received during SDL_PollEvent. */
#define DROP_CAP 32
static char *drop_ring[DROP_CAP];
static int drop_head, drop_tail;
static void drop_push(const char *path) {
	if (!path || !*path) return;
	int next = (drop_tail + 1) % DROP_CAP;
	if (next == drop_head) { SDL_free(drop_ring[drop_head]); drop_ring[drop_head] = 0; drop_head = (drop_head + 1) % DROP_CAP; }
	drop_ring[drop_tail] = SDL_strdup(path);
	drop_tail = next;
}
uint64_t b2d_dropped_take(char *to, size_t cap) {
	if (drop_head == drop_tail || !to || cap == 0) return 0;
	char *s = drop_ring[drop_head];
	drop_ring[drop_head] = 0;
	drop_head = (drop_head + 1) % DROP_CAP;
	if (!s) return 0;
	size_t n = strlen(s);
	if (n > cap) n = cap;
	memcpy(to, s, n);
	SDL_free(s);
	return (uint64_t)n;
}

typedef struct { unsigned id; int x, y, width, height; float hz, scale; } B2dDisplay;
uint64_t b2d_displays(B2dDisplay *to, size_t cap) {
	int count = 0;
	SDL_DisplayID *ids = SDL_GetDisplays(&count);
	if (!ids || count <= 0) return 0;
	size_t out = 0;
	for (int i = 0; i < count && out < cap; i++) {
		SDL_Rect b = { 0, 0, 0, 0 };
		SDL_GetDisplayBounds(ids[i], &b);
		const SDL_DisplayMode *m = SDL_GetCurrentDisplayMode(ids[i]);
		float sc = SDL_GetDisplayContentScale(ids[i]);
		to[out].id = (unsigned)ids[i];
		to[out].x = b.x; to[out].y = b.y;
		to[out].width = b.w; to[out].height = b.h;
		to[out].hz = m && m->refresh_rate > 0.0f ? m->refresh_rate : 60.0f;
		to[out].scale = sc > 0.0f ? sc : 1.0f;
		out++;
	}
	SDL_free(ids);
	return (uint64_t)out;
}
int b2d_set_display(uint64_t window, unsigned id) {
	SDL_Window *w = (SDL_Window *)(uintptr_t)window;
	SDL_Rect b = { 0, 0, 0, 0 };
	if (!w || !id || !SDL_GetDisplayBounds((SDL_DisplayID)id, &b)) return 0;
	int ww = 0, wh = 0;
	SDL_GetWindowSize(w, &ww, &wh);
	return SDL_SetWindowPosition(w, b.x + (b.w - ww) / 2, b.y + (b.h - wh) / 2) ? 1 : 0;
}
uint64_t b2d_locale(char *to, size_t cap) {
	if (!to || cap == 0) return 0;
	int n = 0;
	SDL_Locale **locs = SDL_GetPreferredLocales(&n);
	char buf[64] = "en";
	if (locs && n > 0 && locs[0] && locs[0]->language) {
		if (locs[0]->country && locs[0]->country[0])
			SDL_snprintf(buf, sizeof buf, "%s-%s", locs[0]->language, locs[0]->country);
		else
			SDL_snprintf(buf, sizeof buf, "%s", locs[0]->language);
	}
	SDL_free(locs);
	size_t len = strlen(buf);
	if (len > cap) len = cap;
	memcpy(to, buf, len);
	return (uint64_t)len;
}

static int sensors_inited;
static SDL_Sensor *accel_dev, *gyro_dev;
static void sensors_open(void) {
	if (sensors_inited) return;
	sensors_inited = 1;
	if (!SDL_InitSubSystem(SDL_INIT_SENSOR)) return;
	int count = 0;
	SDL_SensorID *ids = SDL_GetSensors(&count);
	for (int i = 0; ids && i < count; i++) {
		SDL_SensorType t = SDL_GetSensorTypeForID(ids[i]);
		if (t == SDL_SENSOR_ACCEL && !accel_dev) accel_dev = SDL_OpenSensor(ids[i]);
		else if (t == SDL_SENSOR_GYRO && !gyro_dev) gyro_dev = SDL_OpenSensor(ids[i]);
	}
	SDL_free(ids);
}
void b2d_sensors(float *accel3, float *gyro3) {
	accel3[0] = accel3[1] = accel3[2] = 0.0f;
	gyro3[0] = gyro3[1] = gyro3[2] = 0.0f;
	sensors_open();
	if (accel_dev) SDL_GetSensorData(accel_dev, accel3, 3);
	if (gyro_dev) SDL_GetSensorData(gyro_dev, gyro3, 3);
}

/* Heap-allocated dialog result so a late callback after timeout never touches a freed stack frame. */
typedef struct {
	SDL_Mutex *mu;
	int done;
	int abandoned;
	char path[4096];
} PickRes;
static void SDLCALL pick_cb(void *userdata, const char *const *filelist, int filter) {
	PickRes *r = (PickRes *)userdata;
	(void)filter;
	SDL_LockMutex(r->mu);
	if (filelist && filelist[0]) SDL_strlcpy(r->path, filelist[0], sizeof r->path);
	r->done = 1;
	int drop = r->abandoned;
	SDL_UnlockMutex(r->mu);
	if (drop) {
		SDL_DestroyMutex(r->mu);
		SDL_free(r);
	}
}
uint64_t b2d_pick_file(uint64_t window, int save, const char *fname, size_t fn_len, const char *fext, size_t fe_len, char *to, size_t cap) {
	if (!to || cap == 0) return 0;
	const char *drv = SDL_GetCurrentVideoDriver();
	if (!drv || !strcmp(drv, "offscreen") || !strcmp(drv, "dummy")) return 0;
	char nbuf[128], ebuf[256];
	SDL_DialogFileFilter flt;
	int nflt = 0;
	if (fn_len > 0 && fe_len > 0) {
		if (fn_len >= sizeof nbuf) fn_len = sizeof nbuf - 1;
		if (fe_len >= sizeof ebuf) fe_len = sizeof ebuf - 1;
		memcpy(nbuf, fname, fn_len); nbuf[fn_len] = 0;
		memcpy(ebuf, fext, fe_len); ebuf[fe_len] = 0;
		flt.name = nbuf; flt.pattern = ebuf;
		nflt = 1;
	}
	PickRes *res = SDL_calloc(1, sizeof *res);
	if (!res) return 0;
	res->mu = SDL_CreateMutex();
	if (!res->mu) { SDL_free(res); return 0; }
	if (save) SDL_ShowSaveFileDialog(pick_cb, res, (SDL_Window *)(uintptr_t)window, nflt ? &flt : 0, nflt, 0);
	else SDL_ShowOpenFileDialog(pick_cb, res, (SDL_Window *)(uintptr_t)window, nflt ? &flt : 0, nflt, 0, false);
	Uint64 start = SDL_GetTicks();
	int finished = 0;
	for (;;) {
		SDL_LockMutex(res->mu);
		finished = res->done;
		SDL_UnlockMutex(res->mu);
		if (finished || SDL_GetTicks() - start >= 120000) break;
		SDL_PumpEvents();
		SDL_Delay(10);
	}
	size_t len = 0;
	SDL_LockMutex(res->mu);
	if (res->done) {
		len = strlen(res->path);
		if (len > cap) len = cap;
		if (len) memcpy(to, res->path, len);
		SDL_UnlockMutex(res->mu);
		SDL_DestroyMutex(res->mu);
		SDL_free(res);
	} else {
		res->abandoned = 1;
		SDL_UnlockMutex(res->mu);
	}
	return (uint64_t)len;
}

/* Clamp UTF-8 string length to at most `max_bytes` without splitting a multi-byte codepoint. */
static unsigned utf8_clamp(const char *s, unsigned max_bytes) {
	if (!s) return 0;
	size_t n = strlen(s);
	if (n <= max_bytes) return (unsigned)n;
	unsigned k = max_bytes;
	while (k > 0 && ((unsigned char)s[k] & 0xC0u) == 0x80u) k--;
	return k;
}

int b2d_left(void);
int b2d_poll(Event *to) {
	SDL_Event e;
	/* The player goes to another app. This comes without an event, see android.c. */
	int left = b2d_left(), more = left ? 0 : SDL_PollEvent(&e);
	*to = (Event){ 0 };
	if (!more) {
		to->kind = LEAVE;
		return left || b2d_left();
	}
	switch (e.type) {
	case SDL_EVENT_QUIT: to->kind = QUIT; break;
	case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP:
		if (e.key.repeat) break;
		/* The button Back of a phone is Escape. */
		*to = (Event){ KEY, e.key.scancode == SDL_SCANCODE_AC_BACK ? SDL_SCANCODE_ESCAPE : e.key.scancode, e.key.down, 0 }; break;
	case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP:
		*to = (Event){ BUTTON, e.button.button, e.button.down, 0, e.button.x, e.button.y }; break;
	case SDL_EVENT_MOUSE_MOTION:
		*to = (Event){ MOTION, 0, 0, 0, e.motion.x, e.motion.y, e.motion.xrel, e.motion.yrel }; break;
	case SDL_EVENT_MOUSE_WHEEL: *to = (Event){ WHEEL, 0, 0, 0, e.wheel.x, e.wheel.y }; break;
	/* A finger moves, comes or goes: 0, 1 or 2. The place is a part of the window, from 0 to 1. */
	case SDL_EVENT_FINGER_MOTION: case SDL_EVENT_FINGER_DOWN: case SDL_EVENT_FINGER_UP: case SDL_EVENT_FINGER_CANCELED:
		*to = (Event){ FINGER, e.type == SDL_EVENT_FINGER_MOTION ? 0 : e.type == SDL_EVENT_FINGER_DOWN ? 1 : 2, 0, (unsigned)e.tfinger.fingerID, e.tfinger.x, e.tfinger.y }; break;
	case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED: case SDL_EVENT_WINDOW_SAFE_AREA_CHANGED: to->kind = SIZED; break;
	/* Notify the engine to restore graphics resources instead of quitting. */
	case SDL_EVENT_RENDER_DEVICE_RESET: SDL_Log("b2d: graphics device reset, restoring resources"); *to = (Event){ RESET, 1 }; break;
	case SDL_EVENT_RENDER_TARGETS_RESET: *to = (Event){ RESET, 0 }; break;
	case SDL_EVENT_WINDOW_FOCUS_GAINED: *to = (Event){ FOCUS, 0, 1 }; break;
	case SDL_EVENT_WINDOW_FOCUS_LOST: *to = (Event){ FOCUS, 0, 0 }; break;
	case SDL_EVENT_GAMEPAD_BUTTON_DOWN: case SDL_EVENT_GAMEPAD_BUTTON_UP:
		*to = (Event){ PAD, e.gbutton.button, e.gbutton.down, e.gbutton.which }; break;
	case SDL_EVENT_GAMEPAD_AXIS_MOTION:
		*to = (Event){ AXIS, e.gaxis.axis, 0, e.gaxis.which, e.gaxis.value / 32767.0f }; break;
	case SDL_EVENT_TEXT_INPUT:
		to->kind = TEXT;
		to->code = utf8_clamp(e.text.text, 32);
		if (to->code && e.text.text) memcpy(to->text, e.text.text, to->code);
		break;
	case SDL_EVENT_TEXT_EDITING:
		to->kind = TEXT_EDIT;
		to->code = utf8_clamp(e.edit.text, 32);
		to->down = e.edit.start > 0 ? (unsigned)e.edit.start : 0;
		to->which = e.edit.length > 0 ? (unsigned)e.edit.length : 0;
		if (to->code && e.edit.text) memcpy(to->text, e.edit.text, to->code);
		break;
	case SDL_EVENT_GAMEPAD_ADDED: SDL_OpenGamepad(e.gdevice.which); *to = (Event){ PAD_ADDED, 0, 0, e.gdevice.which }; break;
	case SDL_EVENT_GAMEPAD_REMOVED: SDL_CloseGamepad(SDL_GetGamepadFromID(e.gdevice.which)); *to = (Event){ PAD_GONE, 0, 0, e.gdevice.which }; break;
	case SDL_EVENT_DROP_FILE: drop_push(e.drop.data); break;
	}
	return 1;
}

/* Fonts. A face keeps its own copy of the file. */
extern const unsigned char b2d_vera[];
extern const uint64_t b2d_vera_size;
static FT_Library type;

uint64_t b2d_face(const unsigned char *data, size_t n) {
	FT_Face face;
	unsigned char *own;
	if (!type && FT_Init_FreeType(&type)) return 0;
	if (!n) { data = b2d_vera; n = b2d_vera_size; }
	own = SDL_malloc(n);
	if (!own) return 0;
	memcpy(own, data, n);
	if (FT_New_Memory_Face(type, own, (FT_Long)n, 0, &face)) { SDL_free(own); return 0; }
	face->generic.data = own;
	return (uint64_t)face;
}
void b2d_face_done(uint64_t at) {
	if (!at) return;
	FT_Face face = (FT_Face)at;
	void *own = face->generic.data;
	FT_Done_Face(face);
	SDL_free(own);
}

/* Measures for a size of one, so that they hold for every size. */
void b2d_face_info(uint64_t at, float *ascent, float *line, int *kerned) {
	FT_Face f = (FT_Face)at;
	float em = f->units_per_EM ? f->units_per_EM : 1;
	*ascent = f->ascender / em;
	*line = f->height / em;
	*kerned = FT_HAS_KERNING(f) != 0;
}

typedef struct { unsigned index; int w, h, left, top; float advance; } Drawn;

/* Draw a letter, `pixels` high and `sub` quarters of a pixel to the right, in 8-bit grey.
   Returns 0 if the font does not have it. */
int b2d_letter(uint64_t at, unsigned pixels, unsigned code, unsigned sub, Drawn *to, unsigned char *out, size_t cap) {
	FT_Face f = (FT_Face)at;
	unsigned i = FT_Get_Char_Index(f, code);
	FT_Bitmap *b;
	*to = (Drawn){ i };
	FT_Set_Pixel_Sizes(f, 0, pixels);
	if (FT_Load_Glyph(f, i, FT_LOAD_TARGET_LIGHT)) return 0;
	to->advance = f->glyph->linearHoriAdvance / 65536.0f / pixels;
	if (f->glyph->format == FT_GLYPH_FORMAT_OUTLINE && sub) FT_Outline_Translate(&f->glyph->outline, sub * 16, 0);
	if (FT_Render_Glyph(f->glyph, FT_RENDER_MODE_NORMAL)) return 0;
	b = &f->glyph->bitmap;
	if (b->pixel_mode != FT_PIXEL_MODE_GRAY || (uint64_t)b->width * b->rows > cap) return i != 0;
	to->w = (int)b->width;
	to->h = (int)b->rows;
	to->left = f->glyph->bitmap_left;
	to->top = f->glyph->bitmap_top;
	for (unsigned y = 0; y < b->rows; y++) memcpy(out + y * b->width, b->buffer + (int64_t)y * b->pitch, b->width);
	return i != 0;
}

/* Kerning for a size of one. */
float b2d_kern(uint64_t at, unsigned a, unsigned b) {
	FT_Face f = (FT_Face)at;
	FT_Vector v = { 0 };
	FT_Get_Kerning(f, a, b, FT_KERNING_UNSCALED, &v);
	return (float)v.x / f->units_per_EM;
}

/* Sound files. A song reads its file from its own copy of it, a piece at a time, as 16-bit numbers. */
typedef struct {
	enum { WAV, VORBIS, MP3 } kind;
	int rate, channels;
	char *data;
	size_t size, at;
	OggVorbis_File ogg;
	mpg123_handle *mp3;
} Song;

static size_t song_read(void *to, size_t size, size_t n, void *from) {
	Song *s = from;
	size_t left = (s->size - s->at) / size;
	if (n > left) n = left;
	memcpy(to, s->data + s->at, n * size);
	s->at += n * size;
	return n;
}
static int song_seek(void *from, ogg_int64_t to, int whence) {
	Song *s = from;
	ogg_int64_t at = whence == SEEK_SET ? to : whence == SEEK_CUR ? (ogg_int64_t)s->at + to : (ogg_int64_t)s->size + to;
	if (at < 0 || at > (ogg_int64_t)s->size) return -1;
	s->at = (size_t)at;
	return 0;
}
static long song_tell(void *from) { return (long)((Song *)from)->at; }
static ssize_t mp3_read(void *from, void *to, size_t n) { return (ssize_t)song_read(to, 1, n, from); }
static off_t mp3_seek(void *from, off_t to, int whence) { return song_seek(from, to, whence) ? -1 : (off_t)((Song *)from)->at; }

void b2d_song_done(uint64_t at) {
	Song *s = (Song *)at;
	if (s->kind == VORBIS) ov_clear(&s->ogg);
	if (s->kind == MP3 && s->mp3) mpg123_delete(s->mp3);
	SDL_free(s->data);
	SDL_free(s);
}

/* Open a song. It keeps `data`, or frees it. */
static Song *song_of(char *data, uint64_t n) {
	Song *s = SDL_calloc(1, sizeof *s);
	s->data = data;
	if (n > 12 && !memcmp(data, "RIFF", 4)) {
		SDL_AudioSpec spec, want;
		Uint8 *raw, *out;
		Uint32 size;
		int len;
		if (!SDL_LoadWAV_IO(SDL_IOFromConstMem(data, n), 1, &spec, &raw, &size)) goto bad;
		want = spec;
		want.format = SDL_AUDIO_S16;
		if (want.channels > 2) want.channels = 2;
		if (!SDL_ConvertAudioSamples(&spec, raw, (int)size, &want, &out, &len)) { SDL_free(raw); goto bad; }
		SDL_free(raw);
		*s = (Song){ WAV, want.freq, want.channels, (char *)out, (size_t)len };
		SDL_free(data);
	} else {
		s->size = n;
		if (n > 4 && !memcmp(data, "OggS", 4)) {
			vorbis_info *info;
			if (ov_open_callbacks(s, &s->ogg, 0, 0, (ov_callbacks){ song_read, song_seek, 0, song_tell })) goto bad;
			s->kind = VORBIS;
			info = ov_info(&s->ogg, -1);
			s->rate = (int)info->rate;
			s->channels = info->channels;
		} else {
			long hz;
			int encoding;
			s->kind = MP3;
			mpg123_init();
			s->mp3 = mpg123_new(0, 0);
			if (!s->mp3) goto bad;
			mpg123_param(s->mp3, MPG123_ADD_FLAGS, MPG123_QUIET, 0);
			mpg123_replace_reader_handle(s->mp3, mp3_read, mp3_seek, 0);
			if (mpg123_open_handle(s->mp3, s) || mpg123_getformat(s->mp3, &hz, &s->channels, &encoding)) goto bad;
			mpg123_format_none(s->mp3);
			mpg123_format(s->mp3, hz, s->channels, MPG123_ENC_SIGNED_16);
			s->rate = (int)hz;
		}
	}
	if (s->channels < 1 || s->channels > 2 || s->rate < 1) goto bad;
	return s;
bad:
	b2d_song_done((uint64_t)s);
	return 0;
}
static uint64_t song_out(Song *s, int *rate, int *channels) {
	if (!s) return 0;
	*rate = s->rate;
	*channels = s->channels;
	return (uint64_t)s;
}
uint64_t b2d_song(const char *data, size_t n, int *rate, int *channels) {
	char *own = SDL_malloc(n + 1);
	memcpy(own, data, n);
	return song_out(song_of(own, n), rate, channels);
}

/* Read and open a song in the background. */
typedef struct { char *path; uint64_t n; SDL_Thread *thread; SDL_AtomicInt done; Song *song; } Ask;
extern uint64_t b2d_file(const char *path, size_t n, uint64_t *size);
extern void b2d_file_look(void);
static int ask_run(void *p) {
	Ask *a = p;
	uint64_t size = 0;
	char *data = (char *)b2d_file(a->path, a->n, &size);
	if (data) a->song = song_of(data, size);
	SDL_SetAtomicInt(&a->done, 1);
	return 0;
}
uint64_t b2d_song_ask(const char *path, size_t n) {
	Ask *a = SDL_calloc(1, sizeof *a);
	a->path = SDL_malloc(n + 1);
	memcpy(a->path, path, n);
	a->n = n;
	b2d_file_look();
	a->thread = SDL_CreateThread(ask_run, "music", a);
	if (!a->thread) ask_run(a);
	return (uint64_t)a;
}
int b2d_song_asked(uint64_t at) { return SDL_GetAtomicInt(&((Ask *)at)->done); }
/* Take the song, or 0 when the file is bad. It waits for the end of the work. */
uint64_t b2d_song_take(uint64_t at, int *rate, int *channels) {
	Ask *a = (Ask *)at;
	Song *s;
	if (a->thread) SDL_WaitThread(a->thread, 0);
	s = a->song;
	SDL_free(a->path);
	SDL_free(a);
	return song_out(s, rate, channels);
}

/* Fill `to` with up to `n` numbers. Fewer means that the song has ended. */
uint64_t b2d_song_more(uint64_t at, short *to, size_t n) {
	Song *s = (Song *)at;
	char *p = (char *)to;
	size_t want = n * 2, have = 0;
	if (s->kind == WAV) return song_read(p, 2, n, s);
	while (have < want) {
		if (s->kind == VORBIS) {
			int part, got = (int)ov_read(&s->ogg, p + have, (int)(want - have > 65536 ? 65536 : want - have), 0, 2, 1, &part);
			if (got == OV_HOLE) continue;
			if (got <= 0) break;
			have += (size_t)got;
		} else {
			size_t got = 0;
			int r = mpg123_read(s->mp3, (void *)(p + have), want - have, &got);
			have += got;
			if (r != MPG123_OK && r != MPG123_NEW_FORMAT) break;
		}
	}
	return have / 2;
}
/* Go to a place. It counts the numbers of one channel. */
void b2d_song_to(uint64_t at, int64_t to) {
	Song *s = (Song *)at;
	if (s->kind == VORBIS) ov_pcm_seek(&s->ogg, to);
	else if (s->kind == MP3) mpg123_seek(s->mp3, to, SEEK_SET);
	else {
		size_t place = (size_t)to * (size_t)s->channels * 2;
		s->at = place < s->size ? place : s->size;
	}
}

/* Real-time post-mix DSP: master low-pass filter, stereo delay/echo, Schroeder/Freeverb room reverb, and soft limiter. */
static SDL_SpinLock dsp_lock;
static struct {
	float lp_hz;        /* <= 0 or >= 20000 disables low-pass */
	float lp_l[2], lp_r[2];
	int rev_on;
	float rev_long, rev_echo, rev_soft;
	int rev_rate;
	float *comb_l[8], *comb_r[8], *ap_l[3], *ap_r[3];
	int comb_n[8], comb_at[8], ap_n[3], ap_at[3];
	float comb_lo_l[8], comb_lo_r[8];
	int del_on;
	float del_sec, del_fb, del_mix;
	int del_rate, del_n, del_at;
	float *del_l, *del_r;
} dsp;

static void dsp_init_delay(int rate) {
	if (rate < 8000) rate = 48000;
	if (dsp.del_rate == rate && dsp.del_l) return;
	SDL_free(dsp.del_l); SDL_free(dsp.del_r);
	dsp.del_n = rate * 2 + 16; /* Up to 2 seconds stereo delay */
	dsp.del_at = 0;
	dsp.del_l = SDL_calloc((size_t)dsp.del_n, sizeof(float));
	dsp.del_r = SDL_calloc((size_t)dsp.del_n, sizeof(float));
	dsp.del_rate = rate;
}

static void dsp_init_reverb(int rate) {
	static const float RINGS[8] = { 0.0253f, 0.0269f, 0.0289f, 0.0307f, 0.0322f, 0.0338f, 0.0353f, 0.0366f };
	static const float ALLS[3] = { 0.0051f, 0.0077f, 0.0113f };
	if (rate < 8000) rate = 48000;
	if (dsp.rev_rate == rate && dsp.comb_l[0]) return;
	for (int i = 0; i < 8; i++) {
		SDL_free(dsp.comb_l[i]); SDL_free(dsp.comb_r[i]);
		int n = (int)((float)rate * RINGS[i]) + 16;
		dsp.comb_n[i] = n;
		dsp.comb_at[i] = 0;
		dsp.comb_lo_l[i] = dsp.comb_lo_r[i] = 0.0f;
		dsp.comb_l[i] = SDL_calloc((size_t)n, sizeof(float));
		dsp.comb_r[i] = SDL_calloc((size_t)n, sizeof(float));
	}
	for (int i = 0; i < 3; i++) {
		SDL_free(dsp.ap_l[i]); SDL_free(dsp.ap_r[i]);
		int n = (int)((float)rate * ALLS[i]) + 8;
		dsp.ap_n[i] = n;
		dsp.ap_at[i] = 0;
		dsp.ap_l[i] = SDL_calloc((size_t)n, sizeof(float));
		dsp.ap_r[i] = SDL_calloc((size_t)n, sizeof(float));
	}
	dsp.rev_rate = rate;
}

/* Many loud sounds at once: the whole mix goes down in a thousandth of a second and comes back in a quarter of a second, so nothing breaks up. */
static float hold_level = 1.0f;
static void hold_down(float *buf, int frames, int ch, int rate) {
	const float top = 0.89f, back = 1.0f - SDL_expf(-1.0f / (0.25f * (float)(rate > 0 ? rate : 48000))), down = 1.0f - SDL_expf(-1.0f / (0.001f * (float)(rate > 0 ? rate : 48000)));
	float g = hold_level;
	for (int f = 0; f < frames; f++) {
		float m = 0.0f, *p = buf + f * ch;
		for (int c = 0; c < ch; c++) { float a = p[c] < 0.0f ? -p[c] : p[c]; if (a > m) m = a; }
		float want = m > top ? top / m : 1.0f;
		g += (want - g) * (want < g ? down : back);
		if (g > 0.9999f && m <= top) continue;
		for (int c = 0; c < ch; c++) {
			float x = p[c] * g;
			/* What comes before the level is down becomes round. */
			if (x > top) { float d = (x - top) / (1.0f - top); x = top + (1.0f - top) * (d / (1.0f + d)); }
			else if (x < -top) { float d = (-x - top) / (1.0f - top); x = -top - (1.0f - top) * (d / (1.0f + d)); }
			p[c] = x;
		}
	}
	hold_level = g;
}
static void SDLCALL b2d_postmix(void *user, const SDL_AudioSpec *spec, float *buf, int buflen) {
	int frames, ch;
	float lp_hz, rev_long, rev_echo, rev_soft, del_sec, del_fb, del_mix;
	int rev_on, del_on;
	(void)user;
	if (!spec || spec->channels < 1 || buflen <= 0) return;
	ch = spec->channels;
	frames = buflen / (int)(sizeof(float) * (size_t)ch);
	SDL_LockSpinlock(&dsp_lock);
	lp_hz = dsp.lp_hz;
	rev_on = dsp.rev_on;
	rev_long = dsp.rev_long;
	rev_echo = dsp.rev_echo;
	rev_soft = dsp.rev_soft;
	del_on = dsp.del_on;
	del_sec = dsp.del_sec;
	del_fb = dsp.del_fb;
	del_mix = dsp.del_mix;
	SDL_UnlockSpinlock(&dsp_lock);
	if (!rev_on && !del_on && (lp_hz <= 0.0f || lp_hz >= 20000.0f)) {
		hold_down(buf, frames, ch, spec->freq);
		return;
	}
	if (del_on && ch >= 2 && del_sec > 0.001f && del_mix > 0.0f) {
		dsp_init_delay(spec->freq);
		if (dsp.del_l && dsp.del_r) {
			int d_samp = (int)(del_sec * (float)spec->freq);
			if (d_samp < 1) d_samp = 1;
			if (d_samp >= dsp.del_n - 1) d_samp = dsp.del_n - 2;
			float fb = del_fb < 0.0f ? 0.0f : del_fb > 0.92f ? 0.92f : del_fb;
			float mix = del_mix < 0.0f ? 0.0f : del_mix > 1.0f ? 1.0f : del_mix;
			int at = dsp.del_at, n = dsp.del_n;
			for (int f = 0; f < frames; f++) {
				int r = at - d_samp;
				if (r < 0) r += n;
				float xl = buf[f * ch], xr = buf[f * ch + 1];
				float dl = dsp.del_l[r], dr = dsp.del_r[r];
				dsp.del_l[at] = xl + dl * fb;
				dsp.del_r[at] = xr + dr * fb;
				buf[f * ch] = xl + dl * mix;
				buf[f * ch + 1] = xr + dr * mix;
				if (++at >= n) at = 0;
			}
			dsp.del_at = at;
		}
	}
	if (rev_on && ch >= 2) {
		dsp_init_reverb(spec->freq);
		if (dsp.comb_l[0]) {
			float soft = rev_soft < 0.0f ? 0.0f : rev_soft > 1.0f ? 1.0f : rev_soft;
			soft *= 0.7f;
			float inv_soft = 1.0f - soft;
			float decay = rev_long < 0.05f ? 0.05f : rev_long > 10.0f ? 10.0f : rev_long;
			float keep[8];
			int c_at[8], c_n[8], a_at[3], a_n[3];
			float lo_l[8], lo_r[8];
			float *cl[8], *cr[8], *al[3], *ar[3];
			for (int k = 0; k < 8; k++) {
				c_n[k] = dsp.comb_n[k];
				c_at[k] = dsp.comb_at[k];
				lo_l[k] = dsp.comb_lo_l[k];
				lo_r[k] = dsp.comb_lo_r[k];
				cl[k] = dsp.comb_l[k];
				cr[k] = dsp.comb_r[k];
				keep[k] = SDL_powf(0.001f, (float)c_n[k] / ((float)spec->freq * decay));
			}
			for (int k = 0; k < 3; k++) {
				a_n[k] = dsp.ap_n[k];
				a_at[k] = dsp.ap_at[k];
				al[k] = dsp.ap_l[k];
				ar[k] = dsp.ap_r[k];
			}
			for (int f = 0; f < frames; f++) {
				float xl = buf[f * ch], xr = buf[f * ch + 1];
				float wl = 0.0f, wr = 0.0f;
				for (int k = 0; k < 8; k++) {
					int at = c_at[k], n = c_n[k];
					int at_r = at + 11;
					if (at_r >= n) at_r -= n;
					float vl = cl[k][at], vr = cr[k][at_r];
					lo_l[k] = vl * inv_soft + lo_l[k] * soft;
					lo_r[k] = vr * inv_soft + lo_r[k] * soft;
					cl[k][at] = xl + lo_l[k] * keep[k];
					cr[k][at_r] = xr + lo_r[k] * keep[k];
					wl += vl; wr += vr;
					if (++at >= n) at = 0;
					c_at[k] = at;
				}
				wl *= 0.065f; wr *= 0.065f;
				for (int k = 0; k < 3; k++) {
					int at = a_at[k], n = a_n[k];
					float vl = al[k][at], vr = ar[k][at];
					al[k][at] = wl + vl * 0.5f;
					ar[k][at] = wr + vr * 0.5f;
					wl = vl - wl * 0.5f;
					wr = vr - wr * 0.5f;
					if (++at >= n) at = 0;
					a_at[k] = at;
				}
				buf[f * ch] = xl + wl * rev_echo;
				buf[f * ch + 1] = xr + wr * rev_echo;
			}
			for (int k = 0; k < 8; k++) { dsp.comb_at[k] = c_at[k]; dsp.comb_lo_l[k] = lo_l[k]; dsp.comb_lo_r[k] = lo_r[k]; }
			for (int k = 0; k < 3; k++) dsp.ap_at[k] = a_at[k];
		}
	}
	if (lp_hz > 0.0f && lp_hz < 20000.0f) {
		float rc = 1.0f / (6.2831853f * lp_hz);
		float dt = 1.0f / (float)(spec->freq > 0 ? spec->freq : 48000);
		float a = dt / (rc + dt);
		for (int f = 0; f < frames; f++) {
			dsp.lp_l[0] += (buf[f * ch] - dsp.lp_l[0]) * a;
			dsp.lp_l[1] += (dsp.lp_l[0] - dsp.lp_l[1]) * a;
			buf[f * ch] = dsp.lp_l[1];
			if (ch >= 2) {
				dsp.lp_r[0] += (buf[f * ch + 1] - dsp.lp_r[0]) * a;
				dsp.lp_r[1] += (dsp.lp_r[0] - dsp.lp_r[1]) * a;
				buf[f * ch + 1] = dsp.lp_r[1];
			}
		}
	}
	hold_down(buf, frames, ch, spec->freq);
}

void b2d_audio_filter(float cutoff_hz) {
	SDL_LockSpinlock(&dsp_lock);
	dsp.lp_hz = cutoff_hz;
	SDL_UnlockSpinlock(&dsp_lock);
}
void b2d_audio_reverb(int on, float long_s, float echo, float soft) {
	SDL_LockSpinlock(&dsp_lock);
	dsp.rev_on = on;
	dsp.rev_long = long_s;
	dsp.rev_echo = echo;
	dsp.rev_soft = soft;
	SDL_UnlockSpinlock(&dsp_lock);
}
void b2d_audio_delay(int on, float seconds, float feedback, float mix) {
	SDL_LockSpinlock(&dsp_lock);
	dsp.del_on = on;
	dsp.del_sec = seconds;
	dsp.del_fb = feedback;
	dsp.del_mix = mix;
	SDL_UnlockSpinlock(&dsp_lock);
}

/* Microphone capture (mono 16-bit PCM via SDL3 default recording device). */
#ifdef __ANDROID__
typedef struct { SDL_Mutex *mu; int done, granted, abandoned; } MicPerm;
static void SDLCALL mic_perm_cb(void *userdata, const char *permission, bool granted) {
	MicPerm *p = (MicPerm *)userdata;
	(void)permission;
	SDL_LockMutex(p->mu);
	p->granted = granted ? 1 : 0;
	p->done = 1;
	int drop = p->abandoned;
	SDL_UnlockMutex(p->mu);
	if (drop) { SDL_DestroyMutex(p->mu); SDL_free(p); }
}
#endif
static int mic_perm_override = 0; /* 0 = system, 1 = force grant, 2 = force deny */
void b2d_mic_set_permission(int mode) { mic_perm_override = mode; }
uint64_t b2d_mic_open(int rate) {
	if (rate < 8000 || rate > 96000) rate = 16000;
	int mode = mic_perm_override;
	if (mode == 0) {
		const char *env = SDL_getenv("B2D_MIC_PERMISSION");
		if (env && !strcmp(env, "deny")) mode = 2;
		else if (env && !strcmp(env, "grant")) mode = 1;
	}
	if (mode == 2) return 0;
#ifdef __ANDROID__
	if (mode == 0) {
		MicPerm *p = SDL_calloc(1, sizeof *p);
		if (!p) return 0;
		p->mu = SDL_CreateMutex();
		if (!p->mu) { SDL_free(p); return 0; }
		if (!SDL_RequestAndroidPermission("android.permission.RECORD_AUDIO", mic_perm_cb, p)) {
			SDL_DestroyMutex(p->mu); SDL_free(p); return 0;
		}
		Uint64 start = SDL_GetTicks();
		int finished = 0;
		for (;;) {
			SDL_LockMutex(p->mu);
			finished = p->done;
			SDL_UnlockMutex(p->mu);
			if (finished || SDL_GetTicks() - start >= 30000) break;
			SDL_PumpEvents();
			SDL_Delay(10);
		}
		int ok = 0;
		SDL_LockMutex(p->mu);
		if (p->done) {
			ok = p->granted;
			SDL_UnlockMutex(p->mu);
			SDL_DestroyMutex(p->mu);
			SDL_free(p);
		} else {
			p->abandoned = 1;
			SDL_UnlockMutex(p->mu);
		}
		if (!ok) return 0;
	}
#endif
	if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) return 0;
	SDL_AudioSpec spec = { SDL_AUDIO_S16, 1, rate };
	SDL_AudioStream *s = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_RECORDING, &spec, 0, 0);
	if (!s) return 0;
	SDL_ResumeAudioStreamDevice(s);
	return (uint64_t)(uintptr_t)s;
}
uint64_t b2d_mic_read(uint64_t h, short *to, size_t cap) {
	SDL_AudioStream *s = (SDL_AudioStream *)(uintptr_t)h;
	if (!s || !to || cap == 0) return 0;
	int avail = SDL_GetAudioStreamAvailable(s);
	if (avail < (int)sizeof(short)) return 0;
	size_t max_bytes = cap > (size_t)0x3FFFFFFFu ? (size_t)0x7FFFFFFEu : cap * sizeof(short);
	int want = (int)max_bytes;
	if (want > avail) want = avail;
	want &= ~(int)1;
	if (want <= 0) return 0;
	int got = SDL_GetAudioStreamData(s, to, want);
	return got > 0 ? (uint64_t)(got / (int)sizeof(short)) : 0;
}
void b2d_mic_close(uint64_t h) {
	SDL_AudioStream *s = (SDL_AudioStream *)(uintptr_t)h;
	if (s) SDL_DestroyAudioStream(s);
}

/* A way to the speakers for sound of this kind. SDL mixes all that are open. */
static SDL_AudioDeviceID speakers;
uint64_t b2d_voice(int rate, int channels) {
	SDL_AudioSpec spec = { SDL_AUDIO_S16, channels, rate };
	SDL_AudioStream *v;
	if (!speakers) {
		if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) return 0;
		speakers = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, 0);
		if (!speakers) return 0;
		SDL_SetAudioPostmixCallback(speakers, b2d_postmix, 0);
	}
	v = SDL_CreateAudioStream(&spec, 0);
	if (v && !SDL_BindAudioStream(speakers, v)) { SDL_DestroyAudioStream(v); v = 0; }
	return (uint64_t)v;
}

/* Copy `n` pairs of samples, with another loudness for each side. */
#ifdef __x86_64__
__attribute__((target("avx2"))) static void pan_wide(short *restrict to, const short *restrict from, uint64_t n, int l, int r) {
	const __m256i gain = _mm256_setr_epi32(l, r, l, r, l, r, l, r);
	uint64_t i = 0;
	for (; i + 8 <= n; i += 8) {
		__m256i src = _mm256_loadu_si256((const __m256i *)(from + 2 * i));
		__m256i lo = _mm256_cvtepi16_epi32(_mm256_castsi256_si128(src));
		__m256i hi = _mm256_cvtepi16_epi32(_mm256_extracti128_si256(src, 1));
		lo = _mm256_srai_epi32(_mm256_mullo_epi32(lo, gain), 15);
		hi = _mm256_srai_epi32(_mm256_mullo_epi32(hi, gain), 15);
		__m256i packed = _mm256_permute4x64_epi64(_mm256_packs_epi32(lo, hi), 0xD8);
		_mm256_storeu_si256((__m256i *)(to + 2 * i), packed);
	}
	for (; i < n; i++) {
		to[2 * i] = (short)(from[2 * i] * l >> 15);
		to[2 * i + 1] = (short)(from[2 * i + 1] * r >> 15);
	}
}
#endif
void b2d_pan(short *restrict to, const short *restrict from, uint64_t n, float left, float right) {
	const int l = (int)(left * 32767.0f + 0.5f), r = (int)(right * 32767.0f + 0.5f);
#ifdef __x86_64__
	static int wide = -1;
	if (wide < 0) wide = __builtin_cpu_supports("avx2") != 0;
	if (wide && n >= 8 && l >= 0 && l <= 32767 && r >= 0 && r <= 32767) { pan_wide(to, from, n, l, r); return; }
#endif
	for (uint64_t i = 0; i < n; i++) {
		to[2 * i] = (short)(from[2 * i] * l >> 15);
		to[2 * i + 1] = (short)(from[2 * i + 1] * r >> 15);
	}
}
/* Pan + cascaded one-pole low-pass filter (`alpha` in (0, 1]; 1.0 = bypass). */
void b2d_pan_filter(short *restrict to, const short *restrict from, uint64_t n, float left, float right, float alpha) {
	if (alpha >= 0.999f) { b2d_pan(to, from, n, left, right); return; }
	if (alpha < 0.002f) alpha = 0.002f;
	float oma = 1.0f - alpha;
#ifdef __x86_64__
	__m128 gain = _mm_setr_ps(left * alpha, right * alpha, left * alpha, right * alpha);
	__m128 voma = _mm_set1_ps(oma);
	__m128 va = _mm_set1_ps(alpha);
	__m128 s0 = _mm_setzero_ps(), s1 = _mm_setzero_ps();
	uint64_t i = 0;
	for (; i + 4 <= n; i += 4) {
		__m128i raw = _mm_loadu_si128((const __m128i *)(from + 2 * i));
		__m128i sign = _mm_srai_epi16(raw, 15);
		__m128 f01 = _mm_mul_ps(_mm_cvtepi32_ps(_mm_unpacklo_epi16(raw, sign)), gain);
		__m128 f23 = _mm_mul_ps(_mm_cvtepi32_ps(_mm_unpackhi_epi16(raw, sign)), gain);
		/* Frame 0 (lanes 0,1 of f01) */
		s0 = _mm_add_ps(_mm_mul_ps(s0, voma), f01);
		s1 = _mm_add_ps(_mm_mul_ps(s1, voma), _mm_mul_ps(s0, va));
		__m128 o0 = s1;
		/* Frame 1 (lanes 2,3 of f01 moved to 0,1) */
		s0 = _mm_add_ps(_mm_mul_ps(s0, voma), _mm_movehl_ps(f01, f01));
		s1 = _mm_add_ps(_mm_mul_ps(s1, voma), _mm_mul_ps(s0, va));
		__m128 o01 = _mm_movelh_ps(o0, s1);
		/* Frame 2 (lanes 0,1 of f23) */
		s0 = _mm_add_ps(_mm_mul_ps(s0, voma), f23);
		s1 = _mm_add_ps(_mm_mul_ps(s1, voma), _mm_mul_ps(s0, va));
		__m128 o2 = s1;
		/* Frame 3 (lanes 2,3 of f23 moved to 0,1) */
		s0 = _mm_add_ps(_mm_mul_ps(s0, voma), _mm_movehl_ps(f23, f23));
		s1 = _mm_add_ps(_mm_mul_ps(s1, voma), _mm_mul_ps(s0, va));
		__m128 o23 = _mm_movelh_ps(o2, s1);
		__m128i out = _mm_packs_epi32(_mm_cvttps_epi32(o01), _mm_cvttps_epi32(o23));
		_mm_storeu_si128((__m128i *)(to + 2 * i), out);
	}
	float st0[4], st1[4];
	_mm_storeu_ps(st0, s0); _mm_storeu_ps(st1, s1);
	float l0 = st0[0], r0 = st0[1], l1 = st1[0], r1 = st1[1];
	float la = left * alpha, ra = right * alpha;
	for (; i < n; i++) {
		l0 = l0 * oma + (float)from[2 * i] * la;
		l1 = l1 * oma + l0 * alpha;
		r0 = r0 * oma + (float)from[2 * i + 1] * ra;
		r1 = r1 * oma + r0 * alpha;
		int il = (int)l1, ir = (int)r1;
		to[2 * i] = (short)(il < -32768 ? -32768 : il > 32767 ? 32767 : il);
		to[2 * i + 1] = (short)(ir < -32768 ? -32768 : ir > 32767 ? 32767 : ir);
	}
#else
	float l0 = 0.0f, l1 = 0.0f, r0 = 0.0f, r1 = 0.0f;
	float la = left * alpha, ra = right * alpha;
	for (uint64_t i = 0; i < n; i++) {
		l0 = l0 * oma + (float)from[2 * i] * la;
		l1 = l1 * oma + l0 * alpha;
		r0 = r0 * oma + (float)from[2 * i + 1] * ra;
		r1 = r1 * oma + r0 * alpha;
		int il = (int)l1, ir = (int)r1;
		to[2 * i] = (short)(il < -32768 ? -32768 : il > 32767 ? 32767 : il);
		to[2 * i + 1] = (short)(ir < -32768 ? -32768 : ir > 32767 ? 32767 : ir);
	}
#endif
}

/* The same for a sound with one channel: `n` samples become `n` pairs. */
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

/* A voice without speakers keeps its place in the sound. */
/* A sound that plays over and over, or one time from a place around the head. The thread of the speakers takes what it needs, so there is no gap, and a new side is heard at once. */
#define HEAD_BLOCK 128
#define HEAD_WAIT 40
#define HEAD_PAST (HEAD_TAPS + HEAD_WAIT)
typedef struct { float tone[2][HEAD_TAPS]; int wait[2]; } Way;
typedef struct {
	/* `wide` tells that the sound has a left and a right side, in turn. */
	const short *data; uint64_t n, at; int wide; float side[2], to[2], alpha, to_alpha, lp0[2], lp1[2];
	/* `once`: it ends. `rest`: how many samples of the echo in the ears are left after its end. */
	int once, over, rest, head, turned;
	Way way, next;
	float past[HEAD_PAST + HEAD_BLOCK];
} Turn;
/* How a sound comes to both ears from a direction: `x` to the right, `y` up, `z` to the front. Shorter than 1, it is so near that it has less of a direction. */
static void head_way(Way *w, float x, float y, float z) {
	float far = SDL_sqrtf(x * x + y * y + z * z), k = far < 1.0f ? far : 1.0f;
	if (far < 0.0001f) { z = far = 1.0f; k = 0.0f; }
	x /= far; y /= far; z /= far;
	float lift = SDL_asinf(y < -1.0f ? -1.0f : y > 1.0f ? 1.0f : y) * 57.29578f, turn = SDL_atan2f(x, z) * 57.29578f;
	float side = SDL_asinf(x < -1.0f ? -1.0f : x > 1.0f ? 1.0f : x);
	/* The way around a head of 17.5 cm, in samples. */
	float late = (side + x) * (0.0875f / 343.0f * 44100.0f) * k;
	float e = (lift + 90.0f) * 0.1f;
	int e0 = (int)e; if (e0 > 17) e0 = 17;
	float ek = e - (float)e0;
	for (int ear = 0; ear < 2; ear++) {
		float a = (ear ? turn : -turn) * 0.1f + 36.0f;
		int a0 = (int)a; float ak = a - (float)a0;
		int a1 = (a0 + 1) % 36; a0 %= 36;
		const short *p = HEAD[e0][a0], *q = HEAD[e0][a1], *r = HEAD[e0 + 1][a0], *s = HEAD[e0 + 1][a1];
		float g = k / 8192.0f, pk = (1.0f - ek) * (1.0f - ak) * g, qk = (1.0f - ek) * ak * g, rk = ek * (1.0f - ak) * g, sk = ek * ak * g;
		for (int i = 0; i < HEAD_TAPS; i++) w->tone[ear][i] = (float)p[i] * pk + (float)q[i] * qk + (float)r[i] * rk + (float)s[i] * sk;
		w->tone[ear][0] += 1.0f - k;
	}
	w->wait[0] = late > 0.0f ? (int)(late + 0.5f) : 0;
	w->wait[1] = late < 0.0f ? (int)(0.5f - late) : 0;
}
static void head_ear(float *restrict to, const float *restrict x, const float *restrict tone, int wait) {
	for (int i = 0; i < HEAD_BLOCK; i++) to[i] = 0.0f;
	for (int k = 0; k < HEAD_TAPS; k++) {
		const float *restrict from = x + HEAD_PAST - wait - k; const float t = tone[k];
		for (int i = 0; i < HEAD_BLOCK; i++) to[i] += from[i] * t;
	}
}
/* The next HEAD_BLOCK pairs of a sound with a direction. */
static void head_more(Turn *t, short *out) {
	float *x = t->past;
	for (int i = 0; i < HEAD_BLOCK; i++) {
		float s = 0.0f;
		if (!t->over) {
			s = t->wide ? ((float)t->data[t->at * 2] + (float)t->data[t->at * 2 + 1]) * 0.5f : (float)t->data[t->at];
			if (++t->at >= t->n) { t->at = 0; if (t->once) t->over = 1; }
		} else if (t->rest > 0) t->rest--;
		t->alpha += (t->to_alpha - t->alpha) * 0.01f;
		if (t->alpha < 0.995f) {
			t->lp0[0] += (s - t->lp0[0]) * t->alpha;
			t->lp1[0] += (t->lp0[0] - t->lp1[0]) * t->alpha;
			s = t->lp1[0];
		} else t->lp0[0] = t->lp1[0] = s;
		x[HEAD_PAST + i] = s;
	}
	for (int ear = 0; ear < 2; ear++) {
		float a[HEAD_BLOCK], b[HEAD_BLOCK];
		head_ear(a, x, t->way.tone[ear], t->way.wait[ear]);
		if (t->turned) {
			head_ear(b, x, t->next.tone[ear], t->next.wait[ear]);
			for (int i = 0; i < HEAD_BLOCK; i++) a[i] += (b[i] - a[i]) * ((float)(i + 1) / HEAD_BLOCK);
		}
		for (int i = 0; i < HEAD_BLOCK; i++) out[i * 2 + ear] = (short)(a[i] < -32768.0f ? -32768.0f : a[i] > 32767.0f ? 32767.0f : a[i]);
	}
	if (t->turned) { t->way = t->next; t->turned = 0; }
	SDL_memmove(x, x + HEAD_BLOCK, HEAD_PAST * sizeof *x);
}
static void SDLCALL turn_more(void *user, SDL_AudioStream *v, int more, int total) {
	Turn *t = user;
	short out[1024];
	(void)total;
	while (more > 0) {
		if (t->head) {
			if (t->over && t->rest <= 0) return;
			for (int i = 0; i < 1024; i += HEAD_BLOCK * 2) head_more(t, out + i);
		} else for (int i = 0; i < 1024; i += 2) {
			t->alpha += (t->to_alpha - t->alpha) * 0.01f;
			int filt = t->alpha < 0.995f;
			/* A step to the new side takes about a hundredth of a second, so it does not click. */
			for (int k = 0; k < 2; k++) {
				t->side[k] += (t->to[k] - t->side[k]) * 0.01f;
				float s = (float)t->data[t->wide ? t->at * 2 + (unsigned)k : t->at] * t->side[k];
				if (filt) {
					t->lp0[k] += (s - t->lp0[k]) * t->alpha;
					t->lp1[k] += (t->lp0[k] - t->lp1[k]) * t->alpha;
					s = t->lp1[k];
				} else {
					t->lp0[k] = t->lp1[k] = s;
				}
				int iv = (int)s;
				out[i + k] = (short)(iv < -32768 ? -32768 : iv > 32767 ? 32767 : iv);
			}
			if (++t->at >= t->n) t->at = 0;
		}
		if (!SDL_PutAudioStreamData(v, out, sizeof out)) return;
		more -= (int)sizeof out;
	}
}
static Turn *turn_of(uint64_t v) { return SDL_GetPointerProperty(SDL_GetAudioStreamProperties((SDL_AudioStream *)v), "b2d.turn", 0); }
void b2d_loop_side(uint64_t v, float left, float right) {
	Turn *t = turn_of(v);
	if (!t) return;
	SDL_LockAudioStream((SDL_AudioStream *)v);
	t->to[0] = left; t->to[1] = right; t->head = 0;
	SDL_UnlockAudioStream((SDL_AudioStream *)v);
}
void b2d_loop_filter(uint64_t v, float alpha) {
	Turn *t = turn_of(v);
	if (!t) return;
	if (alpha < 0.002f) alpha = 0.002f;
	if (alpha > 1.0f) alpha = 1.0f;
	SDL_LockAudioStream((SDL_AudioStream *)v);
	t->to_alpha = alpha;
	SDL_UnlockAudioStream((SDL_AudioStream *)v);
}
/* `data` has `n` samples, or `n` pairs of them, left and right. It must stay until b2d_loop_end. */
uint64_t b2d_loop_start(int rate, int channels, const short *data, uint64_t n, float left, float right) {
	uint64_t v = n ? b2d_voice(rate, 2) : 0;
	Turn *t;
	if (!v) return 0;
	t = SDL_calloc(1, sizeof *t);
	if (!t) { SDL_DestroyAudioStream((SDL_AudioStream *)v); return 0; }
	t->data = data; t->n = n; t->wide = channels == 2;
	t->side[0] = t->to[0] = left; t->side[1] = t->to[1] = right;
	t->alpha = t->to_alpha = 1.0f;
	SDL_SetPointerProperty(SDL_GetAudioStreamProperties((SDL_AudioStream *)v), "b2d.turn", t);
	SDL_SetAudioStreamGetCallback((SDL_AudioStream *)v, turn_more, t);
	return v;
}
/* The sound comes from this direction from now on. */
void b2d_ear_to(uint64_t v, float x, float y, float z) {
	Turn *t = turn_of(v);
	Way w;
	if (!t) return;
	head_way(&w, x, y, z);
	SDL_LockAudioStream((SDL_AudioStream *)v);
	if (t->head) { t->next = w; t->turned = 1; } else { t->way = w; t->turned = 0; t->head = 1; SDL_memset(t->past, 0, sizeof t->past); }
	SDL_UnlockAudioStream((SDL_AudioStream *)v);
}
/* Play a sound one time from a direction, with the voice `v` of a sound that has ended, or with a new one if `v` is 0. `data` must stay until b2d_ear_over or b2d_loop_end. */
uint64_t b2d_ear_play(uint64_t v, int rate, int channels, const short *data, uint64_t n, float x, float y, float z, float alpha) {
	Turn *t;
	if (!n || (!v && !(v = b2d_voice(rate, 2)))) return 0;
	t = turn_of(v);
	int fresh = !t;
	if (fresh && !(t = SDL_calloc(1, sizeof *t))) { SDL_DestroyAudioStream((SDL_AudioStream *)v); return 0; }
	if (alpha < 0.002f) alpha = 0.002f;
	SDL_LockAudioStream((SDL_AudioStream *)v);
	SDL_memset(t, 0, sizeof *t);
	t->data = data; t->n = n; t->wide = channels == 2; t->once = 1; t->head = 1; t->rest = HEAD_PAST;
	t->alpha = t->to_alpha = alpha > 1.0f ? 1.0f : alpha;
	head_way(&t->way, x, y, z);
	SDL_UnlockAudioStream((SDL_AudioStream *)v);
	if (fresh) {
		SDL_SetPointerProperty(SDL_GetAudioStreamProperties((SDL_AudioStream *)v), "b2d.turn", t);
		SDL_SetAudioStreamGetCallback((SDL_AudioStream *)v, turn_more, t);
	}
	return v;
}
/* Has a sound from b2d_ear_play come to its end, and out of the speakers? */
int b2d_ear_over(uint64_t v) {
	Turn *t = turn_of(v);
	int over;
	if (!t) return 1;
	SDL_LockAudioStream((SDL_AudioStream *)v);
	over = t->over && t->rest <= 0 && SDL_GetAudioStreamAvailable((SDL_AudioStream *)v) <= 0;
	SDL_UnlockAudioStream((SDL_AudioStream *)v);
	return over;
}
/* The same as the speakers would play it, for tests and tools: `n` samples, and 2 numbers in `to` for each of them. */
void b2d_ear_test(const short *data, uint64_t n, float x, float y, float z, short *to) {
	Turn t;
	SDL_memset(&t, 0, sizeof t);
	t.data = data; t.n = n; t.wide = 1; t.once = 1; t.head = 1; t.rest = HEAD_PAST; t.alpha = t.to_alpha = 1.0f;
	head_way(&t.way, x, y, z);
	for (uint64_t i = 0; i + HEAD_BLOCK <= n; i += HEAD_BLOCK) head_more(&t, to + i * 2);
}
void b2d_loop_end(uint64_t v) {
	Turn *t = turn_of(v);
	/* After this call the other thread does not use `t` any more. */
	SDL_SetAudioStreamGetCallback((SDL_AudioStream *)v, 0, 0);
	SDL_DestroyAudioStream((SDL_AudioStream *)v);
	SDL_free(t);
}
void b2d_hold(uint64_t v, int on) {
	if (on) SDL_UnbindAudioStream((SDL_AudioStream *)v);
	else SDL_BindAudioStream(speakers, (SDL_AudioStream *)v);
}

extern int b2d_share_on(void), b2d_share_rumble(unsigned pad, float low, float high, unsigned ms);
int b2d_rumble(unsigned which, float low, float high, unsigned ms) {
	if (!(low > 0.0f)) low = 0.0f; else if (low > 1.0f) low = 1.0f;
	if (!(high > 0.0f)) high = 0.0f; else if (high > 1.0f) high = 1.0f;
	/* The gamepads 77 to 80 are 1 to 4 of the other program, see play.c. */
	if (b2d_share_on()) return b2d_share_rumble(which - 76, low, high, ms);
	return SDL_RumbleGamepad(SDL_GetGamepadFromID(which), (Uint16)(low * 65535.0f), (Uint16)(high * 65535.0f), ms);
}

/* The folder for a game's own files, which this makes. */
uint64_t b2d_folder(const char *game, size_t n, char *to, size_t cap) {
	char name[256];
	char *path;
	uint64_t size;
	if (n > 255) n = 255;
	memcpy(name, game, n);
	name[n] = 0;
	path = SDL_GetPrefPath(0, name);
	size = give(path, to, cap);
	SDL_free(path);
	return size;
}
/* Write next to the old file first, so that a crash never leaves half of one. */
int b2d_file_swap(const char *path, size_t n, const char *data, size_t size) {
	char name[4096], next[4100];
	if (n > 4095) return 0;
	memcpy(name, path, n);
	name[n] = 0;
	SDL_snprintf(next, sizeof next, "%s.new", name);
	if (!SDL_SaveFile(next, data, size)) return 0;
	return SDL_RenamePath(next, name);
}
int b2d_file_remove(const char *path, size_t n) {
	char name[4096];
	SDL_PathInfo info;
	if (n > 4095) return 0;
	memcpy(name, path, n);
	name[n] = 0;
	if (!SDL_GetPathInfo(name, &info) || info.type != SDL_PATHTYPE_FILE) return 0;
	return SDL_RemovePath(name);
}
uint64_t b2d_file_list(const char *dir, size_t n, char *to, size_t cap) {
	char folder[4096], full[8192];
	char **all;
	int count = 0;
	uint64_t out = 0;
	if (n > 4095 || !cap) return 0;
	memcpy(folder, dir, n);
	folder[n] = 0;
	all = SDL_GlobDirectory(folder, "*", 0, &count);
	if (!all) return 0;
	int has_sep = n > 0 && (folder[n - 1] == '/' || folder[n - 1] == '\\');
	for (int i = 0; i < count; i++) {
		SDL_PathInfo info;
		size_t len = strlen(all[i]);
		if (len == 0 || strchr(all[i], '/') || strchr(all[i], '\\') || (len > 4 && !strcmp(all[i] + len - 4, ".new"))) continue;
		SDL_snprintf(full, sizeof full, has_sep ? "%s%s" : "%s/%s", folder, all[i]);
		if (!SDL_GetPathInfo(full, &info) || info.type != SDL_PATHTYPE_FILE) continue;
		if (out + len + 1 > cap) break;
		memcpy(to + out, all[i], len);
		out += len;
		to[out++] = '\n';
	}
	SDL_free(all);
	return out;
}

/* GPU pass timer queries (4-deep ring-buffered GL_TIME_ELAPSED with wall-clock fallback) and OS memory stats. */
#define MAX_GPU_PASSES 16
#define GPU_QUERY_RING 4
#ifdef _WIN32
#define B2D_GL_CALL __stdcall
#else
#define B2D_GL_CALL
#endif
typedef void (B2D_GL_CALL *fn_gl_gen_queries)(int, unsigned *);
typedef void (B2D_GL_CALL *fn_gl_begin_query)(unsigned, unsigned);
typedef void (B2D_GL_CALL *fn_gl_end_query)(unsigned);
typedef void (B2D_GL_CALL *fn_gl_get_query_iv)(unsigned, unsigned, int *);
typedef void (B2D_GL_CALL *fn_gl_get_query_ui64v)(unsigned, unsigned, uint64_t *);

static struct {
	int tried, has_gl, active_slot;
	fn_gl_gen_queries gen;
	fn_gl_begin_query begin;
	fn_gl_end_query end;
	fn_gl_get_query_iv get_iv;
	fn_gl_get_query_ui64v get_ui64v;
	unsigned q[MAX_GPU_PASSES][GPU_QUERY_RING];
	int head[MAX_GPU_PASSES];
	int issued[MAX_GPU_PASSES][GPU_QUERY_RING];
	int gl_active[MAX_GPU_PASSES];
	uint64_t cpu_start[MAX_GPU_PASSES];
	float last_ms[MAX_GPU_PASSES];
} gpu_timer;

static void gpu_timer_reset(void) {
	memset(&gpu_timer, 0, sizeof gpu_timer);
	gpu_timer.active_slot = -1;
}

static void gpu_timer_init(void) {
	if (gpu_timer.tried) return;
	gpu_timer.tried = 1;
	gpu_timer.active_slot = -1;
	const char *ver = (const char *)glGetString(0x1F02 /* GL_VERSION */);
	int is_es = ver && strstr(ver, "OpenGL ES") != 0;
	if (is_es && !SDL_GL_ExtensionSupported("GL_EXT_disjoint_timer_query")) {
		gpu_timer.has_gl = 0;
		return;
	}
	gpu_timer.gen = (fn_gl_gen_queries)SDL_GL_GetProcAddress("glGenQueries");
	gpu_timer.begin = (fn_gl_begin_query)SDL_GL_GetProcAddress("glBeginQuery");
	gpu_timer.end = (fn_gl_end_query)SDL_GL_GetProcAddress("glEndQuery");
	gpu_timer.get_iv = (fn_gl_get_query_iv)SDL_GL_GetProcAddress("glGetQueryObjectiv");
	gpu_timer.get_ui64v = (fn_gl_get_query_ui64v)SDL_GL_GetProcAddress("glGetQueryObjectui64v");
	if (!gpu_timer.get_ui64v) gpu_timer.get_ui64v = (fn_gl_get_query_ui64v)SDL_GL_GetProcAddress("glGetQueryObjectui64vEXT");
	gpu_timer.has_gl = gpu_timer.gen && gpu_timer.begin && gpu_timer.end && gpu_timer.get_iv && gpu_timer.get_ui64v;
}

void b2d_gpu_pass_begin(int slot) {
	if (slot < 0 || slot >= MAX_GPU_PASSES) return;
	gpu_timer_init();
	gpu_timer.cpu_start[slot] = SDL_GetTicksNS();
	gpu_timer.gl_active[slot] = 0;
	if (gpu_timer.has_gl && gpu_timer.active_slot < 0) {
		if (!gpu_timer.q[slot][0]) gpu_timer.gen(GPU_QUERY_RING, gpu_timer.q[slot]);
		int h = gpu_timer.head[slot];
		int oldest = (h + 1) % GPU_QUERY_RING;
		if (gpu_timer.issued[slot][oldest] && gpu_timer.q[slot][oldest]) {
			int avail = 0;
			gpu_timer.get_iv(gpu_timer.q[slot][oldest], 0x8867 /* GL_QUERY_RESULT_AVAILABLE */, &avail);
			if (avail) {
				uint64_t ns = 0;
				gpu_timer.get_ui64v(gpu_timer.q[slot][oldest], 0x8866 /* GL_QUERY_RESULT */, &ns);
				gpu_timer.last_ms[slot] = (float)((double)ns / 1000000.0);
				gpu_timer.issued[slot][oldest] = 0;
			}
		}
		if (gpu_timer.q[slot][h]) {
			gpu_timer.begin(0x88BF /* GL_TIME_ELAPSED */, gpu_timer.q[slot][h]);
			gpu_timer.active_slot = slot;
			gpu_timer.gl_active[slot] = 1;
		}
	}
}

void b2d_gpu_pass_end(int slot) {
	if (slot < 0 || slot >= MAX_GPU_PASSES) return;
	uint64_t elapsed_ns = SDL_GetTicksNS() - gpu_timer.cpu_start[slot];
	if (gpu_timer.has_gl && gpu_timer.gl_active[slot] && gpu_timer.active_slot == slot) {
		int h = gpu_timer.head[slot];
		gpu_timer.end(0x88BF /* GL_TIME_ELAPSED */);
		gpu_timer.issued[slot][h] = 1;
		gpu_timer.head[slot] = (h + 1) % GPU_QUERY_RING;
		gpu_timer.gl_active[slot] = 0;
		gpu_timer.active_slot = -1;
		if (gpu_timer.last_ms[slot] == 0.0f) gpu_timer.last_ms[slot] = (float)((double)elapsed_ns / 1000000.0);
	} else {
		gpu_timer.last_ms[slot] = (float)((double)elapsed_ns / 1000000.0);
	}
}

float b2d_gpu_pass_ms(int slot) {
	if (slot < 0 || slot >= MAX_GPU_PASSES) return 0.0f;
	return gpu_timer.last_ms[slot];
}

#if defined(__linux__) && !defined(__ANDROID__)
#include <malloc.h>
#include <stdio.h>
#include <unistd.h>
#elif defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

void b2d_mem_stats(uint64_t *rss_bytes, uint64_t *heap_bytes, uint64_t *os_allocs) {
	*rss_bytes = 0;
	*heap_bytes = 0;
	*os_allocs = 0;
#if defined(__linux__) && !defined(__ANDROID__)
	FILE *f = fopen("/proc/self/statm", "r");
	if (f) {
		unsigned long sz = 0, rss = 0;
		if (fscanf(f, "%lu %lu", &sz, &rss) == 2) {
			long pg = sysconf(_SC_PAGESIZE);
			if (pg > 0) *rss_bytes = (uint64_t)rss * (uint64_t)pg;
		}
		fclose(f);
	}
#if defined(__GLIBC__)
	struct mallinfo2 mi = mallinfo2();
	*heap_bytes = (uint64_t)mi.uordblks;
	*os_allocs = (uint64_t)(mi.ordblks + mi.hblks);
#endif
#elif defined(_WIN32)
	typedef struct {
		DWORD cb;
		DWORD PageFaultCount;
		SIZE_T PeakWorkingSetSize;
		SIZE_T WorkingSetSize;
		SIZE_T QuotaPeakPagedPoolUsage;
		SIZE_T QuotaPagedPoolUsage;
		SIZE_T QuotaPeakNonPagedPoolUsage;
		SIZE_T QuotaNonPagedPoolUsage;
		SIZE_T PagefileUsage;
		SIZE_T PeakPagefileUsage;
	} B2D_PMC;
	typedef BOOL (WINAPI *fn_gpmi)(HANDLE, B2D_PMC *, DWORD);
	HMODULE k32 = GetModuleHandleA("kernel32.dll");
	fn_gpmi fn = k32 ? (fn_gpmi)GetProcAddress(k32, "K32GetProcessMemoryInfo") : 0;
	if (fn) {
		B2D_PMC pmc = { 0 };
		pmc.cb = sizeof pmc;
		if (fn(GetCurrentProcess(), &pmc, sizeof pmc)) {
			*rss_bytes = (uint64_t)pmc.WorkingSetSize;
			*heap_bytes = (uint64_t)pmc.PagefileUsage;
		}
	}
#endif
}

/* B2D_SHOT=60:picture.png asks for a picture of frame 60. Returns the length of the path. */
uint64_t b2d_shot(char *to, size_t cap, unsigned *frame) {
	const char *s = SDL_getenv("B2D_SHOT");
	const char *path = s ? strchr(s, ':') : 0;
	if (!path || !path[1]) return 0;
	*frame = (unsigned)SDL_atoi(s);
	return give(path + 1, to, cap);
}

/* B2D_SIZE=1920x1080 opens the window in another size than the game asks for. */
void b2d_size(int *w, int *h) {
	const char *s = SDL_getenv("B2D_SIZE");
	const char *x = s ? strchr(s, 'x') : 0;
	int a = x ? SDL_atoi(s) : 0, b = x ? SDL_atoi(x + 1) : 0;
	if (a < 16 || b < 16 || a > 16384 || b > 16384) return;
	*w = a;
	*h = b;
}

/* B2D_FILM=600:film.y4m writes the first 600 pictures to a file or a pipe, as video that every tool reads. */
static SDL_IOStream *film;
extern int b2d_share_on(void);
unsigned b2d_film(int w, int h) {
	const char *s = SDL_getenv("B2D_FILM");
	const char *path = s ? strchr(s, ':') : 0;
	int n = path && path[1] ? SDL_atoi(s) : 0;
	/* A game that somebody plays keeps its clock, and a film has even steps. */
	if (n < 1 || b2d_share_on()) return 0;
	film = SDL_IOFromFile(path + 1, "wb");
	if (!film) return 0;
	SDL_IOprintf(film, "YUV4MPEG2 W%d H%d F60:1 Ip A1:1 C444\n", w, h);
	return (unsigned)n;
}
/* B2D_THINGS=1 writes the things of the game into the film: ` XPink%20slime=410,220,96,88` in the line `FRAME` of each
   picture. That is a comment of the format. Many tools take only short lines, so it needs the setting. */
static char *things;
static size_t things_n, things_room;
int b2d_tells(void) {
	const char *s = SDL_getenv("B2D_THINGS");
	return (film || b2d_share_on()) && s && *s && strcmp(s, "0");
}
/* A name in the line of a picture: `%20` stands for a space. It takes up to 3 bytes for each byte. Returns the end. */
char *b2d_escape(char *to, const unsigned char *name, size_t n) {
	static const char hex[] = "0123456789ABCDEF";
	for (size_t i = 0; i < n; i++) {
		unsigned char c = name[i];
		if (c > ' ' && c < 127 && c != '%' && c != '=' && c != '\'') {
			*to++ = (char)c;
			continue;
		}
		*to++ = '%';
		*to++ = hex[c >> 4];
		*to++ = hex[c & 15];
	}
	return to;
}
void b2d_thing(const unsigned char *name, size_t n, float x, float y, float w, float h) {
	char *to;
	/* Each byte of the name takes up to 3, and the numbers take less than 60. */
	size_t want = things_n + n * 3 + 60;
	if (n < 1 || n > 200) return;
	if (want > things_room) {
		if (!(to = SDL_realloc(things, want * 2))) return;
		things = to;
		things_room = want * 2;
	}
	to = things + things_n;
	*to++ = ' ';
	*to++ = 'X';
	to = b2d_escape(to, name, n);
	to += SDL_snprintf(to, 56, "=%d,%d,%d,%d", (int)SDL_lroundf(x), (int)SDL_lroundf(y), (int)SDL_lroundf(w), (int)SDL_lroundf(h));
	things_n = (size_t)(to - things);
}
/* The things since the last picture, for a picture that goes to another program without a film. */
int b2d_things_to(SDL_IOStream *to) { return !things_n || SDL_WriteIO(to, things, things_n) == things_n; }
void b2d_things_clear(void) { things_n = 0; }
int b2d_tunes_to(SDL_IOStream *film);
/* The rows come from the bottom to the top, with 4 bytes for each pixel. Returns 0 when nobody reads any more. */
int b2d_film_add(const unsigned char *from, size_t size, int w, int h) {
	size_t n = (size_t)w * h;
	unsigned char *to, *y, *u, *v;
	int ok;
	if (!film || w < 1 || h < 1 || size < n * 4 || !(to = SDL_malloc(n * 3))) return 0;
	y = to;
	u = to + n;
	v = u + n;
	for (int row = h - 1; row >= 0; row--) {
		const unsigned char *p = from + (size_t)row * w * 4;
		for (int x = 0; x < w; x++) {
			/* The colours of HD video, BT.709. */
			int r = p[x * 4], g = p[x * 4 + 1], b = p[x * 4 + 2];
			y[x] = (unsigned char)((11966 * r + 40254 * g + 4064 * b + 1081344) >> 16);
			u[x] = (unsigned char)((-6596 * r - 22189 * g + 28785 * b + 8421376) >> 16);
			v[x] = (unsigned char)((28785 * r - 26145 * g - 2640 * b + 8421376) >> 16);
		}
		y += w;
		u += w;
		v += w;
	}
	ok = SDL_WriteIO(film, "FRAME", 5) == 5 && (!things_n || SDL_WriteIO(film, things, things_n) == things_n) && (!b2d_tells() || b2d_tunes_to(film)) && SDL_WriteIO(film, "\n", 1) == 1 && SDL_WriteIO(film, to, n * 3) == n * 3;
	things_n = 0;
	SDL_free(to);
	return ok;
}
void b2d_film_end(void) {
	if (film) SDL_CloseIO(film);
	film = 0;
	SDL_free(things);
	things = 0;
	things_n = things_room = 0;
}

/* OpenGL ES: change a part of a texture that the GPU may still read.
   A tile-based driver such as Panfrost then copies the whole texture first, which can take longer than ten frames.
   So all new pixels of a frame go to one texture that is free, and the GPU draws them to their places. */
extern void glGetIntegerv(GLenum, int *);
extern void glGenTextures(int, unsigned *);
extern void glBindTexture(GLenum, unsigned);
extern void glActiveTexture(GLenum);
extern void glTexStorage2D(GLenum, int, GLenum, int, int);
extern void glTexSubImage2D(GLenum, int, int, int, int, int, GLenum, GLenum, const void *);
extern void glTexParameteri(GLenum, GLenum, int);
extern void glGenFramebuffers(int, unsigned *);
extern void glBindFramebuffer(GLenum, unsigned);
extern void glFramebufferTexture2D(GLenum, GLenum, GLenum, unsigned, int);
extern void glGenVertexArrays(int, unsigned *);
extern void glBindVertexArray(unsigned);
extern GLenum glCreateProgram(void);
extern void glAttachShader(GLenum, GLenum);
extern void glUseProgram(GLenum);
extern void glViewport(int, int, int, int);
extern void glEnable(GLenum);
extern void glDisable(GLenum);
extern unsigned char glIsEnabled(GLenum);
extern void glUniform4iv(int, int, const int *);
#define CRATE 1024
#define PUTS 128
typedef struct { unsigned id; uint64_t used; } Crate;
/* The new pixels of a frame wait in one large picture. Each of them has its texture, its place there and its place in the picture. */
static struct {
	Crate *all; int n; uint64_t frame;
	unsigned program, fbo, vao;
	unsigned char *mixed; int x, y, row, wide;
	struct { unsigned tex; int x, y, w, h, fx, fy; } puts[PUTS]; int many;
} crates;
extern void glPixelStorei(GLenum, int);
extern void glDrawArraysInstanced(GLenum, int, int, int);
void b2d_crates_frame(void) { crates.frame++; }
static GLenum part_of(GLenum kind, const char *src) {
	GLenum s = glCreateShader(kind);
	glShaderSource(s, 1, &src, 0);
	glCompileShader(s);
	return s;
}
/* Copy all pixels that wait to their textures. */
void b2d_put_all(void) {
	int program, vao, fbo, view[4], scissor, rows = crates.y + crates.row;
	Crate *c = 0;
	if (!crates.many) return;
	scissor = glIsEnabled(0x0C11);
	glGetIntegerv(0x8B8D, &program);
	glGetIntegerv(0x85B5, &vao);
	glGetIntegerv(0x8CA6, &fbo);
	glGetIntegerv(0x0BA2, view);
	if (!crates.program) {
		crates.program = glCreateProgram();
		glAttachShader(crates.program, part_of(0x8B31, "#version 310 es\nprecision highp float; precision highp int;\n"
			"layout(location = 0) uniform ivec4 box; layout(location = 1) uniform ivec4 one[128];\n"
			"flat out ivec2 shift;\n"
			"void main() { ivec4 a = one[gl_InstanceID * 2]; shift = one[gl_InstanceID * 2 + 1].xy - a.xy;\n"
			"vec2 p = vec2(a.xy - box.xy) + vec2(a.zw) * vec2(gl_VertexID & 1, gl_VertexID >> 1); gl_Position = vec4(p / vec2(box.zw) * 2.0 - 1.0, 0.0, 1.0); }\n"));
		/* Colours are kept multiplied by their alpha, so that edges stay clean. */
		glAttachShader(crates.program, part_of(0x8B30, "#version 310 es\nprecision highp float; precision highp int;\n"
			"layout(binding = 16) uniform sampler2D from; flat in ivec2 shift; layout(location = 0) out vec4 result;\n"
			"void main() { vec4 c = texelFetch(from, ivec2(gl_FragCoord.xy) + shift, 0); result = vec4(c.rgb * c.a, c.a); }\n"));
		glLinkProgram(crates.program);
		glGenFramebuffers(1, &crates.fbo);
		glGenVertexArrays(1, &crates.vao);
	}
	glActiveTexture(0x84C0 + 16);
	/* A tile-based driver copies a texture that the GPU still reads, so take one that no frame of the last ones used. */
	for (int i = 0; i < crates.n && !c; i++) if (crates.all[i].used + 3 <= crates.frame) c = &crates.all[i];
	if (!c) {
		crates.all = SDL_realloc(crates.all, sizeof(Crate) * (size_t)(crates.n + 1));
		c = &crates.all[crates.n++];
		glGenTextures(1, &c->id);
		glBindTexture(0x0DE1, c->id);
		glTexStorage2D(0x0DE1, 1, 0x8058, CRATE, CRATE);
		glTexParameteri(0x0DE1, 0x2801, 0x2600);
		glTexParameteri(0x0DE1, 0x2800, 0x2600);
	} else glBindTexture(0x0DE1, c->id);
	c->used = crates.frame;
	glPixelStorei(0x0CF2, CRATE);
	glTexSubImage2D(0x0DE1, 0, 0, 0, crates.wide, rows, 0x1908, 0x1401, crates.mixed);
	glPixelStorei(0x0CF2, 0);
	glBindFramebuffer(0x8D40, crates.fbo);
	glUseProgram(crates.program);
	glBindVertexArray(crates.vao);
	glDisable(0x0BE2);
	if (scissor) glDisable(0x0C11);
	for (int i = 0; i < crates.many; i++) {
		/* All parts of one texture go together. Only the tiles around them count for the GPU. */
		unsigned tex = crates.puts[i].tex;
		int one[256 * 2], n = 0, x0 = 1 << 20, y0 = 1 << 20, x1 = 0, y1 = 0, box[4];
		if (!tex) continue;
		for (int k = i; k < crates.many && n < 64; k++) if (crates.puts[k].tex == tex) {
			int x = crates.puts[k].x, y = crates.puts[k].y, w = crates.puts[k].w, h = crates.puts[k].h, *o = one + n++ * 8;
			o[0] = x; o[1] = y; o[2] = w; o[3] = h; o[4] = crates.puts[k].fx; o[5] = crates.puts[k].fy; o[6] = o[7] = 0;
			if (x < x0) x0 = x;
			if (y < y0) y0 = y;
			if (x + w > x1) x1 = x + w;
			if (y + h > y1) y1 = y + h;
			crates.puts[k].tex = 0;
		}
		i--;
		box[0] = x0; box[1] = y0; box[2] = x1 - x0; box[3] = y1 - y0;
		glFramebufferTexture2D(0x8D40, 0x8CE0, 0x0DE1, tex, 0);
		glViewport(x0, y0, box[2], box[3]);
		glUniform4iv(0, 1, box);
		glUniform4iv(1, n * 2, one);
		glDrawArraysInstanced(5, 0, 4, n);
	}
	crates.many = crates.x = crates.y = crates.row = crates.wide = 0;
	if (scissor) glEnable(0x0C11);
	glEnable(0x0BE2);
	glBindVertexArray((unsigned)vao);
	glUseProgram((unsigned)program);
	glBindFramebuffer(0x8D40, (unsigned)fbo);
	glViewport(view[0], view[1], view[2], view[3]);
}
/* Pixels of 4 bytes, or of 1 byte for a texture with one channel. They wait until the next draw. */
void b2d_put(unsigned tex, int x, int y, int w, int h, int bytes, const unsigned char *pixels) {
	if (!crates.mixed) crates.mixed = SDL_malloc(CRATE * CRATE * 4);
	if (crates.x + w > CRATE) { crates.y += crates.row; crates.x = crates.row = 0; }
	if (crates.y + h > CRATE || crates.many == PUTS) b2d_put_all();
	for (int k = 0; k < h; k++) {
		unsigned char *to = crates.mixed + ((size_t)(crates.y + k) * CRATE + (size_t)crates.x) * 4;
		if (bytes == 4) memcpy(to, pixels + (size_t)k * (size_t)w * 4, (size_t)w * 4);
		else for (int i = 0; i < w; i++) { to[i * 4] = to[i * 4 + 1] = to[i * 4 + 2] = pixels[(size_t)k * (size_t)w + (size_t)i]; to[i * 4 + 3] = 255; }
	}
	crates.puts[crates.many].tex = tex;
	crates.puts[crates.many].x = x; crates.puts[crates.many].y = y; crates.puts[crates.many].w = w; crates.puts[crates.many].h = h;
	crates.puts[crates.many].fx = crates.x; crates.puts[crates.many++].fy = crates.y;
	crates.x += w;
	if (h > crates.row) crates.row = h;
	if (crates.x > crates.wide) crates.wide = crates.x;
}

/* OpenGL ES: the short programs of shaders.blood. They are made when a batch first needs them. */
extern void glProgramUniform1i(GLenum, int, int);
extern void glProgramUniform4f(GLenum, int, float, float, float, float);
extern void glProgramUniform4fv(GLenum, int, int, const float *);
extern void glBlendFunc(GLenum, GLenum);
extern void glBindVertexBuffer(GLenum, GLenum, int64_t, int);
typedef struct { unsigned full, id[12]; int one[12], old[12]; char *vertex, *pixel; float values[128]; int version, sharp; } Light;
static struct { Light *all; int n; float view[4]; } lights;
void b2d_light(unsigned full, const char *vertex, size_t nv, const char *pixel, size_t np, int sharp) {
	Light *l;
	lights.all = SDL_realloc(lights.all, sizeof(Light) * (size_t)(lights.n + 1));
	l = &lights.all[lights.n++];
	memset(l, 0, sizeof *l);
	l->full = full;
	l->sharp = sharp;
	l->version = 1;
	l->vertex = SDL_strndup(vertex, nv);
	l->pixel = SDL_strndup(pixel, np);
}
extern void glDeleteProgram(GLenum);
void b2d_light_done(unsigned full) {
	for (int k = 0; k < lights.n; k++) if (lights.all[k].full == full) {
		for (int i = 0; i < 12; i++) if (lights.all[k].id[i]) glDeleteProgram(lights.all[k].id[i]);
		SDL_free(lights.all[k].vertex);
		SDL_free(lights.all[k].pixel);
		lights.all[k] = lights.all[--lights.n];
		return;
	}
}
void b2d_light_view(float x, float y, float z, float w) { lights.view[0] = x; lights.view[1] = y; lights.view[2] = z; lights.view[3] = w; }
void b2d_light_value(unsigned full, int i, float x, float y, float z, float w) {
	for (int k = 0; k < lights.n; k++) if (lights.all[k].full == full) {
		float *v = lights.all[k].values + i * 4;
		v[0] = x; v[1] = y; v[2] = z; v[3] = w;
		lights.all[k].version++;
	}
}
/* Mali chips of the Bifrost kind read a texture by its number, and all pixels of a group are of one quad. */
static int by_number(void) {
	static int yes = -1;
	if (yes < 0) {
		const char *name = (const char *)glGetString(0x1F01), *more = (const char *)glGetString(0x1F03);
		static const char *all[] = { "Mali-G31", "Mali-G51", "Mali-G52", "Mali-G71", "Mali-G72", "Mali-G76" };
		yes = 0;
		if (name && more && strstr(more, "GL_EXT_gpu_shader5")) for (int i = 0; i < 6; i++) if (strstr(name, all[i])) yes = 1;
	}
	return yes;
}
/* The window closes: its programs and textures go with it. A game that opens again must make new ones. */
void b2d_forget(void) {
	for (int k = 0; k < lights.n; k++) { SDL_free(lights.all[k].vertex); SDL_free(lights.all[k].pixel); }
	SDL_free(lights.all);
	memset(&lights, 0, sizeof lights);
	SDL_free(crates.all);
	SDL_free(crates.mixed);
	memset(&crates, 0, sizeof crates);
	b2d_audio_filter(0.0f);
	b2d_audio_reverb(0, 1.6f, 0.35f, 0.4f);
	b2d_audio_delay(0, 0.0f, 0.0f, 0.0f);
	gpu_timer_reset();
}
static GLenum light_part(GLenum kind, const char *src, int slots, int sharp, int multiply, int shapes) {
	GLenum s = glCreateShader(kind);
	char head[192];
	const char *all[2] = { head, src };
	int ok = 0;
	SDL_snprintf(head, sizeof head, "#version 310 es\n#define SLOTS %d\n%s%s%s%s", slots, sharp ? "#define SHARP\n" : "", multiply ? "#define MULTIPLY\n" : "",
		shapes ? "#define SHAPES\n" : "", by_number() ? "#define BY_NUMBER\n" : "");
	glShaderSource(s, 2, all, 0);
	glCompileShader(s);
	glGetShaderiv(s, 0x8B81, &ok);
	if (!ok) { char log[2048]; int n; glGetShaderInfoLog(s, sizeof log, &n, log); SDL_Log("b2d: a short shader: %s", log); }
	return s;
}
/* What a quad needs: 0 only reads images, 1 also draws letters, boxes and circles, and 2 is the full program for triangles and parts of circles.
   The second half of a quad belongs to the first one. */
static int need_of(const unsigned *q, int last) {
	unsigned kind = (q[9] >> 8) & 255;
	return kind == 9 ? last : kind == 0 || kind == 8 ? 0 : kind < 6 ? 1 : 2;
}
/* The pixels of a quad, about. */
static float area_of(const unsigned *q) {
	const float *f = (const float *)q;
	unsigned kind = (q[9] >> 8) & 255;
	float a;
	if (kind == 9) return 0;
	if (kind == 8) a = ((f[4] - f[0]) * (f[11] - f[3]) - (f[5] - f[1]) * (f[10] - f[2])) * 0.5f;
	else if (q[9] & 0x20000) a = f[1] * f[3]; /* An image that is not turned yet: its angle, its width, its anchor and its height. */
	else a = f[0] * f[3] - f[1] * f[2];
	return a < 0 ? -a : a;
}
static void draw_run(Light *l, unsigned full, unsigned buffer, const unsigned *q, uint64_t first, uint64_t n, int need, int multiply) {
	unsigned any = 0, all = ~0u, id = 0;
	if (l && need < 2) {
		int one, v;
		for (uint64_t i = 0; i < n; i++) {
			unsigned w = q[i * 10 + 9], kind = (w >> 8) & 255;
			if (kind == 0 || kind == 1 || kind == 8) { any |= w & 255; all &= w & 255; }
		}
		if (all == ~0u) all = any;
		one = any == all;
		v = (one ? 0 : any < 4 && !by_number() ? 1 : 2) + multiply * 3 + need * 6;
		if (!l->id[v]) {
			int ok = 0;
			l->id[v] = glCreateProgram();
			glAttachShader(l->id[v], light_part(0x8B31, l->vertex, 1, 0, 0, need));
			glAttachShader(l->id[v], light_part(0x8B30, l->pixel, one ? 1 : any < 4 && !by_number() ? 4 : 16, l->sharp, multiply, need));
			glLinkProgram(l->id[v]);
			glGetProgramiv(l->id[v], 0x8B82, &ok);
			if (!ok) l->full = 0;
			l->one[v] = -1;
		}
		if (l->full) {
			id = l->id[v];
			if (l->version > 1 && l->old[v] != l->version) { glProgramUniform4fv(id, 32, 32, l->values); l->old[v] = l->version; }
			glProgramUniform4f(id, 0, lights.view[0], lights.view[1], lights.view[2], lights.view[3]);
			if (one && l->one[v] != (int)any) { glProgramUniform1i(id, 1, (int)any); l->one[v] = (int)any; }
		}
	}
	glBindVertexBuffer(0, buffer, (int64_t)first * 40, 40);
	if (id) { glUseProgram(id); if (multiply) glBlendFunc(0x0306, 0); }
	glDrawArraysInstanced(5, 0, 4, (int)n);
	if (id) { glUseProgram(full); if (multiply) glBlendFunc(0x0306, 0x0303); }
}
/* A part of a batch gets a program of its own when it covers this many pixels. Below that, one more draw call costs more than it saves. */
#define WORTH 6000.0f
/* Draw `n` quads of 40 bytes that are in the ring from number `first`. */
void b2d_draw_es(unsigned full, unsigned buffer, const char *ring, uint64_t first, uint64_t n, unsigned blend) {
	const unsigned *q = (const unsigned *)(ring + first * 40);
	int multiply = blend == 0x3060303;
	Light *l = 0;
	for (int k = 0; k < lights.n && !l; k++) if (lights.all[k].full == full) l = &lights.all[k];
	b2d_put_all();
	b2d_send(ring, first * 40, n * 40);
	if (!l) { draw_run(0, full, buffer, q, first, n, 2, multiply); return; }
	for (uint64_t at = 0; at < n;) {
		int need = need_of(q + at * 10, 0);
		float size = area_of(q + at * 10);
		uint64_t end = at + 1;
		while (end < n) {
			int next = need_of(q + end * 10, need);
			if (next > need) {
				if (size >= WORTH) break;
				need = next;
			} else if (next < need) {
				/* Look how much of the picture the simple quads cover before the next one that needs more. */
				uint64_t to = end;
				float more = 0;
				for (int k = next; to < n && more < WORTH; to++) { k = need_of(q + to * 10, k); if (k >= need) break; more += area_of(q + to * 10); }
				if (more >= WORTH) break;
				size += more;
				end = to;
				continue;
			}
			size += area_of(q + end * 10);
			end++;
		}
		draw_run(l, full, buffer, q + at * 10, first + at, end - at, need, multiply);
		at = end;
	}
}
