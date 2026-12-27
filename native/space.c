/* What 3D needs of raw memory. */
#include <SDL3/SDL.h>
#include <string.h>

typedef unsigned int GLenum;
extern void glBindBuffer(GLenum, unsigned);
extern void glBufferData(GLenum, long, const void *, GLenum);
extern void *glMapBufferRange(GLenum, long, long, unsigned);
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
