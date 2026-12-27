/* What only Android needs. On other systems this file is almost empty. */
#include <SDL3/SDL.h>
#ifdef __ANDROID__
#include <EGL/egl.h>
#include <android/log.h>
#include <jni.h>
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

/* The frame in which the player leaves has no screen any more, and SDL let the graphics card go. The game can still
 * make images and letters there, so it gets the card back with a screen of one pixel that nobody sees. SDL takes its
 * own screen again when the player comes back. A driver can crash without any screen, so that is no other way. */
void b2d_no_screen(unsigned long context) {
#ifdef __ANDROID__
	static EGLSurface small;
	EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY);
	EGLContext c = (EGLContext)context;
	if (eglGetCurrentContext() != EGL_NO_CONTEXT) return;
	if (!small) {
		const EGLint size[] = { EGL_WIDTH, 1, EGL_HEIGHT, 1, EGL_NONE };
		EGLint want[] = { EGL_CONFIG_ID, 0, EGL_NONE }, n = 0;
		EGLConfig k;
		if (eglQueryContext(d, c, EGL_CONFIG_ID, &want[1]) && eglChooseConfig(d, want, &k, 1, &n) && n) {
			small = eglCreatePbufferSurface(d, k, size);
			if (!small) {
				/* These settings are only for a window. Others with the same colours fit as well. */
				EGLint like[] = { EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_RED_SIZE, 0, EGL_GREEN_SIZE, 0,
					EGL_BLUE_SIZE, 0, EGL_ALPHA_SIZE, 0, EGL_DEPTH_SIZE, 0, EGL_STENCIL_SIZE, 0, EGL_NONE };
				for (int i = 4; like[i] != EGL_NONE; i += 2) eglGetConfigAttrib(d, k, like[i], &like[i + 1]);
				if (eglChooseConfig(d, like, &k, 1, &n) && n) small = eglCreatePbufferSurface(d, k, size);
			}
		}
	}
	if (!small || !eglMakeCurrent(d, small, small, c)) SDL_Log("b2d: no graphics card in the last frame (%x)", eglGetError());
#else
	(void)context;
#endif
}

int b2d_phone(void) {
#ifdef __ANDROID__
	return 1;
#else
	return 0;
#endif
}

/* SDL does not queue the news that the player leaves. It tells this function, and holds the program in the call after. */
static SDL_AtomicInt left;
static bool SDLCALL on_leave(void *no, SDL_Event *e) {
	(void)no;
	if (e->type == SDL_EVENT_WILL_ENTER_BACKGROUND) SDL_SetAtomicInt(&left, 1);
	return true;
}
int b2d_left(void) { return SDL_SetAtomicInt(&left, 0); }

