/* What menus and keys ask of the system. */
#include <SDL3/SDL.h>
#include <string.h>
#ifndef _WIN32
#include <fcntl.h>
#include <unistd.h>
#endif

/* Text of the system, copied out: at most `cap` bytes, and never a part of a character. Returns its length. */
static uint64_t told(const char *s, char *to, uint64_t cap) {
	uint64_t n = s ? strlen(s) : 0;
	if (n > cap) {
		n = cap;
		while (n && ((unsigned char)s[n] & 0xC0) == 0x80) n--;
	}
	if (n) memcpy(to, s, n);
	return n;
}

/* The text that the player copied, in this or in another program. */
uint64_t b2d_clipboard(char *to, size_t cap) {
	char *s = SDL_GetClipboardText();
	uint64_t n = told(s, to, cap);
	SDL_free(s);
	return n;
}

/* Where the player writes, in the units of the window. The system keeps this place in sight. */
void b2d_type_at(SDL_Window *window, int x, int y, int w, int h) {
	SDL_Rect r = { x, y, w, h };
	SDL_SetTextInputArea(window, &r, 0);
}

/* What stands on a key on the keyboard of the player. */
uint64_t b2d_key_name(unsigned code, char *to, size_t cap) { return told(SDL_GetKeyName(SDL_GetKeyFromScancode((SDL_Scancode)code, SDL_KMOD_NONE, false)), to, cap); }
/* Which signs a gamepad has on its buttons: 0 letters, 1 a cross and a circle, 2 letters in other places. */
unsigned b2d_pad_kind(unsigned id) {
	switch (SDL_GetGamepadTypeForID(id)) {
	case SDL_GAMEPAD_TYPE_PS3: case SDL_GAMEPAD_TYPE_PS4: case SDL_GAMEPAD_TYPE_PS5: return 1;
	case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: return 2;
	default: return 0;
	}
}

/* B2D_KEYS="30:Down 40:Return 50:@640,360 51:click 60:'Ada' 70:pad:A 80:+W 120:-W" plays a game for a test: what happens in which frame.
   A name alone is down for two frames. `+` holds it, and `-` lets it go. `@` moves the mouse, and `touch@` puts a finger there. */
typedef struct { unsigned kind, code, down, which; float x, y, dx, dy; unsigned char text[32]; } Event; /* as in shim.c */
enum { KEY = 2, BUTTON = 3, MOTION = 4, WHEEL = 5, PAD = 8, AXIS = 9, PAD_ADDED = 10, TEXT = 12, FINGER = 13, TUNE = 100, HOLD = 101 };
typedef struct { unsigned frame; Event e; } Act;
static struct { int looked; Act *all; int n, at; unsigned frame; float mx, my; int padded, held, steps; } play;

/* The numbers that a program can change while the game runs, see `Game.tune`. `to` counts when `set` is not 0. */
enum { TUNES = 512, TUNES_SAID = 256, TUNE_NAME = 200 };
typedef struct { unsigned char name[TUNE_NAME]; size_t n; int known, set; float value, low, high, to; } Tune;
static Tune *tunes[TUNES];
static int tunes_n;

/* Names from outside that no game knows get at most `most` places, so the rest stays for the numbers of the game. */
static int tune_of(const unsigned char *name, size_t n, int most) {
	static int full;
	if (n < 1 || n > TUNE_NAME) return -1;
	for (int i = 0; i < tunes_n; i++) if (tunes[i]->n == n && !memcmp(tunes[i]->name, name, n)) return i;
	if (tunes_n >= most || !(tunes[tunes_n] = SDL_calloc(1, sizeof(Tune)))) {
		if (!full++) SDL_Log("b2d: no room for the number %.*s", (int)n, (const char *)name);
		return -1;
	}
	memcpy(tunes[tunes_n]->name, name, n);
	tunes[tunes_n]->n = n;
	return tunes_n++;
}
static float tune_now(const Tune *t) { return !t->set ? t->value : t->to < t->low ? t->low : t->to > t->high ? t->high : t->to; }
/* The number of the game, or the one that a program gave for it. */
float b2d_tune(const unsigned char *name, size_t n, float value, float low, float high) {
	int i = tune_of(name, n, TUNES);
	Tune *t = i < 0 ? 0 : tunes[i];
	/* This also leaves out what is not a number. */
	if (!t || !(low <= high)) return value;
	t->known = 1;
	t->value = value;
	t->low = low;
	t->high = high;
	return tune_now(t);
}
/* Write ` XPush=820:200:2000` for each number that the game asked for: what it is now, the least and the most. */
extern char *b2d_escape(char *to, const unsigned char *name, size_t n);
int b2d_tunes_to(SDL_IOStream *film) {
	for (int i = 0; i < tunes_n; i++) {
		const Tune *t = tunes[i];
		char word[TUNE_NAME * 3 + 80], *to = word;
		size_t len;
		if (!t->known) continue;
		*to++ = ' ';
		*to++ = 'X';
		to = b2d_escape(to, t->name, t->n);
		to += SDL_snprintf(to, 70, "=%.7g:%.7g:%.7g", tune_now(t), t->low, t->high);
		len = (size_t)(to - word);
		if (SDL_WriteIO(film, word, len) != len) return 0;
	}
	return 1;
}
/* Whether somebody can change a number or wants to know it. Without that, `Game.tune` costs nothing. */
int b2d_tells(void);
bool b2d_tunes(void) { return SDL_getenv("B2D_LIVE") || SDL_getenv("B2D_KEYS") || b2d_tells(); }
/* Whether time stands still in this frame. Ask one time in each frame. */
bool b2d_held(void) {
	if (play.steps > 0) { play.steps--; return false; }
	return play.held;
}

