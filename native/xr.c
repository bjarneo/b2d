/* Headsets. OpenXR brings a picture for each eye to the headset, and tells where the head and the hands are. Linux, Windows and
   Android have it. The program needs no library for it: it looks for one when it starts, and without one the game runs in its window.
   A headset that exists only on the screen, for `B2D_VR=fake`, draws to the same pictures. */
#include <SDL3/SDL.h>
#include <stdint.h>
#include <string.h>

/* These are `RawVr` and its parts in src/vr.blood. */
typedef struct { float at[3], turn[4]; } Pose;
typedef struct { Pose pose; float left, right, down, up; int x, y, w, h; } Eye;
typedef struct { unsigned there, buttons; Pose grip, aim; float speed[3], spin[3], trigger, squeeze, stick[2]; } Hand;
typedef struct { unsigned state, marks, fbo; int w, h; unsigned recentred; float dt, hz, area[2]; Pose seat, head; Eye eyes[2]; Hand hands[2]; } Now;
/* tools/web/b2d.js fills in the same record by itself. */
_Static_assert(sizeof(Now) == 424, "tools/web/b2d.js counts on this size");
enum { NONE, WAITS, SHOWS, ENDED };
enum { WANTS_PICTURE = 1, HAS_INPUT = 2, NO_WINDOW = 4 };

typedef unsigned int GLenum;
extern void glGenTextures(int, unsigned *);
extern void glDeleteTextures(int, const unsigned *);
extern void glBindTexture(GLenum, unsigned);
extern void glActiveTexture(GLenum);
extern void glTexStorage2D(GLenum, int, GLenum, int, int);
extern void glTexParameteri(GLenum, GLenum, int);
extern void glGenFramebuffers(int, unsigned *);
extern void glDeleteFramebuffers(int, const unsigned *);
extern void glBindFramebuffer(GLenum, unsigned);
extern void glFramebufferTexture2D(GLenum, GLenum, GLenum, unsigned, int);
extern void glFramebufferRenderbuffer(GLenum, GLenum, GLenum, unsigned);
extern GLenum glCheckFramebufferStatus(GLenum);
extern void glGenRenderbuffers(int, unsigned *);
extern void glDeleteRenderbuffers(int, const unsigned *);
extern void glBindRenderbuffer(GLenum, unsigned);
extern void glRenderbufferStorageMultisample(GLenum, int, GLenum, int, int);
extern void glBlitFramebuffer(int, int, int, int, int, int, int, int, GLenum, GLenum);
extern void glInvalidateFramebuffer(GLenum, int, const GLenum *);
extern void glGetIntegerv(GLenum, int *);
extern void glDisable(GLenum);
extern void glEnable(GLenum);
extern void glViewport(int, int, int, int);
extern void glDrawArraysInstanced(GLenum, int, int, int);
extern void glUseProgram(unsigned);
extern void glProgramUniform4f(unsigned, int, float, float, float, float);
extern void glBindVertexArray(unsigned);
extern void glGenVertexArrays(int, unsigned *);
extern unsigned glCreateProgram(void);
extern void glAttachShader(unsigned, unsigned);
extern void glDeleteShader(unsigned);
extern unsigned b2d_shader(GLenum, const char *, size_t, char *, size_t, int *);
extern int b2d_link(GLenum, char *, size_t, int *);
extern void b2d_no_screen(uint64_t);

#define FBO 0x8D40
#define READS 0x8CA8
#define DRAWS 0x8CA9
#define COLOR 0x8CE0
#define DEPTH 0x8D00
#define BUFFER 0x8D41
#define TEXTURE 0x0DE1
#define SRGB8 0x8C43
#define RGBA8 0x8058
#define DEPTH24 0x81A6

/* ---- The pictures ---- */
typedef void (SDLCALL *Smooth_texture)(GLenum, GLenum, GLenum, unsigned, int, int);
typedef void (SDLCALL *Smooth_buffer)(GLenum, int, GLenum, int, int);
static struct {
	/* Both eyes lie side by side in one picture. */
	int w, h, samples;
	_Bool es;
	/* The game draws here. */
	unsigned draw, color, depth;
	/* The finished picture, when it is not what the game draws on, and the texture of it, when it is our own. */
	unsigned done, texture;
	/* What the headset gave us: its textures, and a canvas for each. */
	unsigned images[16], canvas[16];
	int n, at;
	/* The game draws straight on the images, or a pass brings its picture there in the numbers that the headset wants. */
	_Bool straight, pass;
	/* The finished picture is up to date. */
	_Bool settled;
	_Bool open;
	Smooth_texture smooth_texture;
	Smooth_buffer smooth_buffer;
	unsigned program, vao;
} pic;

static const char PASS_VERTEX[] = "out highp vec2 on;\nvoid main() { vec2 p = vec2(float((gl_VertexID & 1) << 2) - 1.0, float((gl_VertexID & 2) << 1) - 1.0); on = p * 0.5 + 0.5; gl_Position = vec4(p, 0.0, 1.0); }\n";
static const char PASS_PIXEL[] = "layout(location = 0) uniform highp vec4 part;\nlayout(location = 1) uniform highp vec4 how;\nlayout(binding = 16) uniform highp sampler2D from;\nin highp vec2 on;\n"
	"layout(location = 0) out highp vec4 result;\nvoid main() {\n\thighp vec4 c = textureLod(from, part.xy + on * part.zw, 0.0);\n"
	/* From numbers for the eye to light, and back. */
	"\tif (how.x > 0.5) c.rgb = mix(c.rgb / 12.92, pow((c.rgb + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c.rgb));\n"
	"\tif (how.x < -0.5) c.rgb = mix(c.rgb * 12.92, 1.055 * pow(c.rgb, vec3(1.0 / 2.4)) - 0.055, step(vec3(0.0031308), c.rgb));\n"
	"\tresult = vec4(c.rgb, 1.0);\n}\n";
/* Draw a part of a texture, from 0 to 1, over the whole viewport of this canvas. */
static void copy_over(unsigned from, unsigned to, int x, int y, int w, int h, const float part[4], float how) {
	if (!pic.program) {
		const char *head = pic.es ? "#version 310 es\nprecision highp float;\n" : "#version 450 core\n";
		char text[2048], log[512];
		int n = 0;
		unsigned v, f;
		SDL_snprintf(text, sizeof text, "%s%s", head, PASS_VERTEX);
		v = b2d_shader(0x8B31, text, strlen(text), log, sizeof log, &n);
		SDL_snprintf(text, sizeof text, "%s%s", head, PASS_PIXEL);
		f = b2d_shader(0x8B30, text, strlen(text), log, sizeof log, &n);
		pic.program = glCreateProgram();
		if (v) glAttachShader(pic.program, v);
		if (f) glAttachShader(pic.program, f);
		if (!v || !f || !b2d_link(pic.program, log, sizeof log, &n)) SDL_Log("b2d: a program for a headset: %.*s", n, log);
		glDeleteShader(v);
		glDeleteShader(f);
		glGenVertexArrays(1, &pic.vao);
	}
	glBindFramebuffer(FBO, to);
	glViewport(x, y, w, h);
	glDisable(0x0BE2);
	glUseProgram(pic.program);
	glBindVertexArray(pic.vao);
	glActiveTexture(0x84C0 + 16);
	glBindTexture(TEXTURE, from);
	glProgramUniform4f(pic.program, 0, part[0], part[1], part[2], part[3]);
	glProgramUniform4f(pic.program, 1, how, 0, 0, 0);
	glDrawArraysInstanced(4, 0, 3, 1);
	glEnable(0x0BE2);
}

