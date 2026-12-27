/* What only Android needs. On other systems this file is almost empty. */
#include <SDL3/SDL.h>
#ifdef __ANDROID__
#include <android/log.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

/* OpenGL ES 3.1 does not have this, and b2d calls it only with OpenGL 4.5. */
void glBufferStorage(unsigned kind, long n, const void *data, unsigned flags) { (void)kind; (void)n; (void)data; (void)flags; }

/* An app has no terminal. What the game writes goes to the log of the device: `adb logcat -s b2d`. */
static int tube[2];
static void *listen_to(void *no) {
	char line[1000];
	size_t have = 0;
	ssize_t got;
	(void)no;
	while ((got = read(tube[0], line + have, sizeof line - 1 - have)) > 0) {
		char *end;
		have += (size_t)got;
		line[have] = 0;
		while ((end = strchr(line, '\n')) || have == sizeof line - 1) {
			if (end) *end = 0;
			__android_log_write(ANDROID_LOG_INFO, "b2d", line);
			if (!end) { have = 0; break; }
			have -= (size_t)(end + 1 - line);
			memmove(line, end + 1, have + 1);
		}
	}
	return 0;
}
__attribute__((constructor)) static void open_log(void) {
	pthread_t t;
	if (pipe(tube)) return;
	setvbuf(stdout, 0, _IOLBF, 0);
	setvbuf(stderr, 0, _IONBF, 0);
	dup2(tube[1], 1);
	dup2(tube[1], 2);
	if (!pthread_create(&t, 0, listen_to, 0)) pthread_detach(t);
}
#endif

int b2d_phone(void) {
#ifdef __ANDROID__
	return 1;
#else
	return 0;
#endif
}

/* Before the first window. b2d itself decides which finger is the mouse. */
void b2d_begin(void) {
	SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
	SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
	/* The button Back arrives as a key, see b2d_poll. */
	SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
}
/* The screen turns with the device, but a wide game stays wide and a high one stays high. */
void b2d_turn_with(int wide) {
	SDL_SetHint(SDL_HINT_ORIENTATIONS, wide ? "LandscapeLeft LandscapeRight" : "Portrait PortraitUpsideDown");
}

/* The pixels of 1/160 inch: thumbs have the same size on every screen. */
float b2d_thumb(unsigned long window) {
	float k = SDL_GetWindowDisplayScale((SDL_Window *)window);
	return k > 0 ? k : 1;
}
/* The part of the window without a camera hole or round corners, in pixels: x, y, width and height. */
void b2d_safe(unsigned long window, float *x, float *y, float *w, float *h) {
	float k = SDL_GetWindowPixelDensity((SDL_Window *)window);
	SDL_Rect r;
	if (k <= 0) k = 1;
	if (!SDL_GetWindowSafeArea((SDL_Window *)window, &r)) {
		r.x = r.y = 0;
		SDL_GetWindowSize((SDL_Window *)window, &r.w, &r.h);
	}
	*x = (float)r.x * k;
	*y = (float)r.y * k;
	*w = (float)r.w * k;
	*h = (float)r.h * k;
}

/* Shake the device itself. */
int b2d_shake(float strength, unsigned ms) {
	static SDL_Haptic *it;
	static int looked;
	if (!looked) {
		int n = 0;
		SDL_HapticID *all;
		looked = 1;
		if (SDL_InitSubSystem(SDL_INIT_HAPTIC) && (all = SDL_GetHaptics(&n))) {
			if (n) it = SDL_OpenHaptic(all[0]);
			SDL_free(all);
			if (it && !SDL_InitHapticRumble(it)) it = 0;
		}
	}
	return it && SDL_PlayHapticRumble(it, strength, ms);
}
