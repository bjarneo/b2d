/* What 3D needs of raw memory. */
#include <SDL3/SDL.h>
#include <string.h>

typedef unsigned int GLenum;
extern void glBindBuffer(GLenum, unsigned);
extern void glBufferData(GLenum, long, const void *, GLenum);
extern void *glMapBufferRange(GLenum, long, long, unsigned);
extern void glFlushMappedBufferRange(GLenum, long, long);
extern unsigned char glUnmapBuffer(GLenum);

/* A corner of a mesh as the game knows it, and as the graphics card gets it. */
typedef struct { float at[3], normal[3], uv[2]; unsigned color; } Vertex;
typedef struct { unsigned bones, pull; } Pull;

static unsigned tenth(float v) {
	/* From -1 to 1 in ten bits. A number that is not a number becomes 0. */
	float k = v > 1 ? 1 : v > -1 ? v : v <= -1 ? -1 : 0;
	return (unsigned)(int)(k * 511.0f + (k < 0 ? -0.5f : 0.5f)) & 1023;
}

/* Fill the buffer of a mesh: first all places, then the rest. The chip reads the places alone to find out what is in the picture.
   The buffer gets new memory, so the graphics card can still draw the old corners. */
void b2d_mesh_put(unsigned buffer, const Vertex *v, unsigned long n, const Pull *p, unsigned long pulls, unsigned usage) {
	unsigned long step = pulls ? 24 : 16, size = n * (12 + step);
	char *own = 0, *to;
	unsigned *rest;
	/* GL_COPY_WRITE_BUFFER: no drawing uses this place. */
	glBindBuffer(0x8F37, buffer);
	glBufferData(0x8F37, (long)size, 0, usage);
	if (!n) return;
	/* WRITE and INVALIDATE_BUFFER. */
	to = glMapBufferRange(0x8F37, 0, (long)size, 0xA);
	if (!to) to = own = SDL_malloc(size);
	if (!to) return;
	for (unsigned long i = 0; i < n; i++) memcpy(to + i * 12, v[i].at, 12);
	rest = (unsigned *)(to + n * 12);
	for (unsigned long i = 0; i < n; i++) {
		unsigned one[6] = { tenth(v[i].normal[0]) | tenth(v[i].normal[1]) << 10 | tenth(v[i].normal[2]) << 20, v[i].color };
		memcpy(one + 2, v[i].uv, 8);
		if (pulls) { one[4] = p[i].bones; one[5] = p[i].pull; }
		memcpy((char *)rest + i * step, one, step);
	}
	if (own) { glBufferData(0x8F37, (long)size, own, usage); SDL_free(own); }
	else glUnmapBuffer(0x8F37);
}
/* The triangles of a mesh, in 16 bits when that is enough. Returns the kind of the numbers for OpenGL.
   The buffer gets its memory as GL_ELEMENT_ARRAY_BUFFER, so bind a vertex array of the 3D part before. The driver of a Mali chip
   remembers the smallest and the largest number only for such a buffer. For any other one, it reads all numbers again for each draw. */
unsigned b2d_mesh_order(unsigned buffer, const unsigned *order, unsigned long n, unsigned long points, unsigned usage) {
	unsigned short *small;
	glBindBuffer(0x8893, buffer);
	if (points > 65535 || !(small = SDL_malloc(n * 2 + 2))) {
		glBufferData(0x8893, (long)n * 4, order, usage);
		return 0x1405;
	}
	for (unsigned long i = 0; i < n; i++) small[i] = (unsigned short)order[i];
	glBufferData(0x8893, (long)n * 2, small, usage);
	SDL_free(small);
	return 0x1403;
}

/* How clean the chip can keep a texture that you look along: 1 is not at all. */
extern void glGetFloatv(GLenum, float *);
float b2d_slant(void) {
	float most = 1;
	if (SDL_GL_ExtensionSupported("GL_EXT_texture_filter_anisotropic")) glGetFloatv(0x84FF, &most);
	return most;
}

/* A message for the person who makes the game. */
void b2d_say(const char *text, unsigned long n) { SDL_Log("b2d: %.*s", (int)n, text); }

/* B2D_CHECK=1 lets the driver look for mistakes in the calls of b2d, and shows them. This is slow. */
int b2d_check(void) { const char *s = SDL_getenv("B2D_CHECK"); return s && *s && *s != '0'; }
static void SDLCALL told(GLenum from, GLenum kind, unsigned id, GLenum hard, int n, const char *text, const void *user) {
	(void)id; (void)hard; (void)user;
	/* GL_DEBUG_TYPE_ERROR and UNDEFINED_BEHAVIOR. b2d itself tells about a mistake in a shader. */
	if (from != 0x8248 && (kind == 0x824C || kind == 0x824E)) SDL_Log("b2d: OpenGL has a mistake: %.*s", n, text);
}
void b2d_check_start(void) {
	typedef void (SDLCALL *Tell)(void (SDLCALL *)(GLenum, GLenum, unsigned, GLenum, int, const char *, const void *), const void *);
	typedef void (SDLCALL *Turn_on)(GLenum);
	Tell tell = (Tell)SDL_GL_GetProcAddress("glDebugMessageCallback");
	Turn_on on = (Turn_on)SDL_GL_GetProcAddress("glEnable");
	if (!tell) tell = (Tell)SDL_GL_GetProcAddress("glDebugMessageCallbackKHR");
	if (!tell || !on) return;
	on(0x92E0);
	on(0x8242);
	tell(told, 0);
}