static unsigned new_canvas(unsigned texture, int samples) {
	unsigned f = 0;
	glGenFramebuffers(1, &f);
	glBindFramebuffer(FBO, f);
	if (samples > 1) pic.smooth_texture(FBO, COLOR, TEXTURE, texture, 0, samples);
	else if (texture) glFramebufferTexture2D(FBO, COLOR, TEXTURE, texture, 0);
	return f;
}
static unsigned new_buffer(GLenum form, GLenum place, int samples) {
	unsigned b = 0;
	glGenRenderbuffers(1, &b);
	glBindRenderbuffer(BUFFER, b);
	if (samples > 1 && pic.smooth_buffer && pic.straight) pic.smooth_buffer(BUFFER, samples, form, pic.w, pic.h);
	else glRenderbufferStorageMultisample(BUFFER, samples > 1 ? samples : 0, form, pic.w, pic.h);
	glFramebufferRenderbuffer(FBO, place, BUFFER, b);
	return b;
}
static void drop_pictures(void) {
	unsigned f[18] = { pic.draw, pic.done };
	if (!pic.open) return;
	for (int i = 0; i < 16; i++) f[i + 2] = pic.canvas[i];
	glBindFramebuffer(FBO, 0);
	glDeleteFramebuffers(18, f);
	glDeleteRenderbuffers(2, (unsigned[]){ pic.color, pic.depth });
	glDeleteTextures(1, &pic.texture);
	pic.draw = pic.done = pic.color = pic.depth = pic.texture = 0;
	memset(pic.canvas, 0, sizeof pic.canvas);
	pic.n = 0;
	pic.open = 0;
}
/* Make what the game draws on. `form` is that of the images of the headset, and 0 without them. */
static _Bool make_pictures(GLenum form) {
	int most = 0;
	GLenum own = pic.pass || !form ? RGBA8 : form;
	_Bool whole = 1;
	pic.open = 1;
	glGetIntegerv(0x8D57, &most);
	if (pic.samples > most) pic.samples = most;
	pic.smooth_texture = 0;
	pic.smooth_buffer = 0;
	if (pic.es && SDL_GL_ExtensionSupported("GL_EXT_multisampled_render_to_texture")) {
		pic.smooth_texture = (Smooth_texture)SDL_GL_GetProcAddress("glFramebufferTexture2DMultisampleEXT");
		pic.smooth_buffer = (Smooth_buffer)SDL_GL_GetProcAddress("glRenderbufferStorageMultisampleEXT");
	}
	pic.straight = form && !pic.pass && (pic.samples < 2 || (pic.smooth_texture && pic.smooth_buffer));
	if (!form || pic.pass) {
		glGenTextures(1, &pic.texture);
		glActiveTexture(0x84C0 + 16);
		glBindTexture(TEXTURE, pic.texture);
		glTexStorage2D(TEXTURE, 1, RGBA8, pic.w, pic.h);
		glTexParameteri(TEXTURE, 0x2801, 0x2601);
		glTexParameteri(TEXTURE, 0x2800, 0x2601);
		glTexParameteri(TEXTURE, 0x2802, 0x812F);
		glTexParameteri(TEXTURE, 0x2803, 0x812F);
		pic.done = new_canvas(pic.texture, 0);
	}
	/* One depth buffer is enough for all images. */
	for (int i = 0; i < pic.n; i++) {
		pic.canvas[i] = new_canvas(pic.images[i], pic.straight ? pic.samples : 0);
		if (pic.straight) {
			if (!i) pic.depth = new_buffer(DEPTH24, DEPTH, pic.samples);
			else glFramebufferRenderbuffer(FBO, DEPTH, BUFFER, pic.depth);
		}
		whole = whole && glCheckFramebufferStatus(FBO) == 0x8CD5;
	}
	if (!pic.straight) {
		pic.draw = new_canvas(0, 0);
		pic.color = new_buffer(own, COLOR, pic.samples);
		pic.depth = new_buffer(DEPTH24, DEPTH, pic.samples);
		whole = whole && glCheckFramebufferStatus(FBO) == 0x8CD5;
	}
	glBindFramebuffer(FBO, 0);
	if (!whole) SDL_Log("b2d: the graphics card cannot draw the pictures of this headset");
	return whole;
}
/* The canvas with the finished picture. What the game drew goes there first. */
static unsigned finished(void) {
	unsigned to = pic.done ? pic.done : pic.canvas[pic.at];
	if (pic.straight) return to;
	glBindFramebuffer(READS, pic.draw);
	glBindFramebuffer(DRAWS, to);
	glBlitFramebuffer(0, 0, pic.w, pic.h, 0, 0, pic.w, pic.h, 0x4000, 0x2600);
	return to;
}

/* ---- The headset on the screen ---- */
static _Bool faked;
static SDL_Window *at_window;
static int fake_parts = 1;
static void fake_now(Now *to) {
	int w = 0, h = 0, wide;
	SDL_GetWindowSizeInPixels(at_window, &w, &h);
	wide = SDL_clamp(w / fake_parts, 64, 4096);
	if (pic.w != wide * 2) {
		drop_pictures();
		pic.w = wide * 2;
		pic.h = wide;
		pic.pass = 0;
		make_pictures(0);
	}
	to->state = SHOWS;
	to->marks = WANTS_PICTURE | HAS_INPUT;
	to->fbo = pic.draw;
	to->w = pic.w;
	to->h = pic.h;
	to->dt = 0;
	to->hz = 60;
	to->area[0] = 2.5f;
	to->area[1] = 2;
	/* The eyes of a headset see more on the outside than on the side of the nose, and a little more below than above. */
	for (int i = 0; i < 2; i++) to->eyes[i] = (Eye){ { { i ? 0.032f : -0.032f, 0, 0 }, { 0, 0, 0, 1 } }, i ? -0.9f : -1.1f, i ? 1.1f : 0.9f, -1.05f, 0.95f, i * wide, 0, wide, wide };
}

/* ---- OpenXR ---- */
#define XR_NO_PROTOTYPES
#define XR_USE_GRAPHICS_API_OPENGL_ES
#ifdef __ANDROID__
#include <EGL/egl.h>
#include <jni.h>
#define XR_USE_PLATFORM_ANDROID
#define LOADER "libopenxr_loader.so"
#elif defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <unknwn.h>
#undef XR_USE_GRAPHICS_API_OPENGL_ES
#define XR_USE_GRAPHICS_API_OPENGL
#define XR_USE_PLATFORM_WIN32
#define LOADER "openxr_loader.dll"
#else
/* The headers of X and EGL are not on every system that builds a game, and these names are all that is missing. */
typedef struct Xdisplay Display;
typedef void *GLXFBConfig, *GLXContext, *EGLDisplay, *EGLConfig, *EGLContext;
typedef unsigned int EGLenum;
typedef unsigned long GLXDrawable;
#define XR_USE_GRAPHICS_API_OPENGL
#define XR_USE_PLATFORM_XLIB
#define XR_USE_PLATFORM_EGL
#define LOADER "libopenxr_loader.so.1"
#endif
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>
#include <openxr/openxr_loader_negotiation.h>

#define CALLS(X) \
	X(DestroyInstance) X(GetInstanceProperties) X(PollEvent) X(StringToPath) X(GetSystem) X(GetSystemProperties) X(EnumerateViewConfigurationViews) \
	X(EnumerateEnvironmentBlendModes) X(CreateSession) X(DestroySession) X(BeginSession) X(EndSession) X(EnumerateReferenceSpaces) X(CreateReferenceSpace) \
	X(GetReferenceSpaceBoundsRect) X(CreateActionSpace) X(LocateSpace) X(DestroySpace) X(EnumerateSwapchainFormats) X(CreateSwapchain) X(DestroySwapchain) \
	X(EnumerateSwapchainImages) X(AcquireSwapchainImage) X(WaitSwapchainImage) X(ReleaseSwapchainImage) X(WaitFrame) X(BeginFrame) X(EndFrame) X(LocateViews) \
	X(CreateActionSet) X(CreateAction) X(SuggestInteractionProfileBindings) X(AttachSessionActionSets) X(GetCurrentInteractionProfile) X(SyncActions) \
	X(GetActionStateBoolean) X(GetActionStateFloat) X(GetActionStateVector2f) X(GetActionStatePose) X(ApplyHapticFeedback) X(StopHapticFeedback)
#define X(name) static PFN_xr##name xr##name;
CALLS(X)
#undef X
static PFN_xrGetInstanceProcAddr find;
static PFN_xrCreateHandTrackerEXT make_tracker;
static PFN_xrDestroyHandTrackerEXT drop_tracker;
static PFN_xrLocateHandJointsEXT find_joints;

enum { TRIGGER, SQUEEZE, STICK, PRESS_A, PRESS_B, PRESS_STICK, PRESS_MENU, GRIP, AIM, SHAKE, ACTIONS };
static struct {
	XrInstance instance;
	XrSystemId system;
	XrSession session;
	XrSessionState state;
	_Bool running, begun, held, draws, lost, trackers, has_floor;
	int64_t form;
	XrSwapchain chain;
	XrSpace floor, seat, head, grip[2], aim[2];
	_Bool on_stage;
	XrEnvironmentBlendMode blend;
	XrActionSet set;
	XrAction actions[ACTIONS];
	XrPath sides[2], bare;
	XrHandTrackerEXT hands[2];
	XrFrameState frame;
	XrTime last;
	XrView views[2];
	int eye_w, eye_h;
	float area[2];
	unsigned recentred;
	char name[256];
	uint64_t context;
} xr;

