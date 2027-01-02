/* B2D_SHARE=3: another program shows this game in its own window, and the player plays there.
   The game runs as in a window of its own: with its clock, its chance and its sound. Only the window is not there. Its pictures
   are memory of the graphics card that both programs see, so the processor copies nothing. 3 is the number of an open socket.
   `docs/tools.md` says what goes over it. */
#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif
#include <SDL3/SDL.h>
#include <string.h>

#if defined(__linux__) && !defined(__ANDROID__)
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>

/* The names of OpenGL, EGL and libgbm that this needs. Their headers are not on every system that builds a game. */
typedef unsigned int GLenum;
extern void glBindFramebuffer(GLenum, unsigned);
extern void glBindRenderbuffer(GLenum, unsigned);
extern void glBindTexture(GLenum, unsigned);
extern void glBlitFramebuffer(int, int, int, int, int, int, int, int, unsigned, GLenum);
extern GLenum glCheckFramebufferStatus(GLenum);
extern void glClear(unsigned);
extern void glClearColor(float, float, float, float);
extern GLenum glClientWaitSync(void *, unsigned, uint64_t);
extern void glColorMask(unsigned char, unsigned char, unsigned char, unsigned char);
extern void glDeleteFramebuffers(int, const unsigned *);
extern void glDeleteRenderbuffers(int, const unsigned *);
extern void glDeleteSync(void *);
extern void glDeleteTextures(int, const unsigned *);
extern void glDisable(GLenum);
extern void glEnable(GLenum);
extern void *glFenceSync(GLenum, unsigned);
extern void glFramebufferRenderbuffer(GLenum, GLenum, GLenum, unsigned);
extern void glFramebufferTexture2D(GLenum, GLenum, GLenum, unsigned, int);
extern void glGenFramebuffers(int, unsigned *);
extern void glGenRenderbuffers(int, unsigned *);
extern void glGenTextures(int, unsigned *);
extern void glGetIntegerv(GLenum, int *);
extern unsigned char glIsEnabled(GLenum);
extern void glRenderbufferStorage(GLenum, GLenum, int, int);
enum { READ = 0x8CA8, DRAW = 0x8CA9, TEXTURE = 0x0DE1, TEXTURE_NOW = 0x8069, STORE = 0x8D41, STORE_NOW = 0x8CA7, SCISSOR = 0x0C11, WHOLE = 0x8CD5 };
enum { EGL_WIDTH = 0x3057, EGL_HEIGHT = 0x3056, EGL_NONE = 0x3038, EGL_DEVICE = 0x322C, EGL_CARD = 0x3233, EGL_NODE = 0x3377, EGL_EXTENSIONS = 0x3055, EGL_DRAW = 0x3059 };
enum { ARGB8888 = 0x34325241, GBM_RENDERING = 4, GBM_LINEAR = 16 };

static struct {
	SDL_FunctionPointer (*find)(const char *);
	void *(*create_image)(void *, void *, unsigned, void *, const int *);
	unsigned (*destroy_image)(void *, void *);
	void (*texture)(GLenum, void *);
	void *(*create_surface)(void *, void *, const int *);
	unsigned (*destroy_surface)(void *, void *);
	unsigned (*make_current)(void *, void *, void *, void *);
	void *(*context)(void), *(*surface)(int);
	unsigned (*device)(void *, int, intptr_t *);
	const char *(*device_says)(void *, int);
	void *(*gbm)(int);
	void *(*bo)(void *, uint32_t, uint32_t, uint32_t, uint32_t);
	void (*bo_done)(void *);
	uint32_t (*bo_stride)(void *);
	uint32_t (*bo_offset)(void *, int);
	uint64_t (*bo_modifier)(void *);
	int (*bo_fd)(void *);
} call;