static void act_at(unsigned frame, Event e) {
	Act *a = SDL_realloc(play.all, sizeof(Act) * (size_t)(play.n + 1));
	int i = play.n;
	if (!a) return;
	play.all = a;
	/* In the order of the frames, and in the order of the text within one. */
	while (i > 0 && a[i - 1].frame > frame) { a[i] = a[i - 1]; i--; }
	a[i] = (Act){ frame, e };
	play.n++;
}
static unsigned pad_button(const char *name) {
	static const char *all[] = { "A", "B", "X", "Y", "Back", "Guide", "Start", "LeftStick", "RightStick", "LeftShoulder", "RightShoulder", "Up", "Down", "Left", "Right" };
	for (unsigned i = 0; i < 15; i++) if (!SDL_strcasecmp(all[i], name)) return i;
	return 31;
}
static void add_pad(unsigned frame) { if (!play.padded++) act_at(frame, (Event){ PAD_ADDED, 0, 0, 77 }); }
static int hex_of(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }
/* `Pink%20slime=900` gives a number another value, and `Pink%20slime=` gives it back to the game. */
static void read_tune(const char *w, unsigned frame) {
	const char *eq = strrchr(w, '=');
	unsigned char name[TUNE_NAME];
	size_t n = 0;
	Event e = { TUNE };
	int i;
	if (!eq) return;
	while (w < eq) {
		if (n == TUNE_NAME) return;
		if (*w == '%' && eq - w > 2 && hex_of(w[1]) >= 0 && hex_of(w[2]) >= 0) { name[n++] = (unsigned char)(hex_of(w[1]) * 16 + hex_of(w[2])); w += 3; } else name[n++] = (unsigned char)*w++;
	}
	if (eq[1]) {
		char *end;
		e.down = 1;
		e.x = (float)SDL_strtod(eq + 1, &end);
		if (*end || end == eq + 1 || SDL_isnanf(e.x) || SDL_isinff(e.x)) return;
	}
	if ((i = tune_of(name, n, TUNES_SAID)) < 0) return;
	e.code = (unsigned)i;
	act_at(frame, e);
}
/* With `live`, the words have no frame, and all of it happens now. */
static void read_acts(const char *s, int live) {
	while (*s) {
		char word[1024];
		unsigned n = 0, frame = 0;
		int quoted = 0, hold = 0;
		const char *w;
		while (*s == ' ' || *s == '\n') s++;
		/* The rest of a word that is too long goes away, and is no word of its own. */
		while (*s && (quoted || (*s != ' ' && *s != '\n'))) {
			if (*s == '\'') quoted = !quoted;
			if (n < sizeof word - 1) word[n++] = *s;
			s++;
		}
		word[n] = 0;
		if (live) {
			if (!n) continue;
			w = word;
			frame = play.frame;
		} else {
			w = strchr(word, ':');
			if (!w) continue;
			frame = (unsigned)SDL_atoi(word);
			w++;
		}
		if (!strncmp(w, "tune:", 5)) { read_tune(w + 5, frame); continue; }
		if (!strcmp(w, "hold") || !strcmp(w, "go") || !strcmp(w, "step")) { act_at(frame, (Event){ HOLD, *w == 'h' ? 1 : *w == 'g' ? 0 : 2 }); continue; }
		if (*w == '\'') {
			/* Text: at most 32 bytes for each event. */
			Event e = { TEXT };
			size_t len = strlen(++w);
			if (len && w[len - 1] == '\'') len--;
			if (len > 32) len = 32;
			memcpy(e.text, w, len);
			e.code = (unsigned)len;
			act_at(frame, e);
			continue;
		}
		if (*w == '+') { hold = 1; w++; } else if (*w == '-') { hold = -1; w++; }
		if (*w == '@' || !strncmp(w, "touch@", 6)) {
			int touch = *w == 't';
			float x = 0, y = 0;
			SDL_sscanf(strchr(w, '@') + 1, "%f,%f", &x, &y);
			if (touch) {
				/* A finger gets its place as a part of the window: the game divides it. */
				if (hold >= 0) act_at(frame, (Event){ FINGER, 1, 0, 1, x, y });
				else act_at(frame, (Event){ FINGER, 2, 0, 1, x, y });
				if (!hold) act_at(frame + 2, (Event){ FINGER, 2, 0, 1, x, y });
			} else act_at(frame, (Event){ MOTION, 0, 0, 0, x, y, x - play.mx, y - play.my });
			play.mx = x;
			play.my = y;
			continue;
		}
		if (!strncmp(w, "move@", 5)) { float x = 0, y = 0; SDL_sscanf(w + 5, "%f,%f", &x, &y); act_at(frame, (Event){ FINGER, 0, 0, 1, x, y }); continue; }
		if (!strncmp(w, "wheel", 5)) { act_at(frame, (Event){ WHEEL, 0, 0, 0, 0, (float)SDL_atof(w + 5) }); continue; }
		if (!strncmp(w, "stick:", 6)) {
			float x = 0, y = 0;
			SDL_sscanf(w + 6, "%f,%f", &x, &y);
			add_pad(live ? frame : 0);
			act_at(frame, (Event){ AXIS, 0, 0, 77, x });
			act_at(frame, (Event){ AXIS, 1, 0, 77, y });
			continue;
		}
		{
			Event e = { KEY };
			if (!strcmp(w, "click")) e = (Event){ BUTTON, 1, 0, 0, play.mx, play.my };
			else if (!strcmp(w, "second")) e = (Event){ BUTTON, 3, 0, 0, play.mx, play.my };
			else if (!strncmp(w, "pad:", 4)) {
				add_pad(live ? frame : 0);
				e = (Event){ PAD, pad_button(w + 4), 0, 77 };
			} else e.code = (unsigned)SDL_GetScancodeFromName(w);
			if (hold >= 0) { e.down = 1; act_at(frame, e); }
			if (hold <= 0) { e.down = 0; act_at(hold ? frame : frame + 2, e); }
		}
	}
}
/* B2D_LIVE=/path gives the same words while the game runs, without a frame: one line for what happens at the same time. The path
   is a pipe, or a file that grows. The game never waits for it. A line counts when its end is there. */