static _Bool good(XrResult r, const char *what) {
	if (XR_SUCCEEDED(r)) return 1;
	SDL_Log("b2d: the headset does not work: %s gave %d", what, (int)r);
	return 0;
}
#define TRY(call) if (!good(xr##call, #call)) return 0

/* ---- The library ---- */
static const char *wanted[] = {
	"XR_KHR_opengl_enable", "XR_KHR_opengl_es_enable", "XR_MNDX_egl_enable", "XR_KHR_android_create_instance", "XR_EXT_local_floor", "XR_EXT_hand_tracking", "XR_EXT_hand_interaction",
	"XR_EXT_hp_mixed_reality_controller", "XR_BD_controller_interaction", "XR_HTC_vive_focus3_controller_interaction", "XR_EXT_samsung_odyssey_controller"
};
enum { HAS_GL, HAS_ES, HAS_EGL, HAS_ANDROID, HAS_FLOOR, HAS_HANDS, HAS_HAND_INPUT, HAS_HP, HAS_PICO, HAS_FOCUS3, HAS_ODYSSEY, WANTED };
static _Bool has[WANTED];

#ifndef __ANDROID__
/* A system can have a headset without the library that finds it. Its maker says in a small file where its part is. */
static char *word_after(char *text, const char *name) {
	char *at = SDL_strstr(text, name), *to, *out;
	if (!at || !(at = SDL_strchr(at + strlen(name), ':')) || !(at = SDL_strchr(at, '"'))) return 0;
	for (out = to = ++at; *at && *at != '"'; at++) {
		if (*at == '\\' && at[1]) at++;
		*to++ = *at;
	}
	*to = 0;
	return out;
}
static _Bool try_runtime(const char *file) {
	char *text = SDL_LoadFile(file, 0), *part = text ? SDL_strstr(text, "\"runtime\"") : 0, *own, *path, full[4200];
	XrNegotiateLoaderInfo we = { XR_LOADER_INTERFACE_STRUCT_LOADER_INFO, XR_LOADER_INFO_STRUCT_VERSION, sizeof we, 1, XR_CURRENT_LOADER_RUNTIME_VERSION, XR_MAKE_VERSION(1, 0, 0), XR_MAKE_VERSION(1, 0x3ff, 0xfff) };
	XrNegotiateRuntimeRequest they = { XR_LOADER_INTERFACE_STRUCT_RUNTIME_REQUEST, XR_RUNTIME_INFO_STRUCT_VERSION, sizeof they };
	PFN_xrNegotiateLoaderRuntimeInterface ask;
	SDL_SharedObject *lib;
	char name[128] = "xrNegotiateLoaderRuntimeInterface";
	if (!part) { SDL_free(text); return 0; }
	/* `word_after` writes into the text, so the later word goes first. */
	own = SDL_strstr(part, "\"functions\"");
	if (own && (own = word_after(own, "\"xrNegotiateLoaderRuntimeInterface\""))) SDL_strlcpy(name, own, sizeof name);
	path = word_after(part, "\"library_path\"");
	if (!path) { SDL_free(text); return 0; }
#ifdef _WIN32
	_Bool whole = path[0] == '\\' || path[0] == '/' || (path[0] && path[1] == ':'), bare = !SDL_strpbrk(path, "\\/");
#else
	_Bool whole = path[0] == '/', bare = !SDL_strchr(path, '/');
#endif
	if (whole || bare) SDL_strlcpy(full, path, sizeof full);
	else {
		const char *end = SDL_strrchr(file, '/');
#ifdef _WIN32
		const char *other = SDL_strrchr(file, '\\');
		if (!end || (other && other > end)) end = other;
#endif
		SDL_snprintf(full, sizeof full, "%.*s/%s", end ? (int)(end - file) : 1, end ? file : ".", path);
	}
	SDL_free(text);
	lib = SDL_LoadObject(full);
	ask = lib ? (PFN_xrNegotiateLoaderRuntimeInterface)SDL_LoadFunction(lib, name) : 0;
	if (ask && XR_SUCCEEDED(ask(&we, &they)) && they.getInstanceProcAddr) { find = they.getInstanceProcAddr; return 1; }
	SDL_Log("b2d: the software for headsets in %s does not open: %s", full, SDL_GetError());
	return 0;
}
#ifndef _WIN32
#include <stdlib.h>
static _Bool try_folder(const char *folder, const char *more) {
	char file[4200], *real;
	_Bool found = 0;
	const char *names[] = { "active_runtime.x86_64.json", "active_runtime.json" };
#ifdef __aarch64__
	names[0] = "active_runtime.aarch64.json";
#endif
	for (int i = 0; i < 2 && !found; i++) {
		SDL_snprintf(file, sizeof file, "%s%s/openxr/1/%s", folder, more, names[i]);
		real = realpath(file, 0);
		if (real) found = try_runtime(real);
		free(real);
	}
	return found;
}
#endif
static _Bool find_runtime(void) {
	const char *own = SDL_getenv("XR_RUNTIME_JSON");
	if (own && *own) return try_runtime(own);
#ifdef _WIN32
	WCHAR wide[2048];
	char file[6200];
	DWORD size = sizeof wide;
	if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Khronos\\OpenXR\\1", L"ActiveRuntime", RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, 0, wide, &size) != ERROR_SUCCESS) return 0;
	return WideCharToMultiByte(CP_UTF8, 0, wide, -1, file, sizeof file, 0, 0) && try_runtime(file);
#else
	const char *home = SDL_getenv("XDG_CONFIG_HOME"), *user = SDL_getenv("HOME"), *all = SDL_getenv("XDG_CONFIG_DIRS");
	char part[4096];
	if (home && *home ? try_folder(home, "") : user && try_folder(user, "/.config")) return 1;
	for (const char *at = all && *all ? all : "/etc/xdg"; at && *at;) {
		const char *end = SDL_strchr(at, ':');
		SDL_snprintf(part, sizeof part, "%.*s", end ? (int)(end - at) : (int)strlen(at), at);
		if (*part && try_folder(part, "")) return 1;
		at = end ? end + 1 : 0;
	}
	return try_folder("/etc", "");
#endif
}
#endif
#ifdef __ANDROID__
static void java(JavaVM **vm, void **activity) {
	JNIEnv *j = (JNIEnv *)SDL_GetAndroidJNIEnv();
	*vm = 0;
	if (j) (*j)->GetJavaVM(j, vm);
	*activity = SDL_GetAndroidActivity();
}
#endif
static _Bool find_library(void) {
	static _Bool looked;
	SDL_SharedObject *lib;
	if (looked) return find != 0;
	looked = 1;
	/* A computer without a headset is no mistake. */
	SDL_setenv_unsafe("XR_LOADER_DEBUG", "none", 0);
	lib = SDL_LoadObject(LOADER);
	if (lib) find = (PFN_xrGetInstanceProcAddr)SDL_LoadFunction(lib, "xrGetInstanceProcAddr");
#ifdef __ANDROID__
	if (find) {
		PFN_xrInitializeLoaderKHR start = 0;
		XrLoaderInitInfoAndroidKHR info = { XR_TYPE_LOADER_INIT_INFO_ANDROID_KHR };
		JavaVM *vm;
		java(&vm, &info.applicationContext);
		info.applicationVM = vm;
		find(XR_NULL_HANDLE, "xrInitializeLoaderKHR", (PFN_xrVoidFunction *)&start);
		if (!start || XR_FAILED(start((const XrLoaderInitInfoBaseHeaderKHR *)&info))) find = 0;
	}
#else
	if (!find) find_runtime();
#endif
	return find != 0;
}

