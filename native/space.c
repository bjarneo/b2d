/* What 3D needs of raw memory. */
#include <SDL3/SDL.h>
#include <stdint.h>
#include <string.h>

typedef unsigned int GLenum;
extern void glBindBuffer(GLenum, unsigned);
extern void glBufferData(GLenum, int64_t, const void *, GLenum);
extern void *glMapBufferRange(GLenum, int64_t, int64_t, unsigned);
extern void glFlushMappedBufferRange(GLenum, int64_t, int64_t);
extern unsigned char glUnmapBuffer(GLenum);

/* A corner of a mesh as the game knows it, and as the graphics card gets it. */
typedef struct { float at[3], normal[3], uv[2]; unsigned color; } Vertex;
typedef struct { unsigned bones, pull; } Pull;

static unsigned tenth(float v) {
	/* From -1 to 1 in ten bits. A number that is not a number becomes 0. */
	float k = v > 1 ? 1 : v > -1 ? v : v <= -1 ? -1 : 0;
	return (unsigned)(int)(k * 511.0f + (k < 0 ? -0.5f : 0.5f)) & 1023;
}

/* Pack positions into `pos_out` (12 B each) and attributes into `attr_out` (16 or 24 B each). */
static void pack_vertices(char *pos_out, char *attr_out, const Vertex *v, uint64_t n, const Pull *p, uint64_t pulls) {
	uint64_t step = pulls ? 24 : 16;
	for (uint64_t i = 0; i < n; i++) memcpy(pos_out + i * 12, v[i].at, 12);
	for (uint64_t i = 0; i < n; i++) {
		unsigned one[6] = { tenth(v[i].normal[0]) | tenth(v[i].normal[1]) << 10 | tenth(v[i].normal[2]) << 20, v[i].color };
		memcpy(one + 2, v[i].uv, 8);
		if (pulls) { one[4] = p[i].bones; one[5] = p[i].pull; }
		memcpy(attr_out + i * step, one, step);
	}
}

/* Fill the buffer of a mesh: first all places, then the rest. The chip reads the places alone to find out what is in the picture.
   The buffer gets new memory, so the graphics card can still draw the old corners. */
void b2d_mesh_put(unsigned buffer, const Vertex *v, uint64_t n, const Pull *p, uint64_t pulls, unsigned usage) {
	uint64_t step = pulls ? 24 : 16, size = n * (12 + step);
	char *own = 0, *to;
	/* GL_COPY_WRITE_BUFFER: no drawing uses this place. */
	glBindBuffer(0x8F37, buffer);
	glBufferData(0x8F37, (int64_t)size, 0, usage);
	if (!n) return;
	/* WRITE and INVALIDATE_BUFFER. */
	to = glMapBufferRange(0x8F37, 0, (int64_t)size, 0xA);
	if (!to) to = own = SDL_malloc(size);
	if (!to) return;
	pack_vertices(to, to + n * 12, v, n, p, pulls);
	if (own) { glBufferData(0x8F37, (int64_t)size, own, usage); SDL_free(own); }
	else glUnmapBuffer(0x8F37);
}
/* The triangles of a mesh, in 16 bits when that is enough. Returns the kind of the numbers for OpenGL.
   The buffer gets its memory as GL_ELEMENT_ARRAY_BUFFER, so bind a vertex array of the 3D part before. The driver of a Mali chip
   remembers the smallest and the largest number only for such a buffer. For any other one, it reads all numbers again for each draw. */