/* Before the first window. b2d itself decides which finger is the mouse. */
void b2d_begin(void) {
	SDL_AddEventWatch(on_leave, 0);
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
#ifdef __ANDROID__
/* The number that a method without words gives, or 0. */
static int ask(JNIEnv *j, jobject of, const char *name) {
	jclass kind = (*j)->GetObjectClass(j, of);
	jmethodID m = (*j)->GetMethodID(j, kind, name, "()I");
	int n = m ? (*j)->CallIntMethod(j, of, m) : 0;
	if ((*j)->ExceptionCheck(j)) { (*j)->ExceptionClear(j); n = 0; }
	return n > 0 ? n : 0;
}
static jobject get(JNIEnv *j, jobject of, const char *name, const char *form) {
	jobject o = 0;
	jmethodID m = of ? (*j)->GetMethodID(j, (*j)->GetObjectClass(j, of), name, form) : 0;
	if (m) o = (*j)->CallObjectMethod(j, of, m);
	if ((*j)->ExceptionCheck(j)) { (*j)->ExceptionClear(j); o = 0; }
	return o;
}
/* How far the camera hole and the round corners reach into the window from the left, the top, the right and the bottom, in pixels.
   SDL also counts the bars and the buttons of the system. A game hides them, so their place is free. */
static int edges(int e[4]) {
	JNIEnv *j = (JNIEnv *)SDL_GetAndroidJNIEnv();
	jobject all, hole;
	int deep = 0;
	if (!j || (*j)->PushLocalFrame(j, 32) < 0) return 0;
	all = get(j, get(j, get(j, (jobject)SDL_GetAndroidActivity(), "getWindow", "()Landroid/view/Window;"), "getDecorView", "()Landroid/view/View;"),
		"getRootWindowInsets", "()Landroid/view/WindowInsets;");
	if (!all) { (*j)->PopLocalFrame(j, 0); return 0; }
	hole = get(j, all, "getDisplayCutout", "()Landroid/view/DisplayCutout;");
	e[0] = hole ? ask(j, hole, "getSafeInsetLeft") : 0;
	e[1] = hole ? ask(j, hole, "getSafeInsetTop") : 0;
	e[2] = hole ? ask(j, hole, "getSafeInsetRight") : 0;
	e[3] = hole ? ask(j, hole, "getSafeInsetBottom") : 0;
	if (SDL_GetAndroidSDKVersion() >= 31) {
		jmethodID m = (*j)->GetMethodID(j, (*j)->GetObjectClass(j, all), "getRoundedCorner", "(I)Landroid/view/RoundedCorner;");
		for (int i = 0; m && i < 4; i++) {
			jobject c = (*j)->CallObjectMethod(j, all, m, i);
			int r = c ? ask(j, c, "getRadius") : 0;
			if (r > deep) deep = r;
		}
		if ((*j)->ExceptionCheck(j)) (*j)->ExceptionClear(j);
	}
	/* The corner of the rectangle that is left touches the round line. */
	deep = deep * 3 / 10;
	for (int i = 0; i < 4; i++) if (e[i] < deep) e[i] = deep;
	(*j)->PopLocalFrame(j, 0);
	return 1;
}
#endif
/* The part of the window without a camera hole or round corners, in pixels: x, y, width and height. */
void b2d_safe(unsigned long window, float *x, float *y, float *w, float *h) {
	float k = SDL_GetWindowPixelDensity((SDL_Window *)window);
	SDL_Rect r;
#ifdef __ANDROID__
	int e[4], wide, high;
	if (SDL_GetWindowSizeInPixels((SDL_Window *)window, &wide, &high) && edges(e)) {
		*x = (float)e[0];
		*y = (float)e[1];
		*w = (float)(wide - e[0] - e[2]);
		*h = (float)(high - e[1] - e[3]);
		return;
	}
#endif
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

/* Wi-Fi of a phone sleeps between packets, and it throws away what goes to all devices. While a game uses the network,
   these two locks stop that. `tools/android.py` gives a game with a network the permissions for them. */
void b2d_net_awake(int on) {
#ifdef __ANDROID__
	static jobject locks[2];
	JNIEnv *j = (JNIEnv *)SDL_GetAndroidJNIEnv();
	jobject activity;
	if (!j || (*j)->PushLocalFrame(j, 32) < 0) return;
	activity = (jobject)SDL_GetAndroidActivity();
	if (activity && !locks[0]) {
		jstring wifi = (*j)->NewStringUTF(j, "wifi"), name = (*j)->NewStringUTF(j, "b2d");
		jobject app = get(j, activity, "getApplicationContext", "()Landroid/content/Context;"), manager = 0;
		jmethodID service = app ? (*j)->GetMethodID(j, (*j)->GetObjectClass(j, app), "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;") : 0;
		if (service) manager = (*j)->CallObjectMethod(j, app, service, wifi);
		if (manager && !(*j)->ExceptionCheck(j)) {
			jclass kind = (*j)->GetObjectClass(j, manager);
			jmethodID all = (*j)->GetMethodID(j, kind, "createMulticastLock", "(Ljava/lang/String;)Landroid/net/wifi/WifiManager$MulticastLock;");
			jmethodID quick = (*j)->GetMethodID(j, kind, "createWifiLock", "(ILjava/lang/String;)Landroid/net/wifi/WifiManager$WifiLock;");
			jobject a = all ? (*j)->CallObjectMethod(j, manager, all, name) : 0;
			/* 4 is the mode for games, from Android 10 on. 3 is the older one. */
			jobject b = quick && !(*j)->ExceptionCheck(j) ? (*j)->CallObjectMethod(j, manager, quick, SDL_GetAndroidSDKVersion() >= 29 ? 4 : 3, name) : 0;
			if (!(*j)->ExceptionCheck(j)) {
				if (a) locks[0] = (*j)->NewGlobalRef(j, a);
				if (b) locks[1] = (*j)->NewGlobalRef(j, b);
			}
		}
		if ((*j)->ExceptionCheck(j)) (*j)->ExceptionClear(j);
	}
	for (int i = 0; i < 2; i++) {
		jmethodID m = locks[i] ? (*j)->GetMethodID(j, (*j)->GetObjectClass(j, locks[i]), on ? "acquire" : "release", "()V") : 0;
		if (m) (*j)->CallVoidMethod(j, locks[i], m);
		if ((*j)->ExceptionCheck(j)) {
			(*j)->ExceptionClear(j);
			SDL_Log("b2d: the Wi-Fi of this phone can sleep, because the app has no permission WAKE_LOCK or CHANGE_WIFI_MULTICAST_STATE");
			break;
		}
	}
	(*j)->PopLocalFrame(j, 0);
#else
	(void)on;
#endif
}
