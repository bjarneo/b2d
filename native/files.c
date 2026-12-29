/* A game's files: inside the program itself if it was packed, inside the app on Android, or in a folder. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <SDL3/SDL.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static const char *b2d_self_exe(char *buf, size_t cap) {
	WCHAR wide[4096];
	DWORD n = GetModuleFileNameW(NULL, wide, 4096);
	return n > 0 && n < 4096 && WideCharToMultiByte(CP_UTF8, 0, wide, -1, buf, (int)cap, NULL, NULL) > 0 ? buf : NULL;
}
#else
#include <sys/stat.h>
static const char *b2d_self_exe(char *buf, size_t cap) {
	(void)buf; (void)cap;
	return "/proc/self/exe";
}
#endif

/* A packed game is the program, then the files, then a list of them, then this. */
typedef struct { Uint64 list, count; char magic[8]; } Tail;
typedef struct { Uint64 at, size, name; } Entry; /* followed by `name` bytes */
static const char MAGIC[8] = { 'B', '2', 'D', 'P', 'A', 'C', 'K', '1' };

static struct { int looked; SDL_IOStream *io; char *list; Uint64 size, count; } pack;

static void look(void) {
	Tail t;
	Sint64 end;
	pack.looked = 1;
#ifdef __ANDROID__
	return; /* The files are in the app, and SDL reads them there. */
#endif
	char exe_buf[4096];
	const char *exe = b2d_self_exe(exe_buf, sizeof exe_buf);
	pack.io = exe ? SDL_IOFromFile(exe, "rb") : 0;
	if (!pack.io) return;
	end = SDL_GetIOSize(pack.io) - (Sint64)sizeof t;
	if (end > 0 && SDL_SeekIO(pack.io, end, SDL_IO_SEEK_SET) == end && SDL_ReadIO(pack.io, &t, sizeof t) == sizeof t
		&& !memcmp(t.magic, MAGIC, 8) && t.list < (Uint64)end) {
		pack.size = (Uint64)end - t.list;
		pack.list = SDL_malloc(pack.size);
		pack.count = t.count;
		if (SDL_SeekIO(pack.io, (Sint64)t.list, SDL_IO_SEEK_SET) >= 0 && SDL_ReadIO(pack.io, pack.list, pack.size) == pack.size) return;
		SDL_free(pack.list);
		pack.list = 0;
	}
	SDL_CloseIO(pack.io);
	pack.io = 0;
}

static int whole_path(const char *name) {
#ifdef _WIN32
	if (name[0] == '\\' || (name[0] && name[1] == ':')) return 1;
#endif
	return name[0] == '/';
}

static void *from_pack(const char *name, size_t *size) {
	size_t want = strlen(name);
	char *p = pack.list, *end = pack.list + pack.size;
	for (Uint64 i = 0; i < pack.count && p + sizeof(Entry) <= end; i++) {
		Entry e;
		memcpy(&e, p, sizeof e);
		p += sizeof e;
		if (e.name > (Uint64)(end - p)) return 0;
		if (e.name == want && !memcmp(p, name, want)) {
			/* Each read has a stream of its own, because music in the background reads at the same time. */
			char exe_buf[4096];
			const char *exe = b2d_self_exe(exe_buf, sizeof exe_buf);
			SDL_IOStream *io = exe ? SDL_IOFromFile(exe, "rb") : 0;
			char *data = io ? SDL_malloc(e.size + 1) : 0;
			if (data && (SDL_SeekIO(io, (Sint64)e.at, SDL_IO_SEEK_SET) < 0 || SDL_ReadIO(io, data, e.size) != e.size)) { SDL_free(data); data = 0; }
			if (io) SDL_CloseIO(io);
			*size = e.size;
			return data;
		}
		p += e.name;
	}
	return 0;
}

/* The list of the pack is ready after this, so that another thread can read files. */
void b2d_file_look(void) { if (!pack.looked) look(); }

/* A whole file: from the pack, else where the player is, else next to the program. */
uint64_t b2d_file(const char *path, uint64_t n, uint64_t *size) {
	char name[4096], beside[8192];
	void *data = 0;
	size_t got = 0;
	if (n > 4095) return 0;
	memcpy(name, path, n);
	name[n] = 0;
	if (!pack.looked) look();
	if (pack.list) data = from_pack(name, &got);
	if (!data) data = SDL_LoadFile(name, &got);
	if (!data && !whole_path(name) && SDL_GetBasePath()) {
		SDL_snprintf(beside, sizeof beside, "%s%s", SDL_GetBasePath(), name);
		data = SDL_LoadFile(beside, &got);
	}
	if (data && !got) {
		/* A file of the system, such as /proc/meminfo, does not tell its size. */
		SDL_IOStream *from = SDL_IOFromFile(name, "rb");
		size_t room = 0, chunk = 0;
		char *all = 0;
		while (from) {
			if (room - got < 4096) {
				char *more = SDL_realloc(all, room = room * 2 + 16384);
				if (!more) break;
				all = more;
			}
			chunk = SDL_ReadIO(from, all + got, room - got);
			if (!chunk) break;
			got += chunk;
		}
		if (from) SDL_CloseIO(from);
		if (got) { SDL_free(data); data = all; } else SDL_free(all);
	}
	*size = got;
	return (uint64_t)data;
}

