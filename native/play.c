/* What menus and keys ask of the system. */
#include <SDL3/SDL.h>
#include <string.h>

/* Text of the system, copied out: at most `cap` bytes, and never a part of a character. Returns its length. */
static unsigned long told(const char *s, char *to, unsigned long cap) {
	unsigned long n = s ? strlen(s) : 0;
	if (n > cap) {
		n = cap;
		while (n && ((unsigned char)s[n] & 0xC0) == 0x80) n--;
	}
	if (n) memcpy(to, s, n);
	return n;
}

/* The text that the player copied, in this or in another program. */
unsigned long b2d_clipboard(char *to, unsigned long cap) {
	char *s = SDL_GetClipboardText();
	unsigned long n = told(s, to, cap);
	SDL_free(s);
	return n;
}

/* Where the player writes, in the units of the window. The system keeps this place in sight. */
void b2d_type_at(SDL_Window *window, int x, int y, int w, int h) {
	SDL_Rect r = { x, y, w, h };
	SDL_SetTextInputArea(window, &r, 0);
}

/* What stands on a key on the keyboard of the player. */
unsigned long b2d_key_name(unsigned code, char *to, unsigned long cap) { return told(SDL_GetKeyName(SDL_GetKeyFromScancode((SDL_Scancode)code, SDL_KMOD_NONE, false)), to, cap); }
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
enum { KEY = 2, BUTTON = 3, MOTION = 4, WHEEL = 5, PAD = 8, AXIS = 9, PAD_ADDED = 10, TEXT = 12, FINGER = 13 };
typedef struct { unsigned frame; Event e; } Act;
static struct { int looked; Act *all; int n, at; unsigned frame; } play;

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
static void read_acts(const char *s) {
	float mx = 0, my = 0;
	int padded = 0;
	while (*s) {
		char word[256];
		unsigned n = 0, frame = 0;
		int quoted = 0, hold = 0;
		const char *w;
		while (*s == ' ' || *s == '\n') s++;
		while (*s && n < sizeof word - 1 && (quoted || (*s != ' ' && *s != '\n'))) { if (*s == '\'') quoted = !quoted; word[n++] = *s++; }
		word[n] = 0;
		w = strchr(word, ':');
		if (!w) continue;
		frame = (unsigned)SDL_atoi(word);
		w++;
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
			} else act_at(frame, (Event){ MOTION, 0, 0, 0, x, y, x - mx, y - my });
			mx = x;
			my = y;
			continue;
		}
		if (!strncmp(w, "move@", 5)) { float x = 0, y = 0; SDL_sscanf(w + 5, "%f,%f", &x, &y); act_at(frame, (Event){ FINGER, 0, 0, 1, x, y }); continue; }
		if (!strncmp(w, "wheel", 5)) { act_at(frame, (Event){ WHEEL, 0, 0, 0, 0, (float)SDL_atof(w + 5) }); continue; }
		if (!strncmp(w, "stick:", 6)) {
			float x = 0, y = 0;
			SDL_sscanf(w + 6, "%f,%f", &x, &y);
			if (!padded++) act_at(0, (Event){ PAD_ADDED, 0, 0, 77 });
			act_at(frame, (Event){ AXIS, 0, 0, 77, x });
			act_at(frame, (Event){ AXIS, 1, 0, 77, y });
			continue;
		}
		{
			Event e = { KEY };
			if (!strcmp(w, "click")) e = (Event){ BUTTON, 1, 0, 0, mx, my };
			else if (!strcmp(w, "second")) e = (Event){ BUTTON, 3, 0, 0, mx, my };
			else if (!strncmp(w, "pad:", 4)) {
				if (!padded++) act_at(0, (Event){ PAD_ADDED, 0, 0, 77 });
				e = (Event){ PAD, pad_button(w + 4), 0, 77 };
			} else e.code = (unsigned)SDL_GetScancodeFromName(w);
			if (hold >= 0) { e.down = 1; act_at(frame, e); }
			if (hold <= 0) { e.down = 0; act_at(hold ? frame : frame + 2, e); }
		}
	}
}
/* A new frame begins. */
void b2d_act_frame(void) {
	if (!play.looked) {
		const char *s = SDL_getenv("B2D_KEYS");
		play.looked = 1;
		if (s) read_acts(s);
	}
	play.frame++;
}
/* What happens in this frame, one after another. The place of a finger is in the pixels of a window of this size. */
int b2d_act(Event *to, int w, int h) {
	if (play.at >= play.n || play.all[play.at].frame > play.frame) return 0;
	*to = play.all[play.at++].e;
	if (to->kind == FINGER && w > 0 && h > 0) { to->x /= (float)w; to->y /= (float)h; }
	return 1;
}