static void end_session(void);
static void end_all(void) {
	end_session();
	if (xr.instance) xrDestroyInstance(xr.instance);
	memset(&xr, 0, sizeof xr);
}
/* Look for a headset. The system can have the software for one, and no headset at the cable. */
static _Bool open_instance(void) {
	PFN_xrEnumerateInstanceExtensionProperties list = 0;
	PFN_xrCreateInstance create = 0;
	XrExtensionProperties *all;
	XrInstanceCreateInfo info = { XR_TYPE_INSTANCE_CREATE_INFO };
	XrSystemGetInfo want = { XR_TYPE_SYSTEM_GET_INFO, 0, XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY };
	XrInstanceProperties about = { XR_TYPE_INSTANCE_PROPERTIES };
	XrSystemHandTrackingPropertiesEXT fingers = { XR_TYPE_SYSTEM_HAND_TRACKING_PROPERTIES_EXT };
	XrSystemProperties system = { XR_TYPE_SYSTEM_PROPERTIES };
	const char *names[WANTED];
	uint32_t n = 0;
	XrResult r;
	if (xr.instance) return 1;
	if (!find_library()) return 0;
	find(XR_NULL_HANDLE, "xrEnumerateInstanceExtensionProperties", (PFN_xrVoidFunction *)&list);
	find(XR_NULL_HANDLE, "xrCreateInstance", (PFN_xrVoidFunction *)&create);
	if (!list || !create || XR_FAILED(list(0, 0, &n, 0)) || !n) return 0;
	all = SDL_calloc(n, sizeof *all);
	if (!all) return 0;
	for (uint32_t i = 0; i < n; i++) all[i].type = XR_TYPE_EXTENSION_PROPERTIES;
	if (XR_FAILED(list(0, n, &n, all))) n = 0;
	for (int k = 0; k < WANTED; k++) {
		has[k] = 0;
		for (uint32_t i = 0; i < n; i++) if (!strcmp(all[i].extensionName, wanted[k])) has[k] = 1;
		if (has[k]) names[info.enabledExtensionCount++] = wanted[k];
	}
	SDL_free(all);
	if (!has[HAS_GL] && !has[HAS_ES]) { SDL_Log("b2d: the software of this headset does not work with OpenGL"); return 0; }
	info.enabledExtensionNames = names;
	SDL_strlcpy(info.applicationInfo.applicationName, "b2d game", XR_MAX_APPLICATION_NAME_SIZE);
	SDL_strlcpy(info.applicationInfo.engineName, "b2d", XR_MAX_ENGINE_NAME_SIZE);
	info.applicationInfo.applicationVersion = info.applicationInfo.engineVersion = 1;
	info.applicationInfo.apiVersion = XR_MAKE_VERSION(1, 0, 34);
#ifdef __ANDROID__
	XrInstanceCreateInfoAndroidKHR app = { XR_TYPE_INSTANCE_CREATE_INFO_ANDROID_KHR };
	JavaVM *vm;
	java(&vm, &app.applicationActivity);
	app.applicationVM = vm;
	info.next = &app;
#endif
	r = create(&info, &xr.instance);
	if (XR_FAILED(r)) {
		xr.instance = XR_NULL_HANDLE;
		if (r != XR_ERROR_RUNTIME_UNAVAILABLE) SDL_Log("b2d: no headset: the software for it gave %d", (int)r);
		return 0;
	}
#define X(name) if (XR_FAILED(find(xr.instance, "xr" #name, (PFN_xrVoidFunction *)&xr##name))) { SDL_Log("b2d: the headset has no xr" #name); end_all(); return 0; }
	CALLS(X)
#undef X
	r = xrGetSystem(xr.instance, &want, &xr.system);
	if (XR_FAILED(r)) { end_all(); return 0; }
	if (has[HAS_HANDS]) system.next = &fingers;
	xrGetInstanceProperties(xr.instance, &about);
	if (good(xrGetSystemProperties(xr.instance, xr.system, &system), "GetSystemProperties")) {
		SDL_snprintf(xr.name, sizeof xr.name, "%s, %s %d.%d.%d", system.systemName, about.runtimeName, (int)XR_VERSION_MAJOR(about.runtimeVersion), (int)XR_VERSION_MINOR(about.runtimeVersion), (int)XR_VERSION_PATCH(about.runtimeVersion));
		xr.trackers = has[HAS_HANDS] && fingers.supportsHandTracking;
		pic.w = (int)system.graphicsProperties.maxSwapchainImageWidth;
		pic.h = (int)system.graphicsProperties.maxSwapchainImageHeight;
	}
	if (xr.trackers) {
		find(xr.instance, "xrCreateHandTrackerEXT", (PFN_xrVoidFunction *)&make_tracker);
		find(xr.instance, "xrDestroyHandTrackerEXT", (PFN_xrVoidFunction *)&drop_tracker);
		find(xr.instance, "xrLocateHandJointsEXT", (PFN_xrVoidFunction *)&find_joints);
		xr.trackers = make_tracker && drop_tracker && find_joints;
	}
	return 1;
}

/* B2D_VR=off, on, fake or both. Without it, the game decides. */
unsigned b2d_vr_want(void) {
	const char *s = SDL_getenv("B2D_VR");
	return !s || !*s ? 0 : !strcmp(s, "on") || !strcmp(s, "1") ? 1 : !strcmp(s, "fake") ? 2 : !strcmp(s, "both") ? 3 : 4;
}
/* Before the window opens: some software for headsets on Linux knows only windows of X11, and on Android the headset is the window. */
static _Bool early;
void b2d_vr_early(void) {
	early = open_instance();
	(void)early;
#ifdef __ANDROID__
	/* A game in a headset goes on while the system shows something over it, and OpenXR says when it has to stop. */
	if (early) SDL_SetHint(SDL_HINT_ANDROID_BLOCK_ON_PAUSE, "0");
#elif !defined(_WIN32)
	if (early && !has[HAS_EGL]) SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "x11,wayland", SDL_HINT_DEFAULT);
#endif
}
/* SDL must leave OpenGL alone when the system hides the window behind the headset. */
_Bool b2d_vr_owns_window(void) {
#ifdef __ANDROID__
	return early;
#else
	return 0;
#endif
}

/* ---- The context ---- */
#if !defined(_WIN32) && !defined(__ANDROID__)
/* Some software changes the context of OpenGL in its own calls. */
static void *(*glx_display)(void), *(*glx_context)(void);
static unsigned long (*glx_drawable)(void);
static int (*glx_ask)(void *, void *, int, int *), (*glx_detail)(void *, void *, int, int *), (*glx_make)(void *, unsigned long, void *), (*x_free)(void *);
static void **(*glx_choose)(void *, int, const int *, int *);
static int (*x_screen)(void *);
static _Bool find_glx(void) {
	SDL_SharedObject *gl = glx_display ? 0 : SDL_LoadObject("libGL.so.1"), *x = gl ? SDL_LoadObject("libX11.so.6") : 0;
	if (glx_display) return 1;
	if (!gl || !x) return 0;
#define GET(to, lib, name) *(void **)&to = (void *)SDL_LoadFunction(lib, name)
	GET(glx_context, gl, "glXGetCurrentContext"); GET(glx_drawable, gl, "glXGetCurrentDrawable"); GET(glx_ask, gl, "glXQueryContext");
	GET(glx_detail, gl, "glXGetFBConfigAttrib"); GET(glx_make, gl, "glXMakeCurrent"); GET(glx_choose, gl, "glXChooseFBConfig");
	GET(x_free, x, "XFree"); GET(x_screen, x, "XDefaultScreen"); GET(glx_display, gl, "glXGetCurrentDisplay");
	return glx_display && glx_context && glx_drawable && glx_ask && glx_detail && glx_make && glx_choose && x_free && x_screen;
}
#endif
static struct { void *display, *config, *context; unsigned long drawable; uint32_t visual; _Bool egl; } own;
static _Bool note_context(void) {
#ifdef _WIN32
	own.display = wglGetCurrentDC();
	own.context = wglGetCurrentContext();
#elif defined(__ANDROID__)
	EGLint id[] = { EGL_CONFIG_ID, 0, EGL_NONE }, n = 0;
	EGLConfig config = 0;
	own.egl = 1;
	own.display = eglGetCurrentDisplay();
	own.context = eglGetCurrentContext();
	if (eglQueryContext(own.display, own.context, EGL_CONFIG_ID, &id[1])) eglChooseConfig(own.display, id, &config, 1, &n);
	own.config = config;
#else
	own.display = SDL_EGL_GetCurrentDisplay();
	own.egl = own.display != 0;
	if (own.egl) {
		own.config = SDL_EGL_GetCurrentConfig();
		own.context = SDL_GL_GetCurrentContext();
	} else if (find_glx()) {
		int id[] = { 0x8013, 0, 0 }, n = 0, visual = 0;
		void **all;
		own.display = glx_display();
		own.context = glx_context();
		own.drawable = glx_drawable();
		if (!own.display || !own.context) return 0;
		glx_ask(own.display, own.context, 0x8013, &id[1]);
		all = glx_choose(own.display, x_screen(own.display), id, &n);
		if (all && n) {
			own.config = all[0];
			glx_detail(own.display, all[0], 0x800B, &visual);
			own.visual = (uint32_t)visual;
		}
		if (all) x_free(all);
	}
#endif
	return own.display && own.context;
}
static void keep_context(void) {
#ifdef _WIN32
	if (wglGetCurrentContext() != own.context) wglMakeCurrent(own.display, own.context);
#elif !defined(__ANDROID__)
	if (!own.egl && glx_context() != own.context) glx_make(own.display, own.drawable, own.context);
#endif
}