static int copy(SDL_IOStream *to, const char *path, Uint64 *at, Uint64 most) {
	size_t size;
	char *data = SDL_LoadFile(path, &size);
	int ok = data != 0;
	if (ok && size > most) size = most;
	if (ok) ok = SDL_WriteIO(to, data, size) == size;
	*at += size;
	SDL_free(data);
	return ok;
}

/* B2D_PACK=folder:game.b2d writes this program and the files of a folder as one program.
   Returns 0 if nobody asked for it, 1 if it is done, 2 if it failed. */
int b2d_pack(void) {
	const char *ask = SDL_getenv("B2D_PACK"), *out = ask ? strchr(ask, ':') : 0;
	char folder[4096], path[8300];
	char **all;
	char *list;
	Uint64 at = 0, size = 0, most = ~0ull;
	int n = 0, ok;
	SDL_IOStream *to;
	Tail t;
#ifdef _WIN32
	/* C:\folder has a colon of its own. */
	if (out == ask + 1 && (out[1] == '\\' || out[1] == '/')) out = strchr(out + 1, ':');
#endif
	if (!out || !out[1]) return 0;
	SDL_strlcpy(folder, ask, (size_t)(out - ask) + 1 < sizeof folder ? (size_t)(out - ask) + 1 : sizeof folder);
	out++;
	to = SDL_IOFromFile(out, "wb");
	if (!to) { SDL_Log("b2d: cannot write %s", out); return 2; }
	/* A game that is packed already gives only its program. */
	if (!pack.looked) look();
	if (pack.list && pack.count) memcpy(&most, pack.list, 8);
	char exe_buf[4096];
	const char *exe = b2d_self_exe(exe_buf, sizeof exe_buf);
	ok = exe && copy(to, exe, &at, most);
	all = folder[0] ? SDL_GlobDirectory(folder, 0, 0, &n) : 0;
	if (folder[0] && !all) { SDL_Log("b2d: there is no folder %s", folder); ok = 0; }
	for (int i = 0; i < n; i++) size += sizeof(Entry) + strlen(all[i]) + strlen(folder) + 1;
	list = SDL_malloc(size + 1);
	size = 0;
	memset(&t, 0, sizeof t);
	for (int i = 0; ok && i < n; i++) {
		SDL_PathInfo info;
		Entry e;
		SDL_snprintf(path, sizeof path, "%s/%s", folder, all[i]);
#ifdef _WIN32
		/* A game asks for its files with / on every system. */
		for (char *c = path; *c; c++) if (*c == '\\') *c = '/';
#endif
		if (!SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_FILE) continue;
		e.at = at;
		if (!copy(to, path, &at, ~0ull)) { SDL_Log("b2d: cannot read %s", path); ok = 0; break; }
		e.size = at - e.at;
		e.name = strlen(path);
		memcpy(list + size, &e, sizeof e);
		memcpy(list + size + sizeof e, path, e.name);
		size += sizeof e + e.name;
		t.count++;
	}
	t.list = at;
	memcpy(t.magic, MAGIC, 8);
	if (ok) ok = SDL_WriteIO(to, list, size) == size && SDL_WriteIO(to, &t, sizeof t) == sizeof t;
	ok = SDL_CloseIO(to) && ok;
	SDL_free(list);
	SDL_free(all);
	if (ok) {
#ifndef _WIN32
		chmod(out, 0755);
#endif
		SDL_Log("b2d: wrote %s with %d files", out, (int)t.count);
	}
	else SDL_RemovePath(out);
	return ok ? 1 : 2;
}

/* Last-modified Unix timestamp (seconds) of a file on disk, or 0 if unavailable (for hot-reload). */
uint64_t b2d_file_mtime(const char *path, size_t n) {
	char name[4096], beside[8192];
	SDL_PathInfo info;
	if (!path || n == 0 || n >= sizeof name) return 0;
	memcpy(name, path, n);
	name[n] = 0;
	if (SDL_GetPathInfo(name, &info) && info.modify_time > 0)
		return (uint64_t)(info.modify_time / 1000000000LL);
	if (!whole_path(name) && SDL_GetBasePath()) {
		SDL_snprintf(beside, sizeof beside, "%s%s", SDL_GetBasePath(), name);
		if (SDL_GetPathInfo(beside, &info) && info.modify_time > 0)
			return (uint64_t)(info.modify_time / 1000000000LL);
	}
	return 0;
}