/* One goes to the window, one waits for it, and the game draws into the third one. */
enum { BUFFERS = 3 };
/* The other program can have no time for a picture, such as while nobody sees its window. Then the game goes on after this time. */
#define PATIENCE (50 * SDL_NS_PER_MS)
typedef struct { void *bo, *image; unsigned texture, fbo; int fd, used; } Buffer;
typedef struct { Buffer all[BUFFERS]; void *surface; int w, h; unsigned stride, offset; } Set;
static struct {
	int looked, socket, on, gone, turn, caught;
	SDL_Window *window;
	void *display, *config, *card;
	float scale;
	Set now;
	/* The surface of the window that nobody sees. The game draws into it until the first new size. */
	void *first;
	/* A size that did not work. The game tries it again at `again`, and each time it waits longer. */
	struct { int w, h; float scale; uint64_t again, wait; } wants;
	/* Each new size gives the buffers another number. */
	unsigned number;
	/* A chip with OpenGL ES turns a picture with smooth edges only from a plain one. */
	int plain;
	unsigned plain_fbo, plain_store;
	SDL_IOStream *words;
} s = { .socket = -1 };

/* Send a message, and the files with it. 1 when it went, 0 when the other program does not read, and -1 when the message is too long
   or nobody is there. */
static int tell(const void *text, size_t n, const int *files, int many) {
	char room[CMSG_SPACE(sizeof(int) * BUFFERS)] = { 0 };
	struct iovec part = { (void *)text, n };
	struct msghdr m = { .msg_iov = &part, .msg_iovlen = 1 };
	ssize_t sent;
	if (many) {
		struct cmsghdr *c;
		m.msg_control = room;
		m.msg_controllen = CMSG_SPACE(sizeof(int) * (size_t)many);
		c = CMSG_FIRSTHDR(&m);
		c->cmsg_level = SOL_SOCKET;
		c->cmsg_type = SCM_RIGHTS;
		c->cmsg_len = CMSG_LEN(sizeof(int) * (size_t)many);
		memcpy(CMSG_DATA(c), files, sizeof(int) * (size_t)many);
	}
	do sent = sendmsg(s.socket, &m, MSG_DONTWAIT | MSG_NOSIGNAL); while (sent < 0 && errno == EINTR);
	if (sent >= 0) return 1;
	if (errno == EAGAIN || errno == EWOULDBLOCK || errno == ENOBUFS) return 0;
	if (errno != EMSGSIZE) s.gone = 1;
	return -1;
}
/* Say why it does not work, so that the other program can show the game in another way. */
static int no(const char *why) {
	char text[200];
	int n = SDL_snprintf(text, sizeof text, "NO %s", why);
	SDL_Log("b2d: cannot share the pictures: %s", why);
	tell(text, (size_t)n, 0, 0);
	return 0;
}

/* Take what the other program says: `next` wants a picture, and `free 1:2` gives buffer 2 of the first size back.
   Wait at most `ns` for the first message. */
static void hear(uint64_t ns) {
	struct pollfd p = { s.socket, POLLIN, 0 };
	struct timespec t = { (time_t)(ns / SDL_NS_PER_SECOND), (long)(ns % SDL_NS_PER_SECOND) };
	char text[64];
	if (s.gone || (ns && ppoll(&p, 1, &t, 0) < 1)) return;
	for (;;) {
		ssize_t n = recv(s.socket, text, sizeof text - 1, MSG_DONTWAIT);
		unsigned number, i;
		if (n < 0 && errno == EINTR) continue;
		if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) return;
		if (n <= 0) { s.gone = 1; return; }
		text[n] = 0;
		if (!strcmp(text, "next")) s.turn = 1;
		else if (SDL_sscanf(text, "free %u:%u", &number, &i) == 2 && number == s.number && i < BUFFERS) s.now.all[i].used = 0;
	}
}

