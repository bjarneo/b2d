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
   A name alone is down for two frames. `+` holds it, and `-` lets it go. `@` moves the mouse, and `touch@` puts a finger there.
   `docs/tools.md` has all words. */
typedef struct { unsigned kind, code, down, which; float x, y, dx, dy; unsigned char text[32]; } Event; /* as in shim.c */
enum { KEY = 2, BUTTON = 3, MOTION = 4, WHEEL = 5, SIZED = 6, FOCUS = 7, PAD = 8, AXIS = 9, PAD_ADDED = 10, PAD_GONE = 11, TEXT = 12, FINGER = 13, TUNE = 100, HOLD = 101, RESIZE = 102, RELEASE = 103 };
/* The four gamepads of the words have these numbers. */
enum { PADS = 4, FIRST_PAD = 77 };
typedef struct { unsigned frame; Event e; } Act;
static struct { int looked; Act *all; int n, at; unsigned frame; float mx, my; int padded[PADS], held, steps; unsigned heard; } play;
/* What is down now, for `release`. */
static struct { unsigned char keys[512], buttons[8], pads[PADS][32]; float axes[PADS][8]; } down;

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
static void add_pad(unsigned p, unsigned frame) { if (!play.padded[p]++) act_at(frame, (Event){ PAD_ADDED, 0, 0, FIRST_PAD + p }); }
/* A key has its name in SDL, such as `Return`, or the one in `b2d.Key`, such as `Enter`. A name with a space in it is no word. */
static unsigned key_of(const char *name) {
	static const struct { const char *name; unsigned code; } own[] = {
		{ "Enter", 40 }, { "Minus", 45 }, { "Equals", 46 }, { "LeftBracket", 47 }, { "RightBracket", 48 }, { "Backslash", 49 }, { "Semicolon", 51 },
		{ "Quote", 52 }, { "Backquote", 53 }, { "Comma", 54 }, { "Period", 55 }, { "Slash", 56 },
		{ "LeftCtrl", 224 }, { "LeftShift", 225 }, { "LeftAlt", 226 }, { "RightCtrl", 228 }, { "RightShift", 229 }, { "RightAlt", 230 },
	};
	for (unsigned i = 0; i < sizeof own / sizeof *own; i++) if (!SDL_strcasecmp(own[i].name, name)) return own[i].code;
	if ((name[0] == 'N' || name[0] == 'n') && name[1] >= '0' && name[1] <= '9' && !name[2]) return name[1] == '0' ? 39 : 29 + (unsigned)(name[1] - '0');
	return (unsigned)SDL_GetScancodeFromName(name);
}
static unsigned mouse_of(const char *name) {
	static const char *all[] = { "click", "middle", "second", "back", "forward" };
	for (unsigned i = 0; i < 5; i++) if (!strcmp(all[i], name)) return i + 1;
	return 0;
}
/* `pad:`, or `pad2:` for the second gamepad. Returns what stands after it, or 0 for another word. */
static const char *pad_word(const char *w, const char *word, unsigned *p) {
	size_t n = strlen(word);
	if (strncmp(w, word, n)) return 0;
	w += n;
	*p = 0;
	if (*w >= '1' && *w <= '0' + PADS) *p = (unsigned)(*w++ - '1');
	return *w == ':' ? w + 1 : 0;
}
static int hex_of(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }
/* `%20` is a space. Returns the length, or more than `cap` when there is no room. */
static size_t unescape(const char *w, const char *end, unsigned char *to, size_t cap) {
	size_t n = 0;
	while (w < end) {
		if (n == cap) return cap + 1;
		if (*w == '%' && end - w > 2 && hex_of(w[1]) >= 0 && hex_of(w[2]) >= 0) { to[n++] = (unsigned char)(hex_of(w[1]) * 16 + hex_of(w[2])); w += 3; } else to[n++] = (unsigned char)*w++;
	}
	return n;
}
/* `text:It%27s%20me` is text of any length. Each event takes at most 32 bytes, and never a part of a character. */
static void read_text(const char *w, unsigned frame) {
	unsigned char all[1024];
	size_t n = unescape(w, w + strlen(w), all, sizeof all), at = 0;
	if (n > sizeof all) return;
	while (at < n) {
		Event e = { TEXT };
		size_t part = n - at;
		if (part > sizeof e.text) for (part = sizeof e.text; part && (all[at + part] & 0xC0) == 0x80; part--) {}
		if (!part) return;
		memcpy(e.text, all + at, part);
		e.code = (unsigned)part;
		act_at(frame, e);
		at += part;
	}
}
/* `Pink%20slime=900` gives a number another value, and `Pink%20slime=` gives it back to the game. */
static void read_tune(const char *w, unsigned frame) {
	const char *eq = strrchr(w, '=');
	unsigned char name[TUNE_NAME];
	size_t n;
	Event e = { TUNE };
	int i;
	if (!eq) return;
	if ((n = unescape(w, eq, name, TUNE_NAME)) > TUNE_NAME) return;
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
		const char *w, *rest;
		unsigned p;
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
		if (!strcmp(w, "release")) { act_at(frame, (Event){ RELEASE }); continue; }
		/* The player is at another window, or is here again. Nothing stays down without the player. */
		if (!strcmp(w, "away")) { act_at(frame, (Event){ RELEASE }); act_at(frame, (Event){ FOCUS }); continue; }
		if (!strcmp(w, "front")) { act_at(frame, (Event){ FOCUS, 0, 1 }); continue; }
		if (!strncmp(w, "size:", 5)) {
			int wide = 0, high = 0;
			float scale = 0;
			SDL_sscanf(w + 5, "%dx%d:%f", &wide, &high, &scale);
			act_at(frame, (Event){ RESIZE, (unsigned)wide, (unsigned)high, 0, scale });
			continue;
		}
		if (!strncmp(w, "text:", 5)) { read_text(w + 5, frame); continue; }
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
		/* A mouse without a place, for a game that only looks at its way. */
		if (!strncmp(w, "by@", 3)) { float x = 0, y = 0; SDL_sscanf(w + 3, "%f,%f", &x, &y); act_at(frame, (Event){ MOTION, 0, 0, 0, play.mx, play.my, x, y }); continue; }
		if (!strncmp(w, "wheel:", 6)) { float x = 0, y = 0; SDL_sscanf(w + 6, "%f,%f", &x, &y); act_at(frame, (Event){ WHEEL, 0, 0, 0, x, y }); continue; }
		if (!strncmp(w, "wheel", 5)) { act_at(frame, (Event){ WHEEL, 0, 0, 0, 0, (float)SDL_atof(w + 5) }); continue; }
		/* Both sticks and both triggers of a gamepad. */
		if ((rest = pad_word(w, "stick", &p)) || (rest = pad_word(w, "look", &p)) || (rest = pad_word(w, "trigger", &p))) {
			unsigned axis = *w == 's' ? 0 : *w == 'l' ? 2 : 4;
			float x = 0, y = 0;
			SDL_sscanf(rest, "%f,%f", &x, &y);
			add_pad(p, live ? frame : 0);
			act_at(frame, (Event){ AXIS, axis, 0, FIRST_PAD + p, x });
			act_at(frame, (Event){ AXIS, axis + 1, 0, FIRST_PAD + p, y });
			continue;
		}
		{
			Event e = { KEY };
			if ((p = mouse_of(w))) e = (Event){ BUTTON, p, 0, 0, play.mx, play.my };
			else if ((rest = pad_word(w, "pad", &p))) {
				/* `+pad2:` is a gamepad that comes, and `-pad2:` is one that goes. */
				if (!*rest && hold < 0) { play.padded[p] = 0; act_at(frame, (Event){ PAD_GONE, 0, 0, FIRST_PAD + p }); continue; }
				add_pad(p, live ? frame : 0);
				if (!*rest) continue;
				e = (Event){ PAD, pad_button(rest), 0, FIRST_PAD + p };
			} else e.code = key_of(w);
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
			play.heard++;
			if (skips) SDL_Log("b2d: a line of B2D_LIVE has more than 4095 bytes"); else read_acts(line, 1);
			n = 0;
			skips = 0;
		}
	}
}
#else
static void read_live(void) {}
#endif
/* How many lines of B2D_LIVE the game has read. A program finds the first picture after its words with this. */
unsigned b2d_heard(void) { return play.heard; }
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
/* Remember what is down. */
static void keep_down(const Event *e) {
	unsigned p = e->which - FIRST_PAD;
	switch (e->kind) {
	case KEY: if (e->code < 512) down.keys[e->code] = e->down != 0; break;
	case BUTTON: if (e->code < 8) down.buttons[e->code] = e->down != 0; break;
	case PAD: if (p < PADS && e->code < 32) down.pads[p][e->code] = e->down != 0; break;
	case AXIS: if (p < PADS && e->code < 8) down.axes[p][e->code] = e->x; break;
	case PAD_GONE: if (p < PADS) { memset(down.pads[p], 0, sizeof down.pads[p]); memset(down.axes[p], 0, sizeof down.axes[p]); } break;
	}
}
/* Let go of all keys, buttons and sticks. It happens before all that still waits, so what a program sends after `release` stays. */
static void let_go(void) {
	static Event all[1024];
	int n = 0;
	Act *room;
	for (unsigned i = 0; i < 512; i++) if (down.keys[i]) all[n++] = (Event){ KEY, i };
	for (unsigned i = 0; i < 8; i++) if (down.buttons[i]) all[n++] = (Event){ BUTTON, i, 0, 0, play.mx, play.my };
	for (unsigned p = 0; p < PADS; p++) {
		for (unsigned i = 0; i < 32; i++) if (down.pads[p][i]) all[n++] = (Event){ PAD, i, 0, FIRST_PAD + p };
		for (unsigned i = 0; i < 8; i++) if (down.axes[p][i] != 0) all[n++] = (Event){ AXIS, i, 0, FIRST_PAD + p };
	}
	if (!n || !(room = SDL_realloc(play.all, sizeof(Act) * (size_t)(play.n + n)))) return;
	play.all = room;
	SDL_memmove(room + play.at + n, room + play.at, sizeof(Act) * (size_t)(play.n - play.at));
	for (int i = 0; i < n; i++) room[play.at + i] = (Act){ play.frame, all[i] };
	play.n += n;
}
extern int b2d_share_resize(int w, int h, float scale), b2d_share_again(void), b2d_share_types(void);
/* What happens in this frame, one after another. The place of a finger is in the pixels of a window of this size. */
int b2d_act(Event *to, int w, int h) {
	for (;;) {
		if (play.at >= play.n || play.all[play.at].frame > play.frame) {
			if (!b2d_share_again()) return 0;
			*to = (Event){ SIZED };
			return 1;
		}
		*to = play.all[play.at++].e;
		if (to->kind == TUNE) {
			tunes[to->code]->set = (int)to->down;
			tunes[to->code]->to = to->x;
		} else if (to->kind == HOLD) {
			play.held = to->code != 0;
			play.steps = to->code == 2 ? play.steps + 1 : 0;
		} else if (to->kind == RELEASE) let_go();
		else if (to->kind == RESIZE) {
			if (!b2d_share_resize((int)to->code, (int)to->down, to->x)) continue;
			*to = (Event){ SIZED };
			break;
		} else if (to->kind != TEXT || b2d_share_types()) break;
	}
	keep_down(to);
	if (to->kind == FINGER && w > 0 && h > 0) { to->x /= (float)w; to->y /= (float)h; }
	return 1;
}
