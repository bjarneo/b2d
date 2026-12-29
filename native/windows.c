/* Windows: its OpenGL library has only the functions of 1995. The driver gives the others when there is a context.
   So each of them is one jump here, to the place that the driver told. */
#ifdef _WIN32
#include <SDL3/SDL.h>

#define ALL(X) \
	X(glActiveTexture) X(glAttachShader) X(glBindBuffer) X(glBindBufferBase) X(glBindBufferRange) X(glBindFramebuffer) X(glBindRenderbuffer) \
	X(glBindVertexArray) X(glBindVertexBuffer) X(glBlendEquation) X(glBlitFramebuffer) X(glBufferData) X(glBufferStorage) X(glBufferSubData) \
	X(glCheckFramebufferStatus) X(glClientWaitSync) X(glCompileShader) X(glCreateProgram) X(glCreateShader) X(glDeleteBuffers) X(glDeleteFramebuffers) \
	X(glDeleteProgram) X(glDeleteRenderbuffers) X(glDeleteShader) X(glDeleteSync) X(glDrawArraysInstanced) X(glDrawBuffers) X(glDrawElementsBaseVertex) \
	X(glDrawElementsInstanced) X(glEnableVertexAttribArray) X(glFenceSync) X(glFlushMappedBufferRange) X(glFramebufferRenderbuffer) \
	X(glFramebufferTexture2D) X(glFramebufferTextureLayer) X(glGenBuffers) X(glGenerateMipmap) X(glGenFramebuffers) X(glGenRenderbuffers) \
	X(glGenVertexArrays) X(glGetFramebufferAttachmentParameteriv) X(glGetProgramInfoLog) X(glGetProgramiv) X(glGetShaderInfoLog) X(glGetShaderiv) \
	X(glInvalidateFramebuffer) X(glLinkProgram) X(glMapBufferRange) X(glProgramUniform1i) X(glProgramUniform4f) X(glProgramUniform4fv) \
	X(glProgramUniform4ui) X(glRenderbufferStorage) X(glRenderbufferStorageMultisample) X(glShaderSource) X(glTexStorage2D) X(glTexStorage3D) \
	X(glTexSubImage3D) X(glUniform4iv) X(glUnmapBuffer) X(glUseProgram) X(glVertexAttribBinding) X(glVertexAttribFormat) X(glVertexAttribIFormat) \
	X(glVertexBindingDivisor)
/* What the driver does not have does nothing and gives 0. b2d looks at the version before it uses anything. */
static Uint64 nothing(void) { return 0; }

#ifdef __aarch64__
#define JUMP(name) "adrp x16, b2d_at_" #name "\nldr x16, [x16, :lo12:b2d_at_" #name "]\nbr x16"
#else
#define JUMP(name) "jmp *b2d_at_" #name "(%rip)"
#endif
#define X(name) void *b2d_at_##name = (void *)nothing; __attribute__((naked)) void name(void) { __asm__(JUMP(name)); }
ALL(X)
#undef X

void b2d_gl_load(void) {
	void *at;
#define X(name) at = (void *)SDL_GL_GetProcAddress(#name); b2d_at_##name = at ? at : (void *)nothing;
	ALL(X)
#undef X
}

#ifdef __x86_64__
/* What the processor can do, for `__builtin_cpu_supports`. The library of the compiler has this on other systems.
   The bits are those of GCC and clang. AVX also needs a system that keeps its wide registers. */
#include <cpuid.h>
struct { unsigned vendor, type, subtype, features[1]; } __cpu_model;
unsigned __cpu_features2[4];
__attribute__((constructor)) int __cpu_indicator_init(void) {
	unsigned a, b, c, d, f, low = 0, high;
	if (__cpu_model.vendor) return 0;
	__cpu_model.vendor = 3; /* another one */
	if (!__get_cpuid(1, &a, &b, &c, &d)) return -1;
	if (c >> 27 & 1) __asm__("xgetbv" : "=a"(low), "=d"(high) : "c"(0));
	int wide = (low & 6) == 6;
	f = (d >> 15 & 1) | (d >> 23 & 1) << 1 | (c >> 23 & 1) << 2 | (d >> 25 & 1) << 3 | (d >> 26 & 1) << 4 | (c & 1) << 5 | (c >> 9 & 1) << 6 | (c >> 19 & 1) << 7 | (c >> 20 & 1) << 8;
	if (wide) f |= (c >> 28 & 1) << 9 | (c >> 12 & 1) << 14;
	if (wide && __get_cpuid_count(7, 0, &a, &b, &c, &d)) f |= (b >> 5 & 1) << 10;
	__cpu_model.features[0] = f;
	return 0;
}
#endif

/* A program without a window for text: what it prints goes to a file, NAME.log in the folder for temporary files.
   So a player can send it after a crash. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
__attribute__((constructor)) static void keep_words(void) {
	WCHAR exe[4096], path[4200], *name = exe, *dot = 0;
	HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE), err = GetStdHandle(STD_ERROR_HANDLE);
	DWORD n = GetModuleFileNameW(NULL, exe, 4096), room = GetTempPathW(4096, path);
	SECURITY_ATTRIBUTES pass = { sizeof pass, NULL, TRUE };
	if ((out && out != INVALID_HANDLE_VALUE) || (err && err != INVALID_HANDLE_VALUE) || !n || n >= 4096 || !room || room >= 4096) return;
	for (WCHAR *c = exe; *c; c++) { if (*c == '\\' || *c == '/') { name = c + 1; dot = 0; } else if (*c == '.') dot = c; }
	if (dot) *dot = 0;
	if (lstrlenW(name) > 90) name[90] = 0;
	lstrcatW(path, name);
	lstrcatW(path, L".log");
	HANDLE to = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &pass, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if (to == INVALID_HANDLE_VALUE) return;
	SetStdHandle(STD_OUTPUT_HANDLE, to);
	SetStdHandle(STD_ERROR_HANDLE, to);
}

/* A laptop with two graphics chips takes the fast one for a program with these. */
__declspec(dllexport) unsigned long NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
#endif