static void drop_set(Set *set) {
	for (int i = 0; i < BUFFERS; i++) {
		Buffer *b = &set->all[i];
		if (b->fbo) glDeleteFramebuffers(1, &b->fbo);
		if (b->texture) glDeleteTextures(1, &b->texture);
		if (b->image) call.destroy_image(s.display, b->image);
		if (b->bo) { if (b->fd >= 0) close(b->fd); call.bo_done(b->bo); }
	}
	if (set->surface) call.destroy_surface(s.display, set->surface);
	*set = (Set){ 0 };
}
static const char *make_buffer(Set *set, Buffer *b) {
	void *bo = b->bo = call.bo(s.card, (uint32_t)set->w, (uint32_t)set->h, ARGB8888, GBM_RENDERING | GBM_LINEAR);
	if (!bo) return "the graphics card gives no memory with plain rows";
	b->fd = call.bo_fd(bo);
	if (b->fd < 0 || call.bo_modifier(bo) != 0) return "the graphics card does not share its memory";
	set->stride = call.bo_stride(bo);
	set->offset = call.bo_offset(bo, 0);
	{
		/* The first plane: its file, where it starts, the length of a row, and that its rows are plain. */
		const int how[] = { EGL_WIDTH, set->w, EGL_HEIGHT, set->h, 0x3271, ARGB8888, 0x3272, b->fd, 0x3273, (int)set->offset, 0x3274, (int)set->stride, 0x3443, 0, 0x3444, 0, EGL_NONE };
		b->image = call.create_image(s.display, 0, 0x3270, 0, how);
	}
	if (!b->image) return "the driver does not draw into shared memory";
	glGenTextures(1, &b->texture);
	glBindTexture(TEXTURE, b->texture);
	call.texture(TEXTURE, b->image);
	glGenFramebuffers(1, &b->fbo);
	glBindFramebuffer(DRAW, b->fbo);
	glFramebufferTexture2D(DRAW, 0x8CE0, TEXTURE, b->texture, 0);
	return glCheckFramebufferStatus(DRAW) == WHOLE ? 0 : "the driver does not draw into shared memory";
}
/* Draw into this surface from now on. */
static int draw_on(void *surface) { return (int)call.make_current(s.display, surface, surface, call.context()); }
/* Take pictures of this size from now on. Returns why it does not work, and then the last size stays. */
static const char *take_size(int w, int h) {
	Set set = { .w = w, .h = h };
	const char *why = 0;
	int texture, fbo, store, files[BUFFERS], samples = 0;
	char text[160];
	glGetIntegerv(TEXTURE_NOW, &texture);
	glGetIntegerv(0x8CA6, &fbo);
	for (int i = 0; i < BUFFERS && !why; i++) {
		why = make_buffer(&set, &set.all[i]);
		files[i] = set.all[i].fd;
	}
	glBindTexture(TEXTURE, (unsigned)texture);
	glBindFramebuffer(DRAW, (unsigned)fbo);
	/* The window that nobody sees keeps the size that it got. So the game draws into another one of the same kind. */
	if (!why && s.now.w) {
		const int size[] = { EGL_WIDTH, w, EGL_HEIGHT, h, EGL_NONE };
		set.surface = call.create_surface(s.display, s.config, size);
		if (!set.surface || !draw_on(set.surface)) why = "the driver gives no picture of this size";
	}
	if (!why) {
		int n = SDL_snprintf(text, sizeof text, "BUFFERS %u %dx%d stride=%u offset=%u format=%u", s.number + 1, w, h, set.stride, set.offset, ARGB8888);
		/* These few bytes find no room only when the other program stands still. */
		if (tell(text, (size_t)n, files, BUFFERS) != 1) why = "nobody takes the pictures";
	}
	if (why) {
		/* The first size has the surface of the window, and not one of its own. */
		if (set.surface) draw_on(s.now.surface ? s.now.surface : s.first);
		drop_set(&set);
		return why;
	}
	s.number++;
	/* The other program keeps the memory of the last size as long as it shows it. */
	drop_set(&s.now);
	s.now = set;
	glGetIntegerv(0x80A9, &samples);
	if (samples > 0 && s.plain) {
		if (!s.plain_fbo) { glGenFramebuffers(1, &s.plain_fbo); glGenRenderbuffers(1, &s.plain_store); }
		glGetIntegerv(STORE_NOW, &store);
		glBindRenderbuffer(STORE, s.plain_store);
		glRenderbufferStorage(STORE, 0x8058, w, h);
		glBindRenderbuffer(STORE, (unsigned)store);
		glBindFramebuffer(DRAW, s.plain_fbo);
		glFramebufferRenderbuffer(DRAW, 0x8CE0, STORE, s.plain_store);
		glBindFramebuffer(DRAW, (unsigned)fbo);
	}
	return 0;
}