/* ---- The session ---- */
static _Bool make_space(XrReferenceSpaceType kind, float y, XrSpace *to) {
	XrReferenceSpaceCreateInfo info = { XR_TYPE_REFERENCE_SPACE_CREATE_INFO, 0, kind, { { 0, 0, 0, 1 }, { 0, y, 0 } } };
	return XR_SUCCEEDED(xrCreateReferenceSpace(xr.session, &info, to));
}
static XrPath path_of(const char *text) {
	XrPath p = XR_NULL_PATH;
	xrStringToPath(xr.instance, text, &p);
	return p;
}
/* What each controller has, as `action path`. A star stands for both hands. */
typedef struct { int action; const char *path; } Bind;
static void suggest(const char *profile, const Bind *list, size_t n) {
	XrActionSuggestedBinding all[40];
	XrInteractionProfileSuggestedBinding to = { XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING, 0, path_of(profile), 0, all };
	char text[128];
	for (size_t i = 0; i < n; i++) for (int side = 0; side < 2; side++) {
		const char *p = list[i].path;
		if (*p != '*' && (*p == 'L') != (side == 0)) continue;
		SDL_snprintf(text, sizeof text, "/user/hand/%s/%s", side ? "right" : "left", p + 1);
		all[to.countSuggestedBindings++] = (XrActionSuggestedBinding){ xr.actions[list[i].action], path_of(text) };
	}
	good(xrSuggestInteractionProfileBindings(xr.instance, &to), profile);
}
#define HOLDS { GRIP, "*input/grip/pose" }, { AIM, "*input/aim/pose" }
#define SHAKES { SHAKE, "*output/haptic" }
#define STICKS { STICK, "*input/thumbstick" }, { PRESS_STICK, "*input/thumbstick/click" }
#define LETTERS { PRESS_A, "Linput/x/click" }, { PRESS_B, "Linput/y/click" }, { PRESS_A, "Rinput/a/click" }, { PRESS_B, "Rinput/b/click" }
#define PULLS { TRIGGER, "*input/trigger/value" }, { SQUEEZE, "*input/squeeze/value" }
#define SUGGEST(profile, ...) { static const Bind list[] = { __VA_ARGS__ }; suggest("/interaction_profiles/" profile, list, SDL_arraysize(list)); }
static _Bool make_actions(void) {
	static const struct { XrActionType type; const char *name, *shown; } all[ACTIONS] = {
		{ XR_ACTION_TYPE_FLOAT_INPUT, "trigger", "Trigger" }, { XR_ACTION_TYPE_FLOAT_INPUT, "squeeze", "Grip" }, { XR_ACTION_TYPE_VECTOR2F_INPUT, "stick", "Stick" },
		{ XR_ACTION_TYPE_BOOLEAN_INPUT, "a", "A or X" }, { XR_ACTION_TYPE_BOOLEAN_INPUT, "b", "B or Y" }, { XR_ACTION_TYPE_BOOLEAN_INPUT, "stick_press", "Press the stick" },
		{ XR_ACTION_TYPE_BOOLEAN_INPUT, "menu", "Menu" }, { XR_ACTION_TYPE_POSE_INPUT, "hand", "Hand" }, { XR_ACTION_TYPE_POSE_INPUT, "aim", "Aim" }, { XR_ACTION_TYPE_VIBRATION_OUTPUT, "rumble", "Rumble" }
	};
	XrActionSetCreateInfo set = { XR_TYPE_ACTION_SET_CREATE_INFO, 0, "play", "Play", 0 };
	if (xr.set) return 1;
	xr.sides[0] = path_of("/user/hand/left");
	xr.sides[1] = path_of("/user/hand/right");
	TRY(CreateActionSet(xr.instance, &set, &xr.set));
	for (int i = 0; i < ACTIONS; i++) {
		XrActionCreateInfo a = { XR_TYPE_ACTION_CREATE_INFO, 0, "", all[i].type, 2, xr.sides, "" };
		SDL_strlcpy(a.actionName, all[i].name, sizeof a.actionName);
		SDL_strlcpy(a.localizedActionName, all[i].shown, sizeof a.localizedActionName);
		TRY(CreateAction(xr.set, &a, &xr.actions[i]));
	}
	SUGGEST("khr/simple_controller", HOLDS, SHAKES, { TRIGGER, "*input/select/click" }, { PRESS_MENU, "*input/menu/click" })
	SUGGEST("oculus/touch_controller", HOLDS, SHAKES, STICKS, LETTERS, PULLS, { PRESS_MENU, "Linput/menu/click" })
	SUGGEST("valve/index_controller", HOLDS, SHAKES, STICKS, PULLS, { PRESS_A, "*input/a/click" }, { PRESS_B, "*input/b/click" }, { PRESS_MENU, "Linput/trackpad/force" })
	SUGGEST("htc/vive_controller", HOLDS, SHAKES, { TRIGGER, "*input/trigger/value" }, { SQUEEZE, "*input/squeeze/click" }, { STICK, "*input/trackpad" }, { PRESS_A, "*input/trackpad/click" }, { PRESS_MENU, "*input/menu/click" })
	SUGGEST("microsoft/motion_controller", HOLDS, SHAKES, STICKS, { TRIGGER, "*input/trigger/value" }, { SQUEEZE, "*input/squeeze/click" }, { PRESS_A, "*input/trackpad/click" }, { PRESS_MENU, "*input/menu/click" })
	if (has[HAS_ODYSSEY]) SUGGEST("samsung/odyssey_controller", HOLDS, SHAKES, STICKS, { TRIGGER, "*input/trigger/value" }, { SQUEEZE, "*input/squeeze/click" }, { PRESS_A, "*input/trackpad/click" }, { PRESS_MENU, "*input/menu/click" })
	if (has[HAS_HP]) SUGGEST("hp/mixed_reality_controller", HOLDS, SHAKES, STICKS, LETTERS, PULLS, { PRESS_MENU, "*input/menu/click" })
	if (has[HAS_PICO]) {
		SUGGEST("bytedance/pico_neo3_controller", HOLDS, SHAKES, STICKS, LETTERS, PULLS, { PRESS_MENU, "*input/menu/click" })
		SUGGEST("bytedance/pico4_controller", HOLDS, SHAKES, STICKS, LETTERS, PULLS, { PRESS_MENU, "Linput/menu/click" })
	}
	if (has[HAS_FOCUS3]) SUGGEST("htc/vive_focus3_controller", HOLDS, SHAKES, STICKS, LETTERS, PULLS, { PRESS_MENU, "Linput/menu/click" })
	if (has[HAS_HAND_INPUT]) {
		SUGGEST("ext/hand_interaction_ext", HOLDS, { TRIGGER, "*input/aim_activate_ext/value" }, { SQUEEZE, "*input/grasp_ext/value" })
		xr.bare = path_of("/interaction_profiles/ext/hand_interaction_ext");
	}
	return 1;
}
static _Bool make_session(void) {
	XrSessionCreateInfo info = { XR_TYPE_SESSION_CREATE_INFO, 0, 0, xr.system };
	XrSessionActionSetsAttachInfo sets = { XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO, 0, 1, &xr.set };
	/* A runtime refuses a session until the game asks what it needs. */
#ifdef XR_USE_GRAPHICS_API_OPENGL
	if (!pic.es) {
		PFN_xrGetOpenGLGraphicsRequirementsKHR ask = 0;
		XrGraphicsRequirementsOpenGLKHR needs = { XR_TYPE_GRAPHICS_REQUIREMENTS_OPENGL_KHR };
		find(xr.instance, "xrGetOpenGLGraphicsRequirementsKHR", (PFN_xrVoidFunction *)&ask);
		if (!ask) { SDL_Log("b2d: the software of this headset does not work with OpenGL"); return 0; }
		if (!good(ask(xr.instance, xr.system, &needs), "xrGetOpenGLGraphicsRequirementsKHR")) return 0;
	} else
#endif
	{
#ifdef XR_USE_GRAPHICS_API_OPENGL_ES
		PFN_xrGetOpenGLESGraphicsRequirementsKHR ask = 0;
		XrGraphicsRequirementsOpenGLESKHR needs = { XR_TYPE_GRAPHICS_REQUIREMENTS_OPENGL_ES_KHR };
		find(xr.instance, "xrGetOpenGLESGraphicsRequirementsKHR", (PFN_xrVoidFunction *)&ask);
		if (ask) { if (!good(ask(xr.instance, xr.system, &needs), "xrGetOpenGLESGraphicsRequirementsKHR")) return 0; } else
#endif
		{ SDL_Log("b2d: the software of this headset does not work with OpenGL ES"); return 0; }
	}
	if (!note_context()) { SDL_Log("b2d: the headset does not work with this window"); return 0; }
#ifdef _WIN32
	XrGraphicsBindingOpenGLWin32KHR card = { XR_TYPE_GRAPHICS_BINDING_OPENGL_WIN32_KHR, 0, own.display, own.context };
	info.next = &card;
#elif defined(__ANDROID__)
	XrGraphicsBindingOpenGLESAndroidKHR card = { XR_TYPE_GRAPHICS_BINDING_OPENGL_ES_ANDROID_KHR, 0, own.display, own.config, own.context };
	info.next = &card;
#else
	XrGraphicsBindingEGLMNDX egl = { XR_TYPE_GRAPHICS_BINDING_EGL_MNDX, 0, (PFN_xrEglGetProcAddressMNDX)SDL_EGL_GetProcAddress, own.display, own.config, own.context };
	XrGraphicsBindingOpenGLXlibKHR glx = { XR_TYPE_GRAPHICS_BINDING_OPENGL_XLIB_KHR, 0, own.display, own.visual, own.config, own.drawable, own.context };
	if (own.egl && !has[HAS_EGL]) { SDL_Log("b2d: the software of this headset needs a window of X11: start the game with SDL_VIDEO_DRIVER=x11"); return 0; }
	info.next = own.egl ? (void *)&egl : (void *)&glx;
#endif
	TRY(CreateSession(xr.instance, &info, &xr.session));
	keep_context();
	if (!make_actions()) return 0;
	TRY(AttachSessionActionSets(xr.session, &sets));
	for (int i = 0; i < 2; i++) {
		XrActionSpaceCreateInfo a = { XR_TYPE_ACTION_SPACE_CREATE_INFO, 0, xr.actions[GRIP], xr.sides[i], { { 0, 0, 0, 1 }, { 0, 0, 0 } } };
		XrHandTrackerCreateInfoEXT t = { XR_TYPE_HAND_TRACKER_CREATE_INFO_EXT, 0, i ? XR_HAND_RIGHT_EXT : XR_HAND_LEFT_EXT, XR_HAND_JOINT_SET_DEFAULT_EXT };
		TRY(CreateActionSpace(xr.session, &a, &xr.grip[i]));
		a.action = xr.actions[AIM];
		TRY(CreateActionSpace(xr.session, &a, &xr.aim[i]));
		if (xr.trackers && XR_FAILED(make_tracker(xr.session, &t, &xr.hands[i]))) xr.hands[i] = XR_NULL_HANDLE;
	}
	/* The floor of the room is the best place to count from. Without one, a person sits with the eyes 1.6 metres above it. */
	xr.on_stage = make_space(XR_REFERENCE_SPACE_TYPE_STAGE, 0, &xr.floor);
	if (!xr.on_stage && !(has[HAS_FLOOR] && make_space(XR_REFERENCE_SPACE_TYPE_LOCAL_FLOOR_EXT, 0, &xr.floor)) && !make_space(XR_REFERENCE_SPACE_TYPE_LOCAL, -1.6f, &xr.floor)) return 0;
	return make_space(XR_REFERENCE_SPACE_TYPE_LOCAL, 0, &xr.seat) && make_space(XR_REFERENCE_SPACE_TYPE_VIEW, 0, &xr.head);
}
#ifdef __ANDROID__
typedef XrSwapchainImageOpenGLESKHR Image;
#define IMAGE_TYPE XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_ES_KHR
#elif defined(_WIN32)
typedef XrSwapchainImageOpenGLKHR Image;
#define IMAGE_TYPE XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_KHR
#else
/* Both have the same fields. */
typedef XrSwapchainImageOpenGLKHR Image;
#define IMAGE_TYPE (pic.es ? XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_ES_KHR : XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_KHR)
#endif
/* The images of the headset hold both eyes side by side. */
static _Bool make_chain(int most_w, int most_h) {
	XrViewConfigurationView views[2] = { { XR_TYPE_VIEW_CONFIGURATION_VIEW }, { XR_TYPE_VIEW_CONFIGURATION_VIEW } };
	XrEnvironmentBlendMode blends[8];
	int64_t *forms;
	Image images[16];
	uint32_t n = 0;
	int w, h, side = 0;
	float k = 1;
	TRY(EnumerateViewConfigurationViews(xr.instance, xr.system, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 2, &n, views));
	TRY(EnumerateEnvironmentBlendModes(xr.instance, xr.system, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 8, &n, blends));
	xr.blend = n ? blends[0] : XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
	for (uint32_t i = 0; i < n; i++) if (blends[i] == XR_ENVIRONMENT_BLEND_MODE_OPAQUE) xr.blend = blends[i];
	w = (int)SDL_max(views[0].recommendedImageRectWidth, views[1].recommendedImageRectWidth);
	h = (int)SDL_max(views[0].recommendedImageRectHeight, views[1].recommendedImageRectHeight);
	glGetIntegerv(0x0D33, &side);
	if (most_w <= 0 || most_w > side) most_w = side;
	if (most_h <= 0 || most_h > side) most_h = side;
	if (w * 2 > most_w) k = (float)most_w / (float)(w * 2);
	if ((float)h * k > (float)most_h) k = (float)most_h / (float)h;
	xr.eye_w = (int)((float)w * k) & ~1;
	xr.eye_h = (int)((float)h * k) & ~1;
	pic.w = xr.eye_w * 2;
	pic.h = xr.eye_h;
	/* The list of a Quest 3 has more than 64 formats. */
	n = 0;
	TRY(EnumerateSwapchainFormats(xr.session, 0, &n, 0));
	forms = SDL_calloc(n + 1, sizeof *forms);
	if (!forms) return 0;
	if (!good(xrEnumerateSwapchainFormats(xr.session, n, &n, forms), "EnumerateSwapchainFormats")) { SDL_free(forms); return 0; }
	xr.form = 0;
	for (uint32_t i = 0; i < n; i++) if (forms[i] == RGBA8 && !xr.form) xr.form = RGBA8;
	for (uint32_t i = 0; i < n; i++) if (forms[i] == SRGB8) xr.form = SRGB8;
	SDL_free(forms);
	if (!xr.form) { SDL_Log("b2d: this headset takes no pictures with 8 bits for each colour"); return 0; }
	/* b2d writes numbers for the eye. Images of the kind SRGB8 want just these, when OpenGL leaves them alone. OpenGL ES needs an extension for that. */
	pic.pass = xr.form != SRGB8 || (pic.es && !SDL_GL_ExtensionSupported("GL_EXT_sRGB_write_control"));
	XrSwapchainCreateInfo info = { XR_TYPE_SWAPCHAIN_CREATE_INFO, 0, 0, XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_SAMPLED_BIT | XR_SWAPCHAIN_USAGE_TRANSFER_SRC_BIT | XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT,
		xr.form, 1, (uint32_t)pic.w, (uint32_t)pic.h, 1, 1, 1 };
	TRY(CreateSwapchain(xr.session, &info, &xr.chain));
	for (int i = 0; i < 16; i++) images[i] = (Image){ IMAGE_TYPE };
	TRY(EnumerateSwapchainImages(xr.chain, 16, &n, (XrSwapchainImageBaseHeader *)images));
	keep_context();
	pic.n = (int)n;
	for (uint32_t i = 0; i < n; i++) pic.images[i] = images[i].image;
	return make_pictures((GLenum)xr.form);
}
static void end_session(void) {
	if (!xr.session) return;
	drop_pictures();
	if (drop_tracker) for (int i = 0; i < 2; i++) if (xr.hands[i]) drop_tracker(xr.hands[i]);
	/* The spaces and the images go with the session. */
	xrDestroySession(xr.session);
	keep_context();
	xr.session = XR_NULL_HANDLE;
	xr.chain = XR_NULL_HANDLE;
	xr.hands[0] = xr.hands[1] = XR_NULL_HANDLE;
	xr.running = xr.begun = xr.held = xr.draws = 0;
	xr.state = XR_SESSION_STATE_UNKNOWN;
}
static _Bool start_session(void) {
	int w = pic.w, h = pic.h;
	if (!make_session() || !make_chain(w, h)) { end_all(); return 0; }
	return 1;
}