unsigned b2d_mesh_order(unsigned buffer, const unsigned *order, size_t n, uint64_t points, unsigned usage) {
	unsigned short *small;
	glBindBuffer(0x8893, buffer);
	if (points > 65535 || !(small = SDL_malloc(n * 2 + 2))) {
		glBufferData(0x8893, (int64_t)n * 4, order, usage);
		return 0x1405;
	}
	for (size_t i = 0; i < n; i++) small[i] = (unsigned short)order[i];
	glBufferData(0x8893, (int64_t)n * 2, small, usage);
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
void b2d_say(const char *text, uint64_t n) { SDL_Log("b2d: %.*s", (int)n, text); }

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

/* A `bool` of Blood is `_Bool` here and not `int`: only its one byte is sure when it comes on the stack, as on Windows. */
/* Bring a mesh to its place in buffers that many meshes share: `base` is its first corner and `start` its first number. */
extern void glBufferSubData(GLenum, int64_t, int64_t, const void *);
void b2d_mesh_add(unsigned points, uint64_t room, uint64_t base, const Vertex *v, size_t n, const Pull *p, size_t pulls) {
	size_t step = pulls ? 24 : 16;
	char *own = n ? SDL_malloc(n * (12 + step)) : 0, *rest = own + n * 12;
	if (!own) return;
	pack_vertices(own, rest, v, n, p, pulls);
	glBindBuffer(0x8F37, points);
	glBufferSubData(0x8F37, (int64_t)(base * 12), (int64_t)(n * 12), own);
	glBufferSubData(0x8F37, (int64_t)(room * 12 + base * step), (int64_t)(n * step), rest);
	SDL_free(own);
}
/* The numbers of its triangles, in 16 bits or in 32. A vertex array of the 3D part must be bound, as for b2d_mesh_order. */
void b2d_mesh_add_order(unsigned buffer, uint64_t start, const unsigned *order, size_t n, _Bool large) {
	glBindBuffer(0x8893, buffer);
	if (large) { glBufferSubData(0x8893, (int64_t)(start * 4), (int64_t)(n * 4), order); return; }
	unsigned short *small = n ? SDL_malloc(n * 2) : 0;
	if (!small) return;
	for (size_t i = 0; i < n; i++) small[i] = (unsigned short)order[i];
	glBufferSubData(0x8893, (int64_t)(start * 2), (int64_t)(n * 2), small);
	SDL_free(small);
}

/* Memory that the game writes and the graphics card reads. With OpenGL 4.5 it stays in reach, and with ES it opens for each scene. */
extern void glBufferStorage(GLenum, int64_t, const void *, GLenum);
uint64_t b2d_room3(unsigned buffer, uint64_t n, _Bool stays) {
	glBindBuffer(0x8F37, buffer);
	if (stays) {
		/* WRITE, PERSISTENT and COHERENT. */
		glBufferStorage(0x8F37, (int64_t)n, 0, 0xC2);
		return (uint64_t)(uintptr_t)glMapBufferRange(0x8F37, 0, (int64_t)n, 0xC2);
	}
	glBufferData(0x8F37, (int64_t)n, 0, 0x88E0);
	return 0;
}
uint64_t b2d_room3_open(unsigned buffer, uint64_t n) {
	glBindBuffer(0x8F37, buffer);
	/* WRITE, INVALIDATE_RANGE, FLUSH_EXPLICIT and UNSYNCHRONIZED: a fence says that nobody reads it any more. */
	return (uint64_t)(uintptr_t)glMapBufferRange(0x8F37, 0, (int64_t)n, 0x36);
}
/* Only the first `used` bytes go to the graphics card. */
void b2d_room3_shut(unsigned buffer, uint64_t used) {
	glBindBuffer(0x8F37, buffer);
	if (used) glFlushMappedBufferRange(0x8F37, 0, (int64_t)used);
	glUnmapBuffer(0x8F37);
}

/* Many draws with one call. OpenGL 4.5 has it, and most phones since about 2018 have it as an extension. B2D_LISTS=0 turns it off for a test. */
typedef void (SDLCALL *Draw_list)(GLenum, GLenum, const void *, int, int);
static Draw_list draw_list;
int b2d_lists(_Bool es) {
	const char *s = SDL_getenv("B2D_LISTS");
	draw_list = 0;
	if (s && *s == '0') return 0;
	if (!es) draw_list = (Draw_list)SDL_GL_GetProcAddress("glMultiDrawElementsIndirect");
	else if (SDL_GL_ExtensionSupported("GL_EXT_multi_draw_indirect") && SDL_GL_ExtensionSupported("GL_EXT_base_instance")) draw_list = (Draw_list)SDL_GL_GetProcAddress("glMultiDrawElementsIndirectEXT");
	return draw_list != 0;
}
void b2d_draw_list(unsigned kind, uint64_t at, int n) { draw_list(4, kind, (const void *)(uintptr_t)at, n, 20); }
/* One order of a mesh that does not start at the first corner of its shelf. Only pictures that look at the camera need this. */
#ifdef __wasm__
extern void js_draw_one(unsigned kind, unsigned n, uint64_t at, unsigned copies, unsigned base);
void b2d_draw_one(unsigned kind, unsigned n, uint64_t at, unsigned copies, unsigned base) { js_draw_one(kind, n, at, copies, base); }
#else
void b2d_draw_one(unsigned kind, unsigned n, uint64_t at, unsigned copies, unsigned base) {
	typedef void (SDLCALL *One)(GLenum, int, GLenum, const void *, int, int);
	static One one;
	if (!one) one = (One)SDL_GL_GetProcAddress("glDrawElementsInstancedBaseVertex");
	if (!one) one = (One)SDL_GL_GetProcAddress("glDrawElementsInstancedBaseVertexEXT");
	if (one) one(4, (int)n, kind, (const void *)(uintptr_t)at, (int)copies, (int)base);
}
#endif