/* Whether another program wants the pictures. Ask before SDL opens the screen: the game then needs none. */
int b2d_share_want(void) {
	const char *way = SDL_getenv("B2D_SHARE"), *scale = SDL_getenv("B2D_SCALE");
	char *end;
	int kind = 0;
	socklen_t n = sizeof kind;
	if (s.looked) return s.socket >= 0;
	s.looked = 1;
	if (!way || !*way) return 0;
	s.socket = (int)strtol(way, &end, 10);
	if (*end || getsockopt(s.socket, SOL_SOCKET, SO_TYPE, &kind, &n) || kind != SOCK_SEQPACKET) {
		/* A game without a window that nobody sees would play for ever. */
		SDL_Log("b2d: B2D_SHARE=%s is not the number of an open socket for messages", way);
		exit(3);
	}
	fcntl(s.socket, F_SETFD, FD_CLOEXEC);
	s.scale = scale ? (float)SDL_atof(scale) : 1.0f;
	if (!(s.scale >= 0.25f && s.scale <= 8.0f)) s.scale = 1.0f;
	SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "offscreen", SDL_HINT_OVERRIDE);
	return 1;
}
/* The window and its OpenGL are there. Ends the program when it cannot share its pictures. */
void b2d_share_start(uint64_t window) {
	static const char *const nodes[] = { "/dev/dri/renderD128", "/dev/dri/renderD129" };
	const char *node = 0, *why = 0;
	SDL_SharedObject *lib;
	intptr_t device = 0;
	int w = 0, h = 0, file = -1;
	if (!b2d_share_want()) return;
	s.window = (SDL_Window *)window;
	s.display = SDL_EGL_GetCurrentDisplay();
	s.config = SDL_EGL_GetCurrentConfig();
	s.plain = strstr((const char *)((const unsigned char *(*)(GLenum))SDL_GL_GetProcAddress("glGetString"))(0x1F02), "OpenGL ES") != 0;
	lib = SDL_LoadObject("libgbm.so.1");
	if (!s.display) why = "the driver has no EGL";
	else if (!lib) why = "libgbm.so.1 is not there";
#define EGL(to, name) if (!why && !(*(SDL_FunctionPointer *)&call.to = SDL_EGL_GetProcAddress(name))) why = "the driver does not know " name
#define GBM(to, name) if (!why && !(*(SDL_FunctionPointer *)&call.to = SDL_LoadFunction(lib, name))) why = "libgbm does not know " name
	EGL(create_image, "eglCreateImageKHR");
	EGL(destroy_image, "eglDestroyImageKHR");
	EGL(texture, "glEGLImageTargetTexture2DOES");
	EGL(create_surface, "eglCreatePbufferSurface");
	EGL(destroy_surface, "eglDestroySurface");
	EGL(make_current, "eglMakeCurrent");
	EGL(context, "eglGetCurrentContext");
	EGL(surface, "eglGetCurrentSurface");
	GBM(gbm, "gbm_create_device");
	GBM(bo, "gbm_bo_create");
	GBM(bo_done, "gbm_bo_destroy");
	GBM(bo_stride, "gbm_bo_get_stride");
	GBM(bo_offset, "gbm_bo_get_offset");
	GBM(bo_modifier, "gbm_bo_get_modifier");
	GBM(bo_fd, "gbm_bo_get_fd");
	if (!why) {
		/* The memory must be on the graphics card that draws. */
		*(SDL_FunctionPointer *)&call.device = SDL_EGL_GetProcAddress("eglQueryDisplayAttribEXT");
		*(SDL_FunctionPointer *)&call.device_says = SDL_EGL_GetProcAddress("eglQueryDeviceStringEXT");
		if (call.device && call.device_says && call.device(s.display, EGL_DEVICE, &device)) {
			node = call.device_says((void *)device, EGL_NODE);
			if (!node) node = call.device_says((void *)device, EGL_CARD);
		}
		if (node) file = open(node, O_RDWR | O_CLOEXEC);
		for (int i = 0; file < 0 && !node && i < 2; i++) file = open(nodes[i], O_RDWR | O_CLOEXEC);
		if (file < 0) why = "there is no graphics card in /dev/dri";
		else if (!(s.card = call.gbm(file))) why = "libgbm does not know the graphics card";
	}
	if (!why) {
		/* A driver that draws without a graphics card gives each picture late, and a window of the game itself is better then. */
		const char *more = device ? call.device_says((void *)device, EGL_EXTENSIONS) : 0;
		const char *name = (const char *)((const unsigned char *(*)(GLenum))SDL_GL_GetProcAddress("glGetString"))(0x1F01);
		if ((more && strstr(more, "EGL_MESA_device_software")) || (name && (strstr(name, "llvmpipe") || strstr(name, "softpipe")))) why = "the processor draws here, and no graphics card does";
	}
	if (!why) {
		s.first = call.surface(EGL_DRAW);
		SDL_GetWindowSizeInPixels(s.window, &w, &h);
		why = take_size(w, h);
	}
	s.words = why ? 0 : SDL_IOFromDynamicMem();
	if (why || !s.words) {
		no(why ? why : "there is no memory");
		exit(3);
	}
	s.on = 1;
}
int b2d_share_on(void) { return s.on; }
/* The size of the picture in pixels, and how many pixels one unit of the desktop has. */
void b2d_share_view(int *w, int *h) { *w = s.now.w; *h = s.now.h; }
float b2d_share_scale(void) { return s.scale; }
/* Another size, between two frames. 1 when the game must look at its window again. */
int b2d_share_resize(int w, int h, float scale) {
	const char *why = 0;
	int tries = s.wants.w == w && s.wants.h == h;
	if (!s.on || w < 16 || h < 16 || w > 16384 || h > 16384) return 0;
	if (!(scale >= 0.25f && scale <= 8.0f)) scale = s.scale;
	if ((w != s.now.w || h != s.now.h) && (why = take_size(w, h))) {
		if (!tries) SDL_Log("b2d: no pictures of %dx%d yet: %s", w, h, why);
		s.wants.w = w;
		s.wants.h = h;
		s.wants.scale = scale;
		/* A graphics card without memory must not get the same question in each frame. */
		s.wants.wait = tries ? SDL_min(s.wants.wait * 2, 4 * SDL_NS_PER_SECOND) : SDL_NS_PER_SECOND / 20;
		s.wants.again = SDL_GetTicksNS() + s.wants.wait;
		return 0;
	}
	s.wants.w = 0;
	s.scale = scale;
	return 1;
}
/* Try the size again that did not work. 1 when it works now, and then the game must look at its window again. */
int b2d_share_again(void) {
	return s.wants.w && SDL_GetTicksNS() >= s.wants.again && b2d_share_resize(s.wants.w, s.wants.h, s.wants.scale);
}
/* Whether the game wants the text that the player writes. A game with a window gets none without this. */
int b2d_share_types(void) { return !s.on || SDL_TextInputActive(s.window); }
/* The game wants only the way of the mouse. Nobody can catch a mouse without a window, so the other program does it. */
void b2d_share_catch(_Bool on) { s.caught = on; }
/* Shake the gamepad that the other program reads. */
int b2d_share_rumble(unsigned pad, float low, float high, unsigned ms) {
	char text[80];
	int n = SDL_snprintf(text, sizeof text, "RUMBLE %u %.3f %.3f %u", pad, low, high, ms);
	return s.on && tell(text, (size_t)n, 0, 0) == 1;
}

