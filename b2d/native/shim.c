/* The few things that need raw memory: b2d's own code has none. */
#include <SDL3/SDL.h>
#include <immintrin.h>
#include <string.h>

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

/* Copy to memory that the GPU reads, past the cache. Whole blocks of 64 bytes; `to` is aligned to 32. */
__attribute__((target("avx2"))) void b2d_stream(char *to, const char *from, unsigned long n) {
	for (unsigned long i = 0; i < n; i += 64) {
		_mm256_stream_si256((__m256i *)(to + i), _mm256_loadu_si256((const __m256i *)(from + i)));
		_mm256_stream_si256((__m256i *)(to + i + 32), _mm256_loadu_si256((const __m256i *)(from + i + 32)));
	}
	_mm_sfence();
}

/* Compile one stage. Returns 0 and a message in `log` if it fails. */
unsigned b2d_shader(GLenum kind, const char *src, unsigned long n, char *log, unsigned long cap, int *len) {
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

int b2d_link(GLenum p, char *log, unsigned long cap, int *len) {
	int ok = 0;
	glLinkProgram(p);
	glGetProgramiv(p, 0x8B82, &ok);
	*len = 0;
	if (!ok) glGetProgramInfoLog(p, (int)cap, len, log);
	return ok;
}

/* Text that a library keeps, copied out. Returns its length. */
static unsigned long give(const char *s, char *to, unsigned long cap) {
	unsigned long n = s ? strlen(s) : 0;
	if (n > cap) n = cap;
	memcpy(to, s ? s : "", n);
	return n;
}
unsigned long b2d_sdl_error(char *to, unsigned long cap) { return give(SDL_GetError(), to, cap); }
unsigned long b2d_gl_name(GLenum what, char *to, unsigned long cap) { return give((const char *)glGetString(what), to, cap); }

unsigned long b2d_window(const char *title, unsigned long n, int w, int h, unsigned long flags) {
	char name[256];
	if (n > 255) n = 255;
	memcpy(name, title, n);
	name[n] = 0;
	return (unsigned long)SDL_CreateWindow(name, w, h, flags);
}
int b2d_retitle(unsigned long window, const char *title, unsigned long n) {
	char name[256];
	if (n > 255) n = 255;
	memcpy(name, title, n);
	name[n] = 0;
	return SDL_SetWindowTitle((SDL_Window *)window, name);
}

/* A whole file. The caller gives it back with b2d_file_done. */
unsigned long b2d_file(const char *path, unsigned long n, unsigned long *size) {
	char name[4096];
	if (n > 4095) return 0;
	memcpy(name, path, n);
	name[n] = 0;
	return (unsigned long)SDL_LoadFile(name, size);
}
void b2d_file_take(unsigned long file, char *to, unsigned long n) { memcpy(to, (void *)file, n); SDL_free((void *)file); }
int b2d_file_save(const char *path, unsigned long n, const char *data, unsigned long size) {
	char name[4096];
	if (n > 4095) return 0;
	memcpy(name, path, n);
	name[n] = 0;
	return SDL_SaveFile(name, data, size);
}

/* What b2d needs to know of an event. */
typedef struct { unsigned kind, code, down, which; float x, y, dx, dy; } Event;
enum { NOTHING, QUIT, KEY, BUTTON, MOTION, WHEEL, SIZED, FOCUS, PAD, AXIS, PAD_ADDED, PAD_GONE };

int b2d_poll(Event *to) {
	SDL_Event e;
	if (!SDL_PollEvent(&e)) return 0;
	*to = (Event){ 0 };
	switch (e.type) {
	case SDL_EVENT_QUIT: to->kind = QUIT; break;
	case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP:
		if (e.key.repeat) break;
		*to = (Event){ KEY, e.key.scancode, e.key.down, 0 }; break;
	case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP:
		*to = (Event){ BUTTON, e.button.button, e.button.down, 0, e.button.x, e.button.y }; break;
	case SDL_EVENT_MOUSE_MOTION:
		*to = (Event){ MOTION, 0, 0, 0, e.motion.x, e.motion.y, e.motion.xrel, e.motion.yrel }; break;
	case SDL_EVENT_MOUSE_WHEEL: *to = (Event){ WHEEL, 0, 0, 0, e.wheel.x, e.wheel.y }; break;
	case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED: to->kind = SIZED; break;
	case SDL_EVENT_WINDOW_FOCUS_GAINED: *to = (Event){ FOCUS, 0, 1 }; break;
	case SDL_EVENT_WINDOW_FOCUS_LOST: *to = (Event){ FOCUS, 0, 0 }; break;
	case SDL_EVENT_GAMEPAD_BUTTON_DOWN: case SDL_EVENT_GAMEPAD_BUTTON_UP:
		*to = (Event){ PAD, e.gbutton.button, e.gbutton.down, e.gbutton.which }; break;
	case SDL_EVENT_GAMEPAD_AXIS_MOTION:
		*to = (Event){ AXIS, e.gaxis.axis, 0, e.gaxis.which, e.gaxis.value / 32767.0f }; break;
	case SDL_EVENT_GAMEPAD_ADDED: *to = (Event){ PAD_ADDED, 0, 0, e.gdevice.which }; break;
	case SDL_EVENT_GAMEPAD_REMOVED: *to = (Event){ PAD_GONE, 0, 0, e.gdevice.which }; break;
	}
	return 1;
}