static void look_at_room(void) {
	XrExtent2Df size = { 0, 0 };
	_Bool known = xr.on_stage && xrGetReferenceSpaceBoundsRect(xr.session, XR_REFERENCE_SPACE_TYPE_STAGE, &size) == XR_SUCCESS;
	xr.area[0] = known ? size.width : 0;
	xr.area[1] = known ? size.height : 0;
}
/* What the headset says between the frames. Returns 0 when the session or everything is over. */
static void hear(void) {
	XrEventDataBuffer e = { XR_TYPE_EVENT_DATA_BUFFER };
	while (xr.instance && xrPollEvent(xr.instance, &e) == XR_SUCCESS) {
		if (e.type == XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) {
			xr.state = ((XrEventDataSessionStateChanged *)&e)->state;
			if (xr.state == XR_SESSION_STATE_READY) {
				XrSessionBeginInfo info = { XR_TYPE_SESSION_BEGIN_INFO, 0, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO };
				xr.running = good(xrBeginSession(xr.session, &info), "BeginSession");
				look_at_room();
			} else if (xr.state == XR_SESSION_STATE_STOPPING) {
				xr.running = xr.begun = xr.held = 0;
				xrEndSession(xr.session);
			} else if (xr.state == XR_SESSION_STATE_LOSS_PENDING) xr.lost = 1;
		} else if (e.type == XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING) xr.lost = 1;
		else if (e.type == XR_TYPE_EVENT_DATA_REFERENCE_SPACE_CHANGE_PENDING) {
			xr.recentred++;
			look_at_room();
		}
		e = (XrEventDataBuffer){ XR_TYPE_EVENT_DATA_BUFFER };
	}
}