/* Put the finished picture into a buffer, and wait until the graphics card is done. The first row of it is at the top. */
static int draw_into(Buffer *b) {
	int samples = 0, scissor = glIsEnabled(SCISSOR), w = s.now.w, h = s.now.h;
	GLenum done;
	void *fence;
	if (scissor) glDisable(SCISSOR);
	glBindFramebuffer(READ, 0);
	if (s.plain) glGetIntegerv(0x80A9, &samples);
	if (samples > 0 && s.plain_fbo) {
		glBindFramebuffer(DRAW, s.plain_fbo);
		glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, 0x4000, 0x2600);
		glBindFramebuffer(READ, s.plain_fbo);
	}
	glBindFramebuffer(DRAW, b->fbo);
	glBlitFramebuffer(0, 0, w, h, 0, h, w, 0, 0x4000, 0x2600);
	/* A window has no holes. */
	glColorMask(0, 0, 0, 1);
	glClearColor(0, 0, 0, 1);
	glClear(0x4000);
	glColorMask(1, 1, 1, 1);
	/* The game sets the colour of its ground at the start of each frame. */
	glBindFramebuffer(0x8D40, 0);
	if (scissor) glEnable(SCISSOR);
	fence = glFenceSync(0x9117, 0);
	/* Without a fence, the picture is not safe. A graphics card that takes longer than this has other trouble. */
	done = fence ? glClientWaitSync(fence, 1, SDL_NS_PER_SECOND) : 0;
	glDeleteSync(fence);
	return done == 0x911A || done == 0x911C;
}
extern int b2d_tells(void);
extern int b2d_things_to(SDL_IOStream *to);
extern void b2d_things_clear(void);
extern int b2d_tunes_to(SDL_IOStream *to);
extern unsigned b2d_heard(void);
extern unsigned b2d_cursor(void);
static void send_picture(int i) {
	const char *mouse = s.caught ? " mouse=caught" : SDL_CursorVisible() ? "" : " mouse=hidden";
	size_t head, all;
	const char *text;
	int sent;
	SDL_SeekIO(s.words, 0, SDL_IO_SEEK_SET);
	head = SDL_IOprintf(s.words, "PICTURE %u:%d heard=%u%s", s.number, i, b2d_heard(), mouse);
	if (b2d_cursor()) head += SDL_IOprintf(s.words, " cursor=%u", b2d_cursor());
	if (SDL_TextInputActive(s.window)) head += SDL_IOprintf(s.words, " types=1");
	if (b2d_tells()) { b2d_things_to(s.words); b2d_tunes_to(s.words); }
	all = (size_t)SDL_TellIO(s.words);
	text = SDL_GetPointerProperty(SDL_GetIOProperties(s.words), SDL_PROP_IOSTREAM_DYNAMIC_MEMORY_POINTER, 0);
	if (!text) return;
	sent = tell(text, all, 0, 0);
	/* A picture without its things is better than none. */
	if (sent < 0 && !s.gone) sent = tell(text, head, 0, 0);
	if (sent == 1) s.now.all[i].used = 1;
}
/* The picture is finished. Give it to the other program, and wait until that one wants the next one, as a window waits for its
   display. The game reads the keys after this, so they are as new as they can be. False when the other program is gone. */