/* A touchpad that works while keys are held. Desktops switch it off while somebody types, and a player always holds keys.
 * Hyprland can change this for the time of a game. Other desktops keep their own rule. */
#if defined(__linux__) && !defined(__ANDROID__)
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
static int hypr_ask(const char *say, char *back, size_t cap) {
	const char *run = getenv("XDG_RUNTIME_DIR"), *who = getenv("HYPRLAND_INSTANCE_SIGNATURE");
	struct sockaddr_un at = { .sun_family = AF_UNIX };
	struct timeval wait = { 0, 200000 };
	size_t n = 0;
	if (!run || !who || snprintf(at.sun_path, sizeof at.sun_path, "%s/hypr/%s/.socket.sock", run, who) >= (int)sizeof at.sun_path) return 0;
	int s = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	if (s < 0) return 0;
	setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &wait, sizeof wait);
	setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &wait, sizeof wait);
	if (connect(s, (struct sockaddr *)&at, sizeof at) == 0 && send(s, say, strlen(say), MSG_NOSIGNAL) == (ssize_t)strlen(say))
		for (ssize_t r; n + 1 < cap && (r = read(s, back + n, cap - 1 - n)) > 0;) n += (size_t)r;
	close(s);
	back[n] = 0;
	return n > 0;
}
static int pad_changed;
static void pad_rule(int on) {
	char say[160], back[256];
	/* The newer way, and then the older one. */
	snprintf(say, sizeof say, "eval hl.config({ input = { touchpad = { disable_while_typing = %s } } })", on ? "true" : "false");
	if (hypr_ask(say, back, sizeof back) && !strncmp(back, "ok", 2)) return;
	snprintf(say, sizeof say, "keyword input:touchpad:disable_while_typing %s", on ? "true" : "false");
	hypr_ask(say, back, sizeof back);
}
/* A game can crash, and then nothing in it sets the rule back. So a small shell waits at a pipe for the time of the change.
 * A line in the pipe tells it that all is well. If the pipe only closes, the game is gone, and the shell sets the rule back. */
static int guard_pipe = -1;
static pid_t guard;
static void guard_start(void) {
	static char *const run[] = { "sh", "-c",
		"trap '' HUP INT TERM; exec >/dev/null 2>&1; read -r _ || "
		"hyprctl eval 'hl.config({ input = { touchpad = { disable_while_typing = true } } })' | grep -q '^ok' || "
		"hyprctl keyword input:touchpad:disable_while_typing true", NULL };
	posix_spawn_file_actions_t files;
	posix_spawnattr_t how;
	int p[2];
	if (guard_pipe >= 0 || pipe(p)) return;
	fcntl(p[0], F_SETFD, FD_CLOEXEC);
	fcntl(p[1], F_SETFD, FD_CLOEXEC);
	posix_spawn_file_actions_init(&files);
	posix_spawn_file_actions_adddup2(&files, p[0], 0);
	posix_spawnattr_init(&how);
#ifdef POSIX_SPAWN_SETSID
	/* Ctrl+C in a terminal goes to the game, not to the shell that waits for it. */
	posix_spawnattr_setflags(&how, POSIX_SPAWN_SETSID);
#endif
	if (posix_spawn(&guard, "/bin/sh", &files, &how, run, environ) == 0) guard_pipe = p[1];
	else close(p[1]);
	close(p[0]);
	posix_spawnattr_destroy(&how);
	posix_spawn_file_actions_destroy(&files);
}
static void guard_end(void) {
	if (guard_pipe < 0) return;
	/* The shell reads until the game closes the pipe, so this never writes to a pipe without a reader. */
	if (waitpid(guard, NULL, WNOHANG) == 0 && write(guard_pipe, "\n", 1) == 1) waitpid(guard, NULL, 0);
	close(guard_pipe);
	guard_pipe = -1;
}
static void pad_back(void) { if (pad_changed) { pad_changed = 0; pad_rule(1); guard_end(); } }
void b2d_touchpad(int always) {
	static int now, ready;
	char back[256];
	if (always == now) return;
	now = always;
	if (!always) { pad_back(); return; }
	if (!hypr_ask("getoption input:touchpad:disable_while_typing", back, sizeof back)) return;
	/* Only change it if the player has not done that already. */
	if (!strstr(back, "true") && !strstr(back, "int: 1")) return;
	if (!ready) { ready = 1; atexit(pad_back); }
	pad_changed = 1;
	guard_start();
	pad_rule(0);
}
#else
void b2d_touchpad(int always) { (void)always; }
#endif