static Pose pose_of(XrPosef p) {
	return (Pose){ { p.position.x, p.position.y, p.position.z }, { p.orientation.x, p.orientation.y, p.orientation.z, p.orientation.w } };
}
/* Where a space is at the time of this frame. Returns 0 when nobody knows, and leaves the old place. */
static _Bool locate(XrSpace s, Pose *to, XrSpaceVelocity *fast) {
	XrSpaceLocation at = { XR_TYPE_SPACE_LOCATION, fast };
	const XrSpaceLocationFlags known = XR_SPACE_LOCATION_ORIENTATION_VALID_BIT | XR_SPACE_LOCATION_POSITION_VALID_BIT;
	if (!s || XR_FAILED(xrLocateSpace(s, xr.floor, xr.frame.predictedDisplayTime, &at)) || (at.locationFlags & known) != known) return 0;
	*to = pose_of(at.pose);
	return 1;
}
static float number(int action, int side) {
	XrActionStateGetInfo ask = { XR_TYPE_ACTION_STATE_GET_INFO, 0, xr.actions[action], xr.sides[side] };
	XrActionStateFloat v = { XR_TYPE_ACTION_STATE_FLOAT };
	return XR_SUCCEEDED(xrGetActionStateFloat(xr.session, &ask, &v)) && v.isActive ? v.currentState : 0;
}
static unsigned pressed(int action, int side) {
	XrActionStateGetInfo ask = { XR_TYPE_ACTION_STATE_GET_INFO, 0, xr.actions[action], xr.sides[side] };
	XrActionStateBoolean v = { XR_TYPE_ACTION_STATE_BOOLEAN };
	return XR_SUCCEEDED(xrGetActionStateBoolean(xr.session, &ask, &v)) && v.isActive && v.currentState;
}
static void feel_hands(Now *to) {
	XrActiveActionSet set = { xr.set, XR_NULL_PATH };
	XrActionsSyncInfo sync = { XR_TYPE_ACTIONS_SYNC_INFO, 0, 1, &set };
	/* A game without the input gets XR_SESSION_NOT_FOCUSED, and all is at rest. */
	xrSyncActions(xr.session, &sync);
	for (int i = 0; i < 2; i++) {
		Hand *h = &to->hands[i], was = *h;
		XrSpaceVelocity fast = { XR_TYPE_SPACE_VELOCITY };
		XrActionStateGetInfo ask = { XR_TYPE_ACTION_STATE_GET_INFO, 0, xr.actions[STICK], xr.sides[i] };
		XrActionStateVector2f stick = { XR_TYPE_ACTION_STATE_VECTOR2F };
		XrInteractionProfileState kind = { XR_TYPE_INTERACTION_PROFILE_STATE };
		*h = (Hand){ .grip = was.grip, .aim = was.aim };
		if (!locate(xr.grip[i], &h->grip, &fast)) continue;
		h->there = 1;
		if (!locate(xr.aim[i], &h->aim, 0)) h->aim = h->grip;
		if (fast.velocityFlags & XR_SPACE_VELOCITY_LINEAR_VALID_BIT) memcpy(h->speed, &fast.linearVelocity, 12);
		if (fast.velocityFlags & XR_SPACE_VELOCITY_ANGULAR_VALID_BIT) memcpy(h->spin, &fast.angularVelocity, 12);
		if (xr.bare && XR_SUCCEEDED(xrGetCurrentInteractionProfile(xr.session, xr.sides[i], &kind)) && kind.interactionProfile == xr.bare) h->there |= 2;
		h->trigger = number(TRIGGER, i);
		h->squeeze = number(SQUEEZE, i);
		if (XR_SUCCEEDED(xrGetActionStateVector2f(xr.session, &ask, &stick)) && stick.isActive) { h->stick[0] = stick.currentState.x; h->stick[1] = stick.currentState.y; }
		h->buttons = pressed(PRESS_A, i) | pressed(PRESS_B, i) << 1 | pressed(PRESS_STICK, i) << 2 | pressed(PRESS_MENU, i) << 3;
	}
}
/* Give back a frame that has no picture. */
static void end_empty(void) {
	XrFrameEndInfo end = { XR_TYPE_FRAME_END_INFO, 0, xr.frame.predictedDisplayTime, xr.blend, 0, 0 };
	if (!xr.begun) return;
	xr.begun = 0;
	good(xrEndFrame(xr.session, &end), "EndFrame");
}
static void real_now(Now *to) {
	XrFrameWaitInfo wait = { XR_TYPE_FRAME_WAIT_INFO };
	XrFrameBeginInfo begin = { XR_TYPE_FRAME_BEGIN_INFO };
	XrViewLocateInfo ask = { XR_TYPE_VIEW_LOCATE_INFO, 0, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 0, xr.floor };
	XrViewState known = { XR_TYPE_VIEW_STATE };
	const XrViewStateFlags both = XR_VIEW_STATE_ORIENTATION_VALID_BIT | XR_VIEW_STATE_POSITION_VALID_BIT;
	uint32_t n = 0, at = 0;
#ifdef __ANDROID__
	/* The window of the app comes and goes behind the headset. */
	b2d_no_screen(xr.context);
#endif
	hear();
	to->marks = 0;
#ifdef __ANDROID__
	to->marks = NO_WINDOW;
#endif
	if (xr.lost) {
		/* The headset went away. It can come back, and then the game can start it again. */
		SDL_Log("b2d: the headset is gone");
		end_all();
		to->state = NONE;
		return;
	}
	if (xr.state == XR_SESSION_STATE_EXITING) { to->state = ENDED; return; }
	if (!xr.running) { to->state = WAITS; return; }
	if (xr.begun) end_empty();
	xr.frame = (XrFrameState){ XR_TYPE_FRAME_STATE };
	if (!good(xrWaitFrame(xr.session, &wait, &xr.frame), "WaitFrame") || !good(xrBeginFrame(xr.session, &begin), "BeginFrame")) { to->state = WAITS; return; }
	xr.begun = 1;
	to->state = SHOWS;
	to->recentred = xr.recentred;
	to->dt = xr.last && xr.frame.predictedDisplayTime > xr.last ? (float)((double)(xr.frame.predictedDisplayTime - xr.last) * 1e-9) : 0;
	to->hz = xr.frame.predictedDisplayPeriod > 0 ? (float)(1e9 / (double)xr.frame.predictedDisplayPeriod) : 0;
	xr.last = xr.frame.predictedDisplayTime;
	to->area[0] = xr.area[0];
	to->area[1] = xr.area[1];
	if (xr.state == XR_SESSION_STATE_FOCUSED) to->marks |= HAS_INPUT;
	feel_hands(to);
	locate(xr.seat, &to->seat, 0);
	locate(xr.head, &to->head, 0);
	xr.views[0] = xr.views[1] = (XrView){ XR_TYPE_VIEW };
	ask.displayTime = xr.frame.predictedDisplayTime;
	xr.draws = XR_SUCCEEDED(xrLocateViews(xr.session, &ask, &known, 2, &n, xr.views)) && n == 2 && (known.viewStateFlags & both) == both && xr.frame.shouldRender;
	to->w = pic.w;
	to->h = pic.h;
	if (!xr.draws) return;
	for (int i = 0; i < 2; i++) {
		XrFovf f = xr.views[i].fov;
		to->eyes[i] = (Eye){ pose_of(xr.views[i].pose), SDL_tanf(f.angleLeft), SDL_tanf(f.angleRight), SDL_tanf(f.angleDown), SDL_tanf(f.angleUp), i * xr.eye_w, 0, xr.eye_w, xr.eye_h };
	}
	XrSwapchainImageAcquireInfo take = { XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO };
	XrSwapchainImageWaitInfo ready = { XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO, 0, XR_INFINITE_DURATION };
	xr.draws = good(xrAcquireSwapchainImage(xr.chain, &take, &at), "AcquireSwapchainImage") && good(xrWaitSwapchainImage(xr.chain, &ready), "WaitSwapchainImage");
	keep_context();
	if (!xr.draws) return;
	xr.held = 1;
	pic.at = (int)at;
	/* OpenGL must not change the numbers on their way into the image. */
	if (!pic.pass) glDisable(0x8DB9);
	to->fbo = pic.straight ? pic.canvas[at] : pic.draw;
	to->marks |= WANTS_PICTURE;
}

