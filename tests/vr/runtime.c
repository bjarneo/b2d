/* A headset for the test: the part of OpenXR that its maker writes. It says no to every call that the standard forbids,
 * plays a script of buttons and states, and looks at the pictures that it gets. Nobody can wear it.
 * B2D_TEST_FORM=rgba8 makes it a headset that wants light and not sRGB numbers in its images.
 * In an app for Android it is also the library that finds the headset. */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef __ANDROID__
#include <EGL/egl.h>
#include <android/log.h>
#include <jni.h>
#define XR_USE_PLATFORM_ANDROID
#define SAY(...) __android_log_print(ANDROID_LOG_INFO, "b2d", __VA_ARGS__)
#else
typedef unsigned int EGLenum;
typedef void *EGLDisplay, *EGLConfig, *EGLContext;
#define XR_USE_PLATFORM_EGL
#define SAY(...) fprintf(stderr, __VA_ARGS__)
#endif
#define XR_USE_GRAPHICS_API_OPENGL
#define XR_USE_GRAPHICS_API_OPENGL_ES
#define XR_NO_PROTOTYPES
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>
#include <openxr/openxr_loader_negotiation.h>

enum { WIDE = 400, HIGH = 480, IMAGES = 3, SETS = 64, FORMS = 90 };
static int mistakes, instances;
static XrResult bad(const char *call, const char *why) {
	SAY("headset: %s has a mistake: %s\n", call, why);
	mistakes++;
	return XR_ERROR_VALIDATION_FAILURE;
}
#define WANT(ok) do { if (!(ok)) return bad(__func__, #ok); } while (0)
#define KIND(p, kind) WANT((p) && (p)->type == kind)

typedef struct { XrReferenceSpaceType ref; int action, side; float x, y, z; _Bool used; } Space;
typedef struct { XrActionType type; char name[64]; char from[2][128]; } Action;
static struct {
	_Bool made, asked, session, running, attached, es, waited, begun, taken, ready, bare;
	XrSessionState state, next[8];
	int n_next, quiet, turn, n_actions, n_spaces, image, n_given;
	XrTime now;
	char paths[256][128];
	int n_paths;
	Action actions[16];
	Space spaces[32];
	_Bool chain, space_moved;
	int64_t form;
	unsigned images[IMAGES], reader;
	float moved, shaken;
} x;
static struct {
	void (*GenTextures)(int, unsigned *), (*BindTexture)(unsigned, unsigned), (*TexStorage2D)(unsigned, int, unsigned, int, int), (*DeleteTextures)(int, const unsigned *);
	void (*GenFramebuffers)(int, unsigned *), (*BindFramebuffer)(unsigned, unsigned), (*FramebufferTexture2D)(unsigned, unsigned, unsigned, unsigned, int);
	void (*ReadPixels)(int, int, int, int, unsigned, unsigned, void *);
} gl;

static void say_state(XrSessionState s) { if (x.n_next < 8) x.next[x.n_next++] = s; }
static _Bool held(int from, int to) { return x.turn >= from && x.turn < to; }
/* What the player does at each frame. */
static void script(void) {
	if (x.turn == 5) say_state(XR_SESSION_STATE_FOCUSED);
	if (instances == 1) {
		if (x.turn == 55) say_state(XR_SESSION_STATE_VISIBLE);
		if (x.turn == 60) say_state(XR_SESSION_STATE_FOCUSED);
		if (x.turn == 65) { x.space_moved = 1; x.moved = 0.5f; }
		if (x.turn == 70) { say_state(XR_SESSION_STATE_VISIBLE); say_state(XR_SESSION_STATE_SYNCHRONIZED); say_state(XR_SESSION_STATE_STOPPING); }
		if (x.turn == 90) say_state(XR_SESSION_STATE_LOSS_PENDING);
	} else if (x.turn == 30) say_state(XR_SESSION_STATE_STOPPING);
}
/* The state of an input of an Oculus Touch controller, or of a hand without one. */
static float input(const char *from) {
	const char *what = strstr(from, "/input/");
	_Bool right = strstr(from, "/right/") != 0;
	if (!what || x.state != XR_SESSION_STATE_FOCUSED) return 0;
	what += 7;
	if (!strcmp(what, "trigger/value")) return right && held(20, 30) ? 0.9f : 0;
	if (!strcmp(what, "a/click")) return right && held(30, 35);
	if (!strcmp(what, "menu/click")) return !right && held(40, 45);
	if (!strcmp(what, "squeeze/value")) return !right && held(45, 50) ? 0.7f : 0;
	if (!strcmp(what, "aim_activate_ext/value")) return right && held(15, 20);
	return 0;
}