_Bool b2d_share_give(void) {
	uint64_t until = SDL_GetTicksNS() + PATIENCE, now;
	hear(0);
	for (;;) {
		int i = 0;
		while (i < BUFFERS && s.now.all[i].used) i++;
		if (i < BUFFERS) {
			if (draw_into(&s.now.all[i])) send_picture(i);
			break;
		}
		if (s.gone || (now = SDL_GetTicksNS()) >= until) break;
		hear(until - now);
	}
	b2d_things_clear();
	while (!s.turn && !s.gone && (now = SDL_GetTicksNS()) < until) hear(until - now);
	s.turn = 0;
	return !s.gone;
}
void b2d_share_end(void) {
	if (!s.on) return;
	s.on = 0;
	drop_set(&s.now);
	SDL_CloseIO(s.words);
	close(s.socket);
	s.socket = -1;
}
#else
/* Only Linux shares pictures in this way. */
int b2d_share_want(void) { return 0; }
void b2d_share_start(uint64_t window) { (void)window; }
int b2d_share_on(void) { return 0; }
void b2d_share_view(int *w, int *h) { (void)w; (void)h; }
float b2d_share_scale(void) { return 1.0f; }
int b2d_share_resize(int w, int h, float scale) { (void)w; (void)h; (void)scale; return 0; }
int b2d_share_again(void) { return 0; }
int b2d_share_types(void) { return 1; }
int b2d_share_rumble(unsigned pad, float low, float high, unsigned ms) { (void)pad; (void)low; (void)high; (void)ms; return 0; }
void b2d_share_catch(_Bool on) { (void)on; }
_Bool b2d_share_give(void) { return 0; }
void b2d_share_end(void) {}
#endif