/* Bring a mesh to its place in buffers that many meshes share: `base` is its first corner and `start` its first number. */
extern void glBufferSubData(GLenum, long, long, const void *);
void b2d_mesh_add(unsigned points, unsigned long room, unsigned long base, const Vertex *v, unsigned long n, const Pull *p, unsigned long pulls) {
	unsigned long step = pulls ? 24 : 16;
	char *own = n ? SDL_malloc(n * (12 + step)) : 0, *rest = own + n * 12;
	if (!own) return;
	for (unsigned long i = 0; i < n; i++) {
		unsigned one[6] = { tenth(v[i].normal[0]) | tenth(v[i].normal[1]) << 10 | tenth(v[i].normal[2]) << 20, v[i].color };
		memcpy(own + i * 12, v[i].at, 12);
		memcpy(one + 2, v[i].uv, 8);
		if (pulls) { one[4] = p[i].bones; one[5] = p[i].pull; }
		memcpy(rest + i * step, one, step);
	}
	glBindBuffer(0x8F37, points);
	glBufferSubData(0x8F37, (long)(base * 12), (long)(n * 12), own);
	glBufferSubData(0x8F37, (long)(room * 12 + base * step), (long)(n * step), rest);
	SDL_free(own);
}
/* The numbers of its triangles, in 16 bits or in 32. A vertex array of the 3D part must be bound, as for b2d_mesh_order. */
void b2d_mesh_add_order(unsigned buffer, unsigned long start, const unsigned *order, unsigned long n, int large) {
	glBindBuffer(0x8893, buffer);
	if (large) { glBufferSubData(0x8893, (long)(start * 4), (long)(n * 4), order); return; }
	unsigned short *small = n ? SDL_malloc(n * 2) : 0;
	if (!small) return;
	for (unsigned long i = 0; i < n; i++) small[i] = (unsigned short)order[i];
	glBufferSubData(0x8893, (long)(start * 2), (long)(n * 2), small);
	SDL_free(small);
}

/* Memory that the game writes and the graphics card reads. With OpenGL 4.5 it stays in reach, and with ES it opens for each scene. */
extern void glBufferStorage(GLenum, long, const void *, GLenum);
unsigned long b2d_room3(unsigned buffer, unsigned long n, int stays) {
	glBindBuffer(0x8F37, buffer);
	if (stays) {
		/* WRITE, PERSISTENT and COHERENT. */
		glBufferStorage(0x8F37, (long)n, 0, 0xC2);
		return (unsigned long)glMapBufferRange(0x8F37, 0, (long)n, 0xC2);
	}
	glBufferData(0x8F37, (long)n, 0, 0x88E0);
	return 0;
}
unsigned long b2d_room3_open(unsigned buffer, unsigned long n) {
	glBindBuffer(0x8F37, buffer);
	/* WRITE, INVALIDATE_RANGE, FLUSH_EXPLICIT and UNSYNCHRONIZED: a fence says that nobody reads it any more. */
	return (unsigned long)glMapBufferRange(0x8F37, 0, (long)n, 0x36);
}
/* Only the first `used` bytes go to the graphics card. */
void b2d_room3_shut(unsigned buffer, unsigned long used) {
	glBindBuffer(0x8F37, buffer);
	if (used) glFlushMappedBufferRange(0x8F37, 0, (long)used);
	glUnmapBuffer(0x8F37);
}

/* Many draws with one call. OpenGL 4.5 has it, and most phones since about 2018 have it as an extension. B2D_LISTS=0 turns it off for a test. */
typedef void (SDLCALL *Draw_list)(GLenum, GLenum, const void *, int, int);
static Draw_list draw_list;
int b2d_lists(int es) {
	const char *s = SDL_getenv("B2D_LISTS");
	draw_list = 0;
	if (s && *s == '0') return 0;
	if (!es) draw_list = (Draw_list)SDL_GL_GetProcAddress("glMultiDrawElementsIndirect");
	else if (SDL_GL_ExtensionSupported("GL_EXT_multi_draw_indirect") && SDL_GL_ExtensionSupported("GL_EXT_base_instance")) draw_list = (Draw_list)SDL_GL_GetProcAddress("glMultiDrawElementsIndirectEXT");
	return draw_list != 0;
}
void b2d_draw_list(unsigned kind, unsigned long at, int n) { draw_list(4, kind, (const void *)at, n, 20); }
/* One order of a mesh that does not start at the first corner of its shelf. Only pictures that look at the camera need this. */
void b2d_draw_one(unsigned kind, unsigned n, unsigned long at, unsigned copies, unsigned base) {
	typedef void (SDLCALL *One)(GLenum, int, GLenum, const void *, int, int);
	static One one;
	if (!one) one = (One)SDL_GL_GetProcAddress("glDrawElementsInstancedBaseVertex");
	if (!one) one = (One)SDL_GL_GetProcAddress("glDrawElementsInstancedBaseVertexEXT");
	if (one) one(4, (int)n, kind, (const void *)at, (int)copies, (int)base);
}