static XrResult fDestroyInstance(XrInstance i) {
	WANT(i && x.made);
	if (x.session) return bad("DestroyInstance", "the session is still there");
	SAY("headset: ends with %d mistakes\n", mistakes);
	memset(&x, 0, sizeof x);
	return XR_SUCCESS;
}
static XrResult fGetInstanceProperties(XrInstance i, XrInstanceProperties *p) {
	WANT(i); KIND(p, XR_TYPE_INSTANCE_PROPERTIES);
	p->runtimeVersion = XR_MAKE_VERSION(1, 2, 3);
	strcpy(p->runtimeName, "Strict");
	return XR_SUCCESS;
}
static XrResult fPollEvent(XrInstance i, XrEventDataBuffer *e) {
	WANT(i); KIND(e, XR_TYPE_EVENT_DATA_BUFFER);
	if (x.space_moved) {
		*(XrEventDataReferenceSpaceChangePending *)e = (XrEventDataReferenceSpaceChangePending){ XR_TYPE_EVENT_DATA_REFERENCE_SPACE_CHANGE_PENDING, 0, (XrSession)1, XR_REFERENCE_SPACE_TYPE_LOCAL, x.now };
		x.space_moved = 0;
		return XR_SUCCESS;
	}
	/* Somebody puts the headset on again after some time. */
	if (x.session && x.state == XR_SESSION_STATE_IDLE && !x.n_next && ++x.quiet > 20) { x.quiet = 0; say_state(instances == 1 ? XR_SESSION_STATE_READY : XR_SESSION_STATE_EXITING); }
	if (!x.n_next) return XR_EVENT_UNAVAILABLE;
	x.state = x.next[0];
	memmove(x.next, x.next + 1, sizeof x.next - sizeof x.next[0]);
	x.n_next--;
	*(XrEventDataSessionStateChanged *)e = (XrEventDataSessionStateChanged){ XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED, 0, (XrSession)1, x.state, x.now };
	return XR_SUCCESS;
}
static XrResult fStringToPath(XrInstance i, const char *s, XrPath *p) {
	WANT(i && s && p && s[0] == '/' && strlen(s) < 128 && s[strlen(s) - 1] != '/');
	for (const char *c = s; *c; c++) WANT((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') || strchr("-_./", *c));
	for (int k = 0; k < x.n_paths; k++) if (!strcmp(x.paths[k], s)) { *p = (XrPath)k + 1; return XR_SUCCESS; }
	WANT(x.n_paths < 256);
	strcpy(x.paths[x.n_paths], s);
	*p = (XrPath)++x.n_paths;
	return XR_SUCCESS;
}
static const char *text(XrPath p) { return p && p <= (XrPath)x.n_paths ? x.paths[p - 1] : 0; }
static int side_of(XrPath p) { const char *s = text(p); return !s ? -1 : !strcmp(s, "/user/hand/left") ? 0 : !strcmp(s, "/user/hand/right") ? 1 : -1; }
static XrResult fGetSystem(XrInstance i, const XrSystemGetInfo *g, XrSystemId *s) {
	WANT(i && s); KIND(g, XR_TYPE_SYSTEM_GET_INFO);
	WANT(g->formFactor == XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY);
	*s = 7;
	return XR_SUCCESS;
}
static XrResult fGetSystemProperties(XrInstance i, XrSystemId s, XrSystemProperties *p) {
	WANT(i && s == 7); KIND(p, XR_TYPE_SYSTEM_PROPERTIES);
	strcpy(p->systemName, "Test headset");
	p->graphicsProperties = (XrSystemGraphicsProperties){ 4096, 4096, 16 };
	if (p->next) { XrSystemHandTrackingPropertiesEXT *h = p->next; KIND(h, XR_TYPE_SYSTEM_HAND_TRACKING_PROPERTIES_EXT); h->supportsHandTracking = XR_TRUE; }
	return XR_SUCCESS;
}
static XrResult fEnumerateViewConfigurationViews(XrInstance i, XrSystemId s, XrViewConfigurationType t, uint32_t cap, uint32_t *n, XrViewConfigurationView *v) {
	WANT(i && s == 7 && n && t == XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO);
	*n = 2;
	if (!cap) return XR_SUCCESS;
	WANT(cap >= 2);
	for (int k = 0; k < 2; k++) { KIND(&v[k], XR_TYPE_VIEW_CONFIGURATION_VIEW); v[k].recommendedImageRectWidth = WIDE; v[k].recommendedImageRectHeight = HIGH; v[k].maxImageRectWidth = v[k].maxImageRectHeight = 4096; v[k].recommendedSwapchainSampleCount = 1; v[k].maxSwapchainSampleCount = 4; }
	return XR_SUCCESS;
}
static XrResult fEnumerateEnvironmentBlendModes(XrInstance i, XrSystemId s, XrViewConfigurationType t, uint32_t cap, uint32_t *n, XrEnvironmentBlendMode *b) {
	WANT(i && s == 7 && n && t == XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO);
	*n = 1;
	if (cap) b[0] = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
	return XR_SUCCESS;
}
static XrResult fNeedsGL(XrInstance i, XrSystemId s, XrGraphicsRequirementsOpenGLKHR *r) {
	WANT(i && s == 7); KIND(r, XR_TYPE_GRAPHICS_REQUIREMENTS_OPENGL_KHR);
	r->minApiVersionSupported = XR_MAKE_VERSION(4, 0, 0); r->maxApiVersionSupported = XR_MAKE_VERSION(4, 6, 0);
	x.asked = 1; x.es = 0;
	return XR_SUCCESS;
}
static XrResult fNeedsES(XrInstance i, XrSystemId s, XrGraphicsRequirementsOpenGLESKHR *r) {
	WANT(i && s == 7); KIND(r, XR_TYPE_GRAPHICS_REQUIREMENTS_OPENGL_ES_KHR);
	r->minApiVersionSupported = XR_MAKE_VERSION(3, 0, 0); r->maxApiVersionSupported = XR_MAKE_VERSION(3, 2, 0);
	x.asked = 1; x.es = 1;
	return XR_SUCCESS;
}
static XrResult fCreateSession(XrInstance i, const XrSessionCreateInfo *c, XrSession *s) {
#ifdef __ANDROID__
	const XrGraphicsBindingOpenGLESAndroidKHR *g = c ? c->next : 0;
	KIND(g, XR_TYPE_GRAPHICS_BINDING_OPENGL_ES_ANDROID_KHR);
	WANT(x.es && g->config && g->context == eglGetCurrentContext());
#define FIND eglGetProcAddress
#else
	const XrGraphicsBindingEGLMNDX *g = c ? c->next : 0;
	KIND(g, XR_TYPE_GRAPHICS_BINDING_EGL_MNDX);
	WANT(g->getProcAddress);
#define FIND g->getProcAddress
#endif
	WANT(i && s && !x.session && x.asked); KIND(c, XR_TYPE_SESSION_CREATE_INFO);
	WANT(c->systemId == 7 && g->display && g->context);
#define GET(name) WANT((*(void **)&gl.name = (void *)FIND("gl" #name)))
	GET(GenTextures); GET(BindTexture); GET(TexStorage2D); GET(DeleteTextures); GET(GenFramebuffers); GET(BindFramebuffer); GET(FramebufferTexture2D); GET(ReadPixels);
	x.session = 1;
	say_state(XR_SESSION_STATE_IDLE);
	say_state(XR_SESSION_STATE_READY);
	*s = (XrSession)1;
	return XR_SUCCESS;
}
static XrResult fDestroySession(XrSession s) {
	WANT(s && x.session);
	gl.DeleteTextures(IMAGES, x.images);
	SAY("headset: %d pictures\n", x.n_given);
	x.session = x.running = x.attached = x.chain = 0;
	return XR_SUCCESS;
}
static XrResult fBeginSession(XrSession s, const XrSessionBeginInfo *b) {
	WANT(s && !x.running && x.state == XR_SESSION_STATE_READY); KIND(b, XR_TYPE_SESSION_BEGIN_INFO);
	WANT(b->primaryViewConfigurationType == XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO);
	x.running = 1;
	say_state(XR_SESSION_STATE_SYNCHRONIZED);
	say_state(x.turn > 5 ? XR_SESSION_STATE_FOCUSED : XR_SESSION_STATE_VISIBLE);
	return XR_SUCCESS;
}
static XrResult fEndSession(XrSession s) {
	WANT(s && x.running && x.state == XR_SESSION_STATE_STOPPING);
	x.running = x.waited = x.begun = 0;
	say_state(XR_SESSION_STATE_IDLE);
	return XR_SUCCESS;
}
static XrResult fEnumerateReferenceSpaces(XrSession s, uint32_t cap, uint32_t *n, XrReferenceSpaceType *t) { (void)cap; (void)t; WANT(s && n); *n = 0; return XR_SUCCESS; }
static XrResult new_space(Space v, XrSpace *to) {
	if (x.n_spaces >= 32) return XR_ERROR_LIMIT_REACHED;
	v.used = 1;
	x.spaces[x.n_spaces++] = v;
	*to = (XrSpace)(uintptr_t)x.n_spaces;
	return XR_SUCCESS;
}
static XrResult fCreateReferenceSpace(XrSession s, const XrReferenceSpaceCreateInfo *c, XrSpace *to) {
	WANT(s && to); KIND(c, XR_TYPE_REFERENCE_SPACE_CREATE_INFO);
	WANT(c->poseInReferenceSpace.orientation.w == 1.0f);
	return new_space((Space){ .ref = c->referenceSpaceType, .action = -1, .x = c->poseInReferenceSpace.position.x, .y = c->poseInReferenceSpace.position.y, .z = c->poseInReferenceSpace.position.z }, to);
}
static XrResult fGetReferenceSpaceBoundsRect(XrSession s, XrReferenceSpaceType t, XrExtent2Df *e) { WANT(s && e && t == XR_REFERENCE_SPACE_TYPE_STAGE); *e = (XrExtent2Df){ 3, 2 }; return XR_SUCCESS; }
static XrResult fCreateActionSpace(XrSession s, const XrActionSpaceCreateInfo *c, XrSpace *to) {
	WANT(s && to); KIND(c, XR_TYPE_ACTION_SPACE_CREATE_INFO);
	int a = (int)(uintptr_t)c->action - 1;
	WANT(a >= 0 && a < x.n_actions && x.actions[a].type == XR_ACTION_TYPE_POSE_INPUT && side_of(c->subactionPath) >= 0 && c->poseInActionSpace.orientation.w == 1.0f);
	return new_space((Space){ .action = a, .side = side_of(c->subactionPath) }, to);
}
static const Space *space(XrSpace s) { uintptr_t k = (uintptr_t)s; return k && k <= (uintptr_t)x.n_spaces && x.spaces[k - 1].used ? &x.spaces[k - 1] : 0; }
/* Where each space is above the middle of the floor. Nothing here turns. */
static _Bool where(const Space *s, float to[3]) {
	float at[3] = { 0, 0, 0 };
	if (s->action >= 0) {
		const char *from = x.actions[s->action].from[s->side];
		if (!*from) return 0;
		at[0] = s->side ? 0.2f : -0.2f; at[1] = 1.2f; at[2] = -0.3f;
		if (strstr(from, "/aim/")) at[2] -= 0.05f;
	} else if (s->ref == XR_REFERENCE_SPACE_TYPE_VIEW) { at[0] = 0.1f; at[1] = 1.5f; at[2] = 0.25f; }
	else if (s->ref == XR_REFERENCE_SPACE_TYPE_LOCAL) { at[0] = x.moved; at[1] = 1.5f; }
	to[0] = at[0] + s->x; to[1] = at[1] + s->y; to[2] = at[2] + s->z;
	return 1;
}
static XrResult fLocateSpace(XrSpace s, XrSpace base, XrTime t, XrSpaceLocation *l) {
	const Space *a = space(s), *b = space(base);
	float p[3], q[3];
	WANT(a && b && t == x.now); KIND(l, XR_TYPE_SPACE_LOCATION);
	l->locationFlags = 0;
	if (!where(a, p) || !where(b, q)) return XR_SUCCESS;
	l->locationFlags = 15;
	l->pose = (XrPosef){ { 0, 0, 0, 1 }, { p[0] - q[0], p[1] - q[1], p[2] - q[2] } };
	if (l->next) { XrSpaceVelocity *v = l->next; KIND(v, XR_TYPE_SPACE_VELOCITY); v->velocityFlags = 3; v->linearVelocity = (XrVector3f){ 0, 0, -1 }; v->angularVelocity = (XrVector3f){ 0, 2, 0 }; }
	return XR_SUCCESS;
}
static XrResult fDestroySpace(XrSpace s) { WANT(space(s)); x.spaces[(uintptr_t)s - 1].used = 0; return XR_SUCCESS; }
static XrResult fEnumerateSwapchainFormats(XrSession s, uint32_t cap, uint32_t *n, int64_t *f) {
	const char *own = getenv("B2D_TEST_FORM");
	WANT(s && n);
	/* A Quest 3 has a long list, and the format that b2d wants can be the last one. */
	*n = FORMS;
	if (!cap) return XR_SUCCESS;
	WANT(cap >= FORMS);
	for (int i = 0; i < FORMS; i++) f[i] = 0x881A;
	f[FORMS - 1] = own && !strcmp(own, "rgba8") ? 0x8058 : 0x8C43;
	return XR_SUCCESS;
}
static XrResult fCreateSwapchain(XrSession s, const XrSwapchainCreateInfo *c, XrSwapchain *to) {
	WANT(s && to && !x.chain); KIND(c, XR_TYPE_SWAPCHAIN_CREATE_INFO);
	WANT((c->format == 0x8058 || c->format == 0x8C43) && c->faceCount == 1 && c->arraySize == 1 && c->mipCount == 1 && c->sampleCount == 1 && c->width == WIDE * 2 && c->height == HIGH);
	WANT(c->usageFlags & XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT);
	x.form = c->format;
	gl.GenTextures(IMAGES, x.images);
	for (int i = 0; i < IMAGES; i++) { gl.BindTexture(0x0DE1, x.images[i]); gl.TexStorage2D(0x0DE1, 1, (unsigned)x.form, WIDE * 2, HIGH); }
	gl.BindTexture(0x0DE1, 0);
	gl.GenFramebuffers(1, &x.reader);
	x.chain = 1;
	*to = (XrSwapchain)1;
	return XR_SUCCESS;
}
static XrResult fDestroySwapchain(XrSwapchain c) { WANT(c && x.chain); x.chain = 0; return XR_SUCCESS; }
static XrResult fEnumerateSwapchainImages(XrSwapchain c, uint32_t cap, uint32_t *n, XrSwapchainImageBaseHeader *im) {
	XrSwapchainImageOpenGLKHR *to = (XrSwapchainImageOpenGLKHR *)im;
	WANT(c && n && x.chain);
	*n = IMAGES;
	if (!cap) return XR_SUCCESS;
	WANT(cap >= IMAGES);
	for (int i = 0; i < IMAGES; i++) { KIND(&to[i], (x.es ? XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_ES_KHR : XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_KHR)); to[i].image = x.images[i]; }
	return XR_SUCCESS;
}
static XrResult fAcquireSwapchainImage(XrSwapchain c, const XrSwapchainImageAcquireInfo *a, uint32_t *at) {
	WANT(c && at && x.begun && !x.taken); if (a) KIND(a, XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO);
	x.image = (x.image + 1) % IMAGES;
	x.taken = 1; x.ready = 0;
	*at = (uint32_t)x.image;
	return XR_SUCCESS;
}
static XrResult fWaitSwapchainImage(XrSwapchain c, const XrSwapchainImageWaitInfo *w) { WANT(c && x.taken && !x.ready); KIND(w, XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO); x.ready = 1; return XR_SUCCESS; }
static XrResult fReleaseSwapchainImage(XrSwapchain c, const XrSwapchainImageReleaseInfo *r) { WANT(c && x.taken && x.ready); if (r) KIND(r, XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO); x.taken = 0; return XR_SUCCESS; }
static XrResult fWaitFrame(XrSession s, const XrFrameWaitInfo *w, XrFrameState *f) {
	struct timespec nap = { 0, 2000000 };
	WANT(s && x.running && !x.waited); if (w) KIND(w, XR_TYPE_FRAME_WAIT_INFO);
	KIND(f, XR_TYPE_FRAME_STATE);
	nanosleep(&nap, 0);
	x.waited = 1;
	x.turn++;
	x.now += 11111111;
	script();
	f->predictedDisplayTime = x.now; f->predictedDisplayPeriod = 11111111; f->shouldRender = !(instances == 1 && held(50, 55));
	return XR_SUCCESS;
}
static XrResult fBeginFrame(XrSession s, const XrFrameBeginInfo *b) {
	WANT(s && x.running && x.waited && !x.begun); if (b) KIND(b, XR_TYPE_FRAME_BEGIN_INFO);
	x.waited = 0; x.begun = 1;
	return XR_SUCCESS;
}
static XrPosef eye(int i) { return (XrPosef){ { 0, 0, 0, 1 }, { 0.1f + (i ? 0.032f : -0.032f), 1.5f, 0.25f } }; }
static XrFovf lens(int i) { return i ? (XrFovf){ -0.7f, 0.8f, 0.75f, -0.85f } : (XrFovf){ -0.8f, 0.7f, 0.75f, -0.85f }; }
static XrResult fEndFrame(XrSession s, const XrFrameEndInfo *e) {
	WANT(s && x.begun && !x.taken); KIND(e, XR_TYPE_FRAME_END_INFO);
	WANT(e->displayTime == x.now && e->environmentBlendMode == XR_ENVIRONMENT_BLEND_MODE_OPAQUE);
	x.begun = 0;
	if (!e->layerCount) return XR_SUCCESS;
	WANT(e->layerCount == 1 && e->layers);
	const XrCompositionLayerProjection *l = (const XrCompositionLayerProjection *)e->layers[0];
	KIND(l, XR_TYPE_COMPOSITION_LAYER_PROJECTION);
	WANT(l->viewCount == 2 && l->views && space(l->space) && space(l->space)->ref == XR_REFERENCE_SPACE_TYPE_STAGE);
	x.n_given++;
	gl.BindFramebuffer(0x8CA8, x.reader);
	gl.FramebufferTexture2D(0x8CA8, 0x8CE0, 0x0DE1, x.images[x.image], 0);
	for (int i = 0; i < 2; i++) {
		const XrCompositionLayerProjectionView *v = &l->views[i];
		XrFovf f = lens(i);
		XrPosef p = eye(i);
		XrRect2Di r;
		unsigned char c[4];
		KIND(v, XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW);
		r = v->subImage.imageRect;
		WANT(!memcmp(&v->fov, &f, sizeof f) && !memcmp(&v->pose, &p, sizeof p) && v->subImage.swapchain && !v->subImage.imageArrayIndex);
		WANT(r.extent.width > 0 && r.extent.height > 0 && r.offset.x >= 0 && r.offset.y >= 0 && r.offset.x + r.extent.width <= WIDE * 2 && r.offset.y + r.extent.height <= HIGH);
		if (x.turn != 15) continue;
		/* Straight ahead is not in the middle of the picture. The test holds a red thing there, and a green one above it. */
		for (int k = 0; k < 2; k++) {
			float up = k ? 0.3f : 0.0f, px = tanf(-f.angleLeft) / (tanf(-f.angleLeft) + tanf(f.angleRight)) * (float)r.extent.width, py = (up + tanf(-f.angleDown)) / (tanf(-f.angleDown) + tanf(f.angleUp)) * (float)r.extent.height;
			gl.ReadPixels(r.offset.x + (int)px, r.offset.y + (int)py, 1, 1, 0x1908, 0x1401, c);
			if (x.form == 0x8058) for (int j = 0; j < 3; j++) { float q = (float)c[j] / 255.0f; c[j] = (unsigned char)((q <= 0.0031308f ? q * 12.92f : 1.055f * powf(q, 1.0f / 2.4f) - 0.055f) * 255.0f + 0.5f); }
			SAY("headset: eye %d sees %02X%02X%02X %s\n", i, c[0] & 0xF8, c[1] & 0xF8, c[2] & 0xF8, k ? "above" : "ahead");
		}
	}
	gl.BindFramebuffer(0x8CA8, 0);
	return XR_SUCCESS;
}
static XrResult fLocateViews(XrSession s, const XrViewLocateInfo *l, XrViewState *st, uint32_t cap, uint32_t *n, XrView *v) {
	WANT(s && n && cap >= 2); KIND(l, XR_TYPE_VIEW_LOCATE_INFO); KIND(st, XR_TYPE_VIEW_STATE);
	WANT(l->displayTime == x.now && space(l->space));
	st->viewStateFlags = 15;
	*n = 2;
	for (int i = 0; i < 2; i++) { KIND(&v[i], XR_TYPE_VIEW); v[i].pose = eye(i); v[i].fov = lens(i); }
	return XR_SUCCESS;
}
static XrResult fCreateActionSet(XrInstance i, const XrActionSetCreateInfo *c, XrActionSet *to) { WANT(i && to); KIND(c, XR_TYPE_ACTION_SET_CREATE_INFO); WANT(*c->actionSetName && *c->localizedActionSetName); *to = (XrActionSet)1; return XR_SUCCESS; }
static XrResult fCreateAction(XrActionSet s, const XrActionCreateInfo *c, XrAction *to) {
	WANT(s && to && !x.attached && x.n_actions < 16); KIND(c, XR_TYPE_ACTION_CREATE_INFO);
	WANT(*c->actionName && *c->localizedActionName && strlen(c->actionName) < 64 && c->countSubactionPaths == 2 && side_of(c->subactionPaths[0]) == 0 && side_of(c->subactionPaths[1]) == 1);
	for (const char *p = c->actionName; *p; p++) WANT((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') || strchr("-_.", *p));
	for (int k = 0; k < x.n_actions; k++) WANT(strcmp(x.actions[k].name, c->actionName));
	strcpy(x.actions[x.n_actions].name, c->actionName);
	x.actions[x.n_actions].type = c->actionType;
	*to = (XrAction)(uintptr_t)++x.n_actions;
	return XR_SUCCESS;
}
static XrResult fSuggestInteractionProfileBindings(XrInstance i, const XrInteractionProfileSuggestedBinding *b) {
	const char *kind;
	WANT(i && !x.attached); KIND(b, XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING);
	kind = text(b->interactionProfile);
	WANT(kind && !strncmp(kind, "/interaction_profiles/", 22) && b->countSuggestedBindings);
	for (uint32_t k = 0; k < b->countSuggestedBindings; k++) {
		const char *p = text(b->suggestedBindings[k].binding);
		int a = (int)(uintptr_t)b->suggestedBindings[k].action - 1;
		WANT(p && a >= 0 && a < x.n_actions && (!strncmp(p, "/user/hand/left/", 16) || !strncmp(p, "/user/hand/right/", 17)));
		WANT((x.actions[a].type == XR_ACTION_TYPE_POSE_INPUT) == (strstr(p, "/pose") != 0) && (x.actions[a].type == XR_ACTION_TYPE_VIBRATION_OUTPUT) == (strstr(p, "/output/haptic") != 0));
		if (!strcmp(kind + 22, instances == 1 ? "oculus/touch_controller" : "ext/hand_interaction_ext")) strcpy(x.actions[a].from[strstr(p, "/right/") != 0], p);
	}
	return XR_SUCCESS;
}
static XrResult fAttachSessionActionSets(XrSession s, const XrSessionActionSetsAttachInfo *a) { WANT(s && !x.attached); KIND(a, XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO); WANT(a->countActionSets == 1); x.attached = 1; return XR_SUCCESS; }
static XrResult fGetCurrentInteractionProfile(XrSession s, XrPath top, XrInteractionProfileState *p) {
	WANT(s && x.attached && side_of(top) >= 0); KIND(p, XR_TYPE_INTERACTION_PROFILE_STATE);
	return fStringToPath((XrInstance)1, instances == 1 ? "/interaction_profiles/oculus/touch_controller" : "/interaction_profiles/ext/hand_interaction_ext", &p->interactionProfile);
}
static XrResult fSyncActions(XrSession s, const XrActionsSyncInfo *a) { WANT(s && x.attached); KIND(a, XR_TYPE_ACTIONS_SYNC_INFO); WANT(a->countActiveActionSets == 1 && a->activeActionSets[0].actionSet); return x.state == XR_SESSION_STATE_FOCUSED ? XR_SUCCESS : XR_SESSION_NOT_FOCUSED; }
static XrResult ask_state(XrSession s, const XrActionStateGetInfo *g, XrActionType type, const char **from) {
	WANT(s && x.attached); KIND(g, XR_TYPE_ACTION_STATE_GET_INFO);
	int a = (int)(uintptr_t)g->action - 1;
	WANT(a >= 0 && a < x.n_actions && x.actions[a].type == type && side_of(g->subactionPath) >= 0);
	*from = x.actions[a].from[side_of(g->subactionPath)];
	return XR_SUCCESS;
}
#define STATE(name, Kind, TYPE, value) static XrResult name(XrSession s, const XrActionStateGetInfo *g, Kind *v) { const char *from = ""; XrResult r = ask_state(s, g, TYPE, &from); if (r) return r; \
	v->isActive = *from && x.state == XR_SESSION_STATE_FOCUSED; value; return XR_SUCCESS; }
STATE(fGetActionStateBoolean, XrActionStateBoolean, XR_ACTION_TYPE_BOOLEAN_INPUT, v->currentState = input(from) > 0.5f)
STATE(fGetActionStateFloat, XrActionStateFloat, XR_ACTION_TYPE_FLOAT_INPUT, v->currentState = input(from))
STATE(fGetActionStateVector2f, XrActionStateVector2f, XR_ACTION_TYPE_VECTOR2F_INPUT, v->currentState = (strstr(from, "/left/") && held(35, 40) ? (XrVector2f){ 0.5f, -0.25f } : (XrVector2f){ 0, 0 }))
STATE(fGetActionStatePose, XrActionStatePose, XR_ACTION_TYPE_POSE_INPUT, (void)0)
static XrResult fApplyHapticFeedback(XrSession s, const XrHapticActionInfo *h, const XrHapticBaseHeader *b) {
	const XrHapticVibration *v = (const XrHapticVibration *)b;
	WANT(s && x.attached); KIND(h, XR_TYPE_HAPTIC_ACTION_INFO); KIND(v, XR_TYPE_HAPTIC_VIBRATION);
	WANT(v->amplitude >= 0 && v->amplitude <= 1 && v->duration > 0 && side_of(h->subactionPath) >= 0);
	SAY("headset: shakes hand %d, %d of 100, for %d ms\n", side_of(h->subactionPath), (int)(v->amplitude * 100 + 0.5f), (int)(v->duration / 1000000));
	return XR_SUCCESS;
}
static XrResult fStopHapticFeedback(XrSession s, const XrHapticActionInfo *h) { WANT(s && x.attached); KIND(h, XR_TYPE_HAPTIC_ACTION_INFO); return XR_SUCCESS; }
static XrResult fCreateHandTrackerEXT(XrSession s, const XrHandTrackerCreateInfoEXT *c, XrHandTrackerEXT *to) { WANT(s && to); KIND(c, XR_TYPE_HAND_TRACKER_CREATE_INFO_EXT); *to = (XrHandTrackerEXT)(uintptr_t)c->hand; return XR_SUCCESS; }
static XrResult fDestroyHandTrackerEXT(XrHandTrackerEXT t) { WANT(t); return XR_SUCCESS; }
static XrResult fLocateHandJointsEXT(XrHandTrackerEXT t, const XrHandJointsLocateInfoEXT *l, XrHandJointLocationsEXT *to) {
	WANT(t && to->jointCount == 26 && l->time == x.now); KIND(l, XR_TYPE_HAND_JOINTS_LOCATE_INFO_EXT); KIND(to, XR_TYPE_HAND_JOINT_LOCATIONS_EXT);
	to->isActive = (uintptr_t)t == XR_HAND_LEFT_EXT;
	for (int i = 0; i < 26; i++) to->jointLocations[i] = (XrHandJointLocationEXT){ 15, { { 0, 0, 0, 1 }, { -0.2f + (float)i * 0.005f, 1.2f, -0.3f } }, 0.01f };
	return XR_SUCCESS;
}

#ifdef __ANDROID__
static _Bool started;
static XrResult fInitializeLoaderKHR(const XrLoaderInitInfoBaseHeaderKHR *b) {
	const XrLoaderInitInfoAndroidKHR *a = (const XrLoaderInitInfoAndroidKHR *)b;
	KIND(a, XR_TYPE_LOADER_INIT_INFO_ANDROID_KHR);
	WANT(a->applicationVM && a->applicationContext);
	started = 1;
	return XR_SUCCESS;
}
#define CARDS "XR_KHR_opengl_es_enable", "XR_KHR_android_create_instance"
#else
#define CARDS "XR_KHR_opengl_enable", "XR_KHR_opengl_es_enable", "XR_MNDX_egl_enable"
#endif
static const char *const extensions[] = { CARDS, "XR_EXT_hand_tracking", "XR_EXT_hand_interaction", "XR_KHR_visibility_mask" };
static XrResult fEnumerateInstanceExtensionProperties(const char *layer, uint32_t cap, uint32_t *n, XrExtensionProperties *p) {
	WANT(!layer && n);
	*n = sizeof extensions / sizeof *extensions;
	if (!cap) return XR_SUCCESS;
	WANT(cap >= *n);
	for (uint32_t i = 0; i < *n; i++) { KIND(&p[i], XR_TYPE_EXTENSION_PROPERTIES); strcpy(p[i].extensionName, extensions[i]); p[i].extensionVersion = 1; }
	return XR_SUCCESS;
}
static XrResult fCreateInstance(const XrInstanceCreateInfo *c, XrInstance *to) {
	WANT(to && !x.made); KIND(c, XR_TYPE_INSTANCE_CREATE_INFO);
	WANT(*c->applicationInfo.applicationName && XR_VERSION_MAJOR(c->applicationInfo.apiVersion) == 1);
	for (uint32_t i = 0; i < c->enabledExtensionCount; i++) {
		_Bool known = 0;
		for (size_t k = 0; k < sizeof extensions / sizeof *extensions; k++) known = known || !strcmp(extensions[k], c->enabledExtensionNames[i]);
		WANT(known);
	}
#ifdef __ANDROID__
	const XrInstanceCreateInfoAndroidKHR *a = c->next;
	KIND(a, XR_TYPE_INSTANCE_CREATE_INFO_ANDROID_KHR);
	WANT(started && a->applicationVM && a->applicationActivity);
#endif
	x.made = 1;
	x.now = 1000000000;
	/* The library that finds headsets can forget this one between two instances. */
	char count[4] = { '1', 0 };
	const char *was = getenv("B2D_TEST_COUNT");
	if (was) count[0] = (char)(*was + 1);
	setenv("B2D_TEST_COUNT", count, 1);
	instances = count[0] - '0';
	*to = (XrInstance)1;
	return XR_SUCCESS;
}
static XrResult fGetInstanceProcAddr(XrInstance i, const char *name, PFN_xrVoidFunction *to) {
	static const struct { const char *name; PFN_xrVoidFunction f; } all[] = {
#define F(name) { "xr" #name, (PFN_xrVoidFunction)f##name },
		F(EnumerateInstanceExtensionProperties) F(CreateInstance) F(DestroyInstance) F(GetInstanceProperties) F(PollEvent) F(StringToPath) F(GetSystem) F(GetSystemProperties)
		F(EnumerateViewConfigurationViews) F(EnumerateEnvironmentBlendModes) F(CreateSession) F(DestroySession) F(BeginSession) F(EndSession) F(EnumerateReferenceSpaces) F(CreateReferenceSpace)
		F(GetReferenceSpaceBoundsRect) F(CreateActionSpace) F(LocateSpace) F(DestroySpace) F(EnumerateSwapchainFormats) F(CreateSwapchain) F(DestroySwapchain) F(EnumerateSwapchainImages)
		F(AcquireSwapchainImage) F(WaitSwapchainImage) F(ReleaseSwapchainImage) F(WaitFrame) F(BeginFrame) F(EndFrame) F(LocateViews) F(CreateActionSet) F(CreateAction)
		F(SuggestInteractionProfileBindings) F(AttachSessionActionSets) F(GetCurrentInteractionProfile) F(SyncActions) F(GetActionStateBoolean) F(GetActionStateFloat) F(GetActionStateVector2f)
		F(GetActionStatePose) F(ApplyHapticFeedback) F(StopHapticFeedback) F(CreateHandTrackerEXT) F(DestroyHandTrackerEXT) F(LocateHandJointsEXT)
		{ "xrGetOpenGLGraphicsRequirementsKHR", (PFN_xrVoidFunction)fNeedsGL }, { "xrGetOpenGLESGraphicsRequirementsKHR", (PFN_xrVoidFunction)fNeedsES }, { "xrGetInstanceProcAddr", (PFN_xrVoidFunction)fGetInstanceProcAddr }
	};
	(void)i;
	*to = 0;
#ifdef __ANDROID__
	if (!strcmp(name, "xrInitializeLoaderKHR")) { *to = (PFN_xrVoidFunction)fInitializeLoaderKHR; return XR_SUCCESS; }
#endif
	for (size_t k = 0; k < sizeof all / sizeof *all; k++) if (!strcmp(all[k].name, name)) { *to = all[k].f; return XR_SUCCESS; }
	return XR_ERROR_FUNCTION_UNSUPPORTED;
}
#ifdef __ANDROID__
XRAPI_ATTR XrResult XRAPI_CALL xrGetInstanceProcAddr(XrInstance i, const char *name, PFN_xrVoidFunction *to) { return fGetInstanceProcAddr(i, name, to); }
#endif
XRAPI_ATTR XrResult XRAPI_CALL xrNegotiateLoaderRuntimeInterface(const XrNegotiateLoaderInfo *we, XrNegotiateRuntimeRequest *to) {
	WANT(we && to && we->structType == XR_LOADER_INTERFACE_STRUCT_LOADER_INFO && we->structSize == sizeof *we && to->structType == XR_LOADER_INTERFACE_STRUCT_RUNTIME_REQUEST && to->structSize == sizeof *to);
	to->runtimeInterfaceVersion = 1;
	to->runtimeApiVersion = XR_MAKE_VERSION(1, 0, 34);
	to->getInstanceProcAddr = fGetInstanceProcAddr;
	return XR_SUCCESS;
}