#ifndef _WIN32
static void read_live(void) {
	static int from = -2, skips;
	static char line[4096];
	static size_t n;
	char part[1024];
	ssize_t got;
	int most = play.n + 1024;
	if (from == -2) {
		const char *path = SDL_getenv("B2D_LIVE");
		from = path && *path ? open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC) : -1;
		if (from < 0 && path && *path) SDL_Log("b2d: cannot read B2D_LIVE=%s", path);
	}
	if (from < 0) return;
	/* At most 64 KiB and about 1,000 events in one frame, so that a program that writes without an end does not stop the game. */
	for (int i = 0; i < 64 && play.n < most && (got = read(from, part, sizeof part)) > 0; i++) {
		for (ssize_t k = 0; k < got; k++) {
			if (part[k] != '\n') {
				if (n < sizeof line - 1) line[n++] = part[k]; else skips = 1;
				continue;
			}
			line[n] = 0;
			if (skips) SDL_Log("b2d: a line of B2D_LIVE has more than 4095 bytes"); else read_acts(line, 1);
			n = 0;
			skips = 0;
		}
	}
}
#else
static void read_live(void) {}
#endif
/* A new frame begins. */
void b2d_act_frame(void) {
	if (!play.looked) {
		const char *s = SDL_getenv("B2D_KEYS");
		play.looked = 1;
		if (s) read_acts(s, 0);
	}
	play.frame++;
	/* What is over goes away, because words can come for hours. */
	if (play.at) {
		SDL_memmove(play.all, play.all + play.at, sizeof(Act) * (size_t)(play.n - play.at));
		play.n -= play.at;
		play.at = 0;
	}
	read_live();
}
/* What happens in this frame, one after another. The place of a finger is in the pixels of a window of this size. */
int b2d_act(Event *to, int w, int h) {
	for (;;) {
		if (play.at >= play.n || play.all[play.at].frame > play.frame) return 0;
		*to = play.all[play.at++].e;
		if (to->kind == TUNE) {
			tunes[to->code]->set = (int)to->down;
			tunes[to->code]->to = to->x;
		} else if (to->kind == HOLD) {
			play.held = to->code != 0;
			play.steps = to->code == 2 ? play.steps + 1 : 0;
		} else break;
	}
	if (to->kind == FINGER && w > 0 && h > 0) { to->x /= (float)w; to->y /= (float)h; }
	return 1;
}