/* ---- For src/vr.blood ---- */
/* Start the headset, or the one on the screen. */
_Bool b2d_vr_start(uint64_t window, int samples, _Bool es, unsigned fake) {
	at_window = (SDL_Window *)window;
	pic.samples = samples;
	pic.es = es;
	if (fake) {
		faked = 1;
		fake_parts = fake == 3 ? 2 : 1;
		return 1;
	}
	if (!open_instance()) return 0;
#ifdef __ANDROID__
	/* After the first start, SDL does not know the context any more. */
	static uint64_t context;
	if (SDL_GL_GetCurrentContext()) context = (uint64_t)SDL_GL_GetCurrentContext();
	xr.context = context;
	SDL_GL_MakeCurrent(at_window, 0);
	b2d_no_screen(xr.context);
#endif
	return start_session();
}
/* Returns 0 on a device where the headset is the only screen. */
_Bool b2d_vr_stop(void) {
#ifdef __ANDROID__
	return 0;
#else
	if (faked) {
		drop_pictures();
		pic.w = 0;
		faked = 0;
	} else {
		if (xr.begun && xr.held) { XrSwapchainImageReleaseInfo r = { XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO }; xrReleaseSwapchainImage(xr.chain, &r); xr.held = 0; }
		if (xr.session) end_empty();
		end_all();
	}
	return 1;
#endif
}
/* The program ends. */
void b2d_vr_close(void) {
	if (faked) { drop_pictures(); return; }
	if (xr.session && xr.begun && !xr.held) end_empty();
	end_all();
}
void b2d_vr_turn(Now *to) {
	pic.settled = 0;
	if (faked) fake_now(to);
	else if (xr.session) real_now(to);
	else to->state = NONE;
}
/* Show a part of the picture on the window, in pixels from the bottom left. What is around it gets black. */
void b2d_vr_mirror(int x, int y, int w, int h, int to_x, int to_y, int to_w, int to_h) {
	int smooth = 0;
	unsigned from = finished();
	pic.settled = 1;
	glBindFramebuffer(FBO, 0);
	glGetIntegerv(0x80A8, &smooth);
	if (smooth && (pic.es || w != to_w || h != to_h)) {
		/* Nothing copies in another size to a window with smooth edges, and OpenGL ES copies nothing at all there. So this draws it. Images of a headset turn their numbers to light for a shader. */
		float part[4] = { (float)x / (float)pic.w, (float)y / (float)pic.h, (float)w / (float)pic.w, (float)h / (float)pic.h };
		copy_over(pic.texture ? pic.texture : pic.images[pic.at], 0, to_x, to_y, to_w, to_h, part, pic.texture ? 0 : -1);
		return;
	}
	glBindFramebuffer(READS, from);
	glBlitFramebuffer(x, y, x + w, y + h, to_x, to_y, to_x + to_w, to_y + to_h, 0x4000, 0x2601);
	glBindFramebuffer(FBO, 0);
}
/* The picture of this frame is ready for the headset. */
void b2d_vr_ready(void) {
	XrSwapchainImageReleaseInfo release = { XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO };
	XrCompositionLayerProjectionView views[2];
	XrCompositionLayerProjection all = { XR_TYPE_COMPOSITION_LAYER_PROJECTION, 0, 0, xr.floor, 2, views };
	const XrCompositionLayerBaseHeader *layers[] = { (const XrCompositionLayerBaseHeader *)&all };
	XrFrameEndInfo end = { XR_TYPE_FRAME_END_INFO, 0, xr.frame.predictedDisplayTime, xr.blend, 1, layers };
	const GLenum depth = DEPTH;
	if (faked || !xr.session || !xr.begun) return;
	if (!xr.held) { end_empty(); return; }
	if (!pic.settled) finished();
	if (pic.pass) copy_over(pic.texture, pic.canvas[pic.at], 0, 0, pic.w, pic.h, (float[]){ 0, 0, 1, 1 }, 1);
	/* Nobody needs the depth any more, and a chip that draws in tiles must not keep it. */
	glBindFramebuffer(FBO, pic.straight ? pic.canvas[pic.at] : pic.draw);
	glInvalidateFramebuffer(FBO, 1, &depth);
	glBindFramebuffer(FBO, 0);
	xr.held = xr.begun = 0;
	for (int i = 0; i < 2; i++) {
		views[i] = (XrCompositionLayerProjectionView){ XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW, 0, xr.views[i].pose, xr.views[i].fov, { xr.chain, { { i * xr.eye_w, 0 }, { xr.eye_w, xr.eye_h } }, 0 } };
	}
	good(xrReleaseSwapchainImage(xr.chain, &release), "ReleaseSwapchainImage");
	good(xrEndFrame(xr.session, &end), "EndFrame");
	keep_context();
}
void b2d_vr_rumble(unsigned side, float strength, unsigned ms) {
	XrHapticVibration v = { XR_TYPE_HAPTIC_VIBRATION, 0, (XrDuration)ms * 1000000, XR_FREQUENCY_UNSPECIFIED, strength };
	if (faked || !xr.session || side > 1) return;
	XrHapticActionInfo to = { XR_TYPE_HAPTIC_ACTION_INFO, 0, xr.actions[SHAKE], xr.sides[side] };
	if (ms && strength > 0) xrApplyHapticFeedback(xr.session, &to, (const XrHapticBaseHeader *)&v);
	else xrStopHapticFeedback(xr.session, &to);
}
/* The 26 joints of a hand that the headset sees. */
_Bool b2d_vr_joints(unsigned side, float *to, size_t n) {
	XrHandJointLocationEXT all[XR_HAND_JOINT_COUNT_EXT];
	XrHandJointsLocateInfoEXT ask = { XR_TYPE_HAND_JOINTS_LOCATE_INFO_EXT, 0, xr.floor, xr.frame.predictedDisplayTime };
	XrHandJointLocationsEXT got = { XR_TYPE_HAND_JOINT_LOCATIONS_EXT, 0, 0, XR_HAND_JOINT_COUNT_EXT, all };
	if (faked || !xr.session || side > 1 || n < XR_HAND_JOINT_COUNT_EXT || !xr.hands[side]) return 0;
	if (XR_FAILED(find_joints(xr.hands[side], &ask, &got)) || !got.isActive) return 0;
	for (int i = 0; i < XR_HAND_JOINT_COUNT_EXT; i++) {
		if (!(all[i].locationFlags & XR_SPACE_LOCATION_POSITION_VALID_BIT)) return 0;
		memcpy(to + i * 3, &all[i].pose.position, 12);
	}
	return 1;
}
uint64_t b2d_vr_name(char *to, size_t cap) {
	const char *name = faked ? "a headset on the screen" : xr.name;
	size_t n = strlen(name);
	if (n > cap) n = cap;
	memcpy(to, name, n);
	return n;
}
