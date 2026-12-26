// SPDX-License-Identifier: GPL-2.0-or-later
#define _POSIX_C_SOURCE 200809L
#include "settings.h"

#include <ctype.h>
#include <linux/input-event-codes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

struct loader {
	struct settings *s;
	const char *name;
	conf_warn_fn warn;
	void *data;
};

__attribute__((format(printf, 3, 4)))
static void warnf(struct loader *l, const struct conf_entry *at,
		const char *fmt, ...) {
	if (!l->warn) {
		return;
	}
	char msg[512];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(msg, sizeof(msg), fmt, ap);
	va_end(ap);
	l->warn(l->data, at ? at->file : l->name, at ? at->line : 0, msg);
}

static char *xstrdup(const char *str) {
	char *copy = strdup(str);
	if (!copy) {
		abort();
	}
	return copy;
}

static void *xrealloc(void *ptr, size_t size) {
	ptr = realloc(ptr, size);
	if (!ptr) {
		abort();
	}
	return ptr;
}

/* The first four are the names printed; the rest are other spellings. Short
 * names only count in keys written the Openbox way, such as W-S-a, so that
 * Ctrl+A still means the A key. */
static const struct {
	const char *name;
	uint32_t mod;
	bool short_name;
} mod_names[] = {
	{ "Super", SETTINGS_MOD_SUPER, false },
	{ "Alt", SETTINGS_MOD_ALT, false },
	{ "Ctrl", SETTINGS_MOD_CTRL, false },
	{ "Shift", SETTINGS_MOD_SHIFT, false },
	{ "Control", SETTINGS_MOD_CTRL, false },
	{ "Mod4", SETTINGS_MOD_SUPER, false },
	{ "Mod1", SETTINGS_MOD_ALT, false },
	{ "W", SETTINGS_MOD_SUPER, true },
	{ "A", SETTINGS_MOD_ALT, true },
	{ "C", SETTINGS_MOD_CTRL, true },
	{ "S", SETTINGS_MOD_SHIFT, true },
};

static uint32_t mod_from_name(const char *name, bool allow_short) {
	for (size_t i = 0; i < sizeof(mod_names) / sizeof(mod_names[0]); i++) {
		if ((allow_short || !mod_names[i].short_name) &&
				strcasecmp(name, mod_names[i].name) == 0) {
			return mod_names[i].mod;
		}
	}
	return 0;
}

const char *settings_mods_str(uint32_t mods, char *buf, size_t size) {
	buf[0] = '\0';
	/* Printed in the usual order: Ctrl+Alt+Shift+Super. */
	static const int order[] = { 2, 1, 3, 0 };
	for (size_t i = 0; i < 4; i++) {
		if (mods & mod_names[order[i]].mod) {
			size_t len = strlen(buf);
			snprintf(buf + len, size - len, "%s%s", len ? "+" : "",
				mod_names[order[i]].name);
		}
	}
	return buf;
}

const char *settings_key_str(uint32_t mods, xkb_keysym_t sym, char *buf,
		size_t size) {
	char name[64];
	if (xkb_keysym_get_name(sym, name, sizeof(name)) < 0) {
		snprintf(name, sizeof(name), "0x%x", (unsigned)sym);
	}
	snprintf(buf, size, "%s%s%s%s%s",
		mods & SETTINGS_MOD_CTRL ? "C-" : "",
		mods & SETTINGS_MOD_ALT ? "A-" : "",
		mods & SETTINGS_MOD_SHIFT ? "S-" : "",
		mods & SETTINGS_MOD_SUPER ? "W-" : "", name);
	return buf;
}

/* Split text at sep into parts. With spaces, runs of them count as one.
 * Returns the number of parts, or -1 if there are too many or one is
 * empty. */
static int split(const char *text, char sep, char parts[][64], int max) {
	int n = 0;
	const char *p = text;
	for (;;) {
		if (sep == ' ') {
			while (*p == ' ') {
				p++;
			}
		}
		const char *end = strchr(p, sep);
		size_t len = end ? (size_t)(end - p) : strlen(p);
		if (sep == ' ' && len == 0 && !end) {
			return n ? n : -1;
		}
		if (len == 0 || len >= 64 || n == max) {
			return -1;
		}
		memcpy(parts[n], p, len);
		parts[n][len] = '\0';
		n++;
		if (!end) {
			return n;
		}
		p = end + 1;
	}
}

static char separator(const char *text) {
	return strchr(text, ' ') ? ' ' : strchr(text, '+') ? '+' : '-';
}

/* A Modifier setting: modifier names only, at least one. 0 if invalid. */
static uint32_t parse_modifier(const char *text) {
	char parts[8][64];
	char sep = separator(text);
	int n = split(text, sep, parts, 8);
	uint32_t mods = 0;
	for (int i = 0; i < n; i++) {
		uint32_t mod = mod_from_name(parts[i], sep != '+');
		if (!mod) {
			return 0;
		}
		mods |= mod;
	}
	return mods;
}

/* A key or button with modifiers, written one of three ways:
 *   Mod+Shift+E    TrinityWM's, in any order
 *   W-S-e          Openbox's: modifiers first, short names allowed
 *   Mod4 Shift e   PekWM's
 * Mod means the Modifier setting in all three. Puts the key or button's
 * name in last. Returns false after warning. */
static bool parse_combo(struct loader *l, const char *text,
		const struct conf_entry *at, uint32_t *mods, char last[64]) {
	char parts[8][64];
	char sep = separator(text);
	int n = split(text, sep, parts, 8);
	if (n < 0) {
		warnf(l, at, "\"%s\" is not a key: write it like W-S-a or Mod+Shift+A",
			text);
		return false;
	}
	*mods = 0;
	last[0] = '\0';
	for (int i = 0; i < n; i++) {
		uint32_t mod = strcasecmp(parts[i], "Mod") == 0 ?
			l->s->mod : mod_from_name(parts[i], sep != '+');
		if (sep != '+' && i == n - 1) {
			mod = 0; /* the last part is always the key */
		}
		if (mod) {
			*mods |= mod;
		} else if (sep != '+' && i < n - 1) {
			warnf(l, at, "\"%s\" in \"%s\" is not a modifier; use W, A, C, "
				"S or Mod", parts[i], text);
			return false;
		} else if (last[0]) {
			warnf(l, at, "\"%s\" names two keys, %s and %s; use one",
				text, last, parts[i]);
			return false;
		} else {
			strcpy(last, parts[i]);
		}
	}
	if (!last[0]) {
		warnf(l, at, "\"%s\" has only modifiers; add a key", text);
		return false;
	}
	return true;
}

static bool parse_key(struct loader *l, const char *combo,
		const struct conf_entry *at, uint32_t *mods, xkb_keysym_t *sym) {
	char keyname[64];
	if (!parse_combo(l, combo, at, mods, keyname)) {
		return false;
	}
	*sym = xkb_keysym_from_name(keyname, XKB_KEYSYM_CASE_INSENSITIVE);
	if (*sym == XKB_KEY_NoSymbol) {
		warnf(l, at, "unknown key \"%s\" in \"%s\"", keyname, combo);
		return false;
	}
	*sym = xkb_keysym_to_lower(*sym);
	return true;
}

static int find_child(const struct settings *s, int parent, uint32_t mods,
		xkb_keysym_t sym) {
	for (size_t i = 0; i < s->nkeys; i++) {
		if (s->keys[i].parent == parent && s->keys[i].mods == mods &&
				s->keys[i].sym == sym) {
			return (int)i;
		}
	}
	return -1;
}

/* Drop the keys inside chain, and the keys inside those. */
static void drop_children(struct settings *s, int chain) {
	for (size_t i = 0; i < s->nkeys; i++) {
		if (s->keys[i].parent == chain) {
			drop_children(s, (int)i);
			s->keys[i].parent = -2;
			action_list_finish(&s->keys[i].actions);
		}
	}
}

/* Find or add a key or chain inside parent, emptied of its actions. A key
 * can't also be a chain: in one file that is a mistake; a later file may
 * turn one into the other. Returns its index, or -1 after warning. */
static int put_key(struct loader *l, int parent, const char *combo,
		bool chain, const struct conf_entry *at) {
	uint32_t mods;
	xkb_keysym_t sym;
	if (!parse_key(l, combo, at, &mods, &sym)) {
		return -1;
	}
	struct settings *s = l->s;
	const char *file = at ? at->file : NULL;
	int i = find_child(s, parent, mods, sym);
	if (i >= 0) {
		struct key_binding *k = &s->keys[i];
		if (k->chain != chain) {
			if (file && k->file == file) {
				warnf(l, at, "%s is already a %s above; a key can't also be "
					"a %s, so this is skipped", combo,
					k->chain ? "chain" : "key", chain ? "chain" : "key");
				return -1;
			}
			drop_children(s, i);
			k->chain = chain;
			k->chroot = false;
		}
		action_list_finish(&k->actions);
		k->file = file;
		return i;
	}
	s->keys = xrealloc(s->keys, (s->nkeys + 1) * sizeof(*s->keys));
	s->keys[s->nkeys] = (struct key_binding){
		.mods = mods, .sym = sym, .parent = parent, .chain = chain,
		.file = file,
	};
	return (int)s->nkeys++;
}

static bool parse_bool(const char *text, bool *out) {
	if (strcasecmp(text, "yes") == 0 || strcasecmp(text, "true") == 0) {
		*out = true;
	} else if (strcasecmp(text, "no") == 0 || strcasecmp(text, "false") == 0) {
		*out = false;
	} else {
		return false;
	}
	return true;
}

/* An entry in Keys, or in a chain such as Keys.C-x. */
static void load_key(struct loader *l, const struct conf_entry *c) {
	int parent = -1;
	for (const char *p = c->section + 4; *p == '.';) {
		p++;
		size_t len = strcspn(p, ".");
		char combo[64];
		if (len >= sizeof(combo)) {
			warnf(l, c, "chain key too long; skipped");
			return;
		}
		memcpy(combo, p, len);
		combo[len] = '\0';
		parent = put_key(l, parent, combo, true, c);
		if (parent < 0) {
			return;
		}
		p += len;
	}
	if (strcasecmp(c->key, "Chroot") == 0) {
		bool yes;
		if (parent < 0) {
			warnf(l, c, "Chroot goes inside a chain; skipped");
		} else if (!parse_bool(c->value, &yes)) {
			warnf(l, c, "Chroot = \"%s\": use yes or no", c->value);
		} else {
			l->s->keys[parent].chroot = yes;
		}
		return;
	}
	struct action_list actions;
	char err[200];
	if (!action_list_parse(&actions, c->value, ACTION_IN_KEY, err,
			sizeof(err))) {
		warnf(l, c, "%s: %s; skipped", c->key, err);
		return;
	}
	int i = put_key(l, parent, c->key, false, c);
	if (i < 0) {
		action_list_finish(&actions);
		return;
	}
	l->s->keys[i].actions = actions;
}

static const char *const context_names[MOUSE_CONTEXTS] = {
	"Root", "Client", "Frame", "Titlebar", "Border",
	"Top", "Bottom", "Left", "Right",
	"TLCorner", "TRCorner", "BLCorner", "BRCorner",
	"Close", "Maximize", "Iconify", "Shade", "AllDesktops", "Icon", "Above",
};

static const char *const event_names[MOUSE_EVENTS] = {
	"Press", "Release", "Click", "DoubleClick", "Drag", "Enter", "Leave",
};

const char *settings_context_name(enum mouse_context context) {
	return context_names[context];
}

int settings_mouse_fallback(enum mouse_context context) {
	switch (context) {
	case MOUSE_TLCORNER: case MOUSE_TRCORNER:
		return MOUSE_TOP;
	case MOUSE_BLCORNER: case MOUSE_BRCORNER:
		return MOUSE_BOTTOM;
	case MOUSE_CLOSE: case MOUSE_MAXIMIZE: case MOUSE_ICONIFY:
	case MOUSE_SHADE: case MOUSE_ALLDESKTOPS: case MOUSE_ICON:
	case MOUSE_ABOVE: case MOUSE_BORDER:
		return MOUSE_TITLEBAR;
	case MOUSE_TITLEBAR: case MOUSE_CLIENT:
	case MOUSE_TOP: case MOUSE_BOTTOM: case MOUSE_LEFT: case MOUSE_RIGHT:
		return MOUSE_FRAME;
	default:
		return -1;
	}
}

static int find_name(const char *const *names, int count, const char *name) {
	for (int i = 0; i < count; i++) {
		if (strcasecmp(names[i], name) == 0) {
			return i;
		}
	}
	return -1;
}

static const struct { const char *name; uint32_t button; } button_names[] = {
	{ "Left", BTN_LEFT }, { "Middle", BTN_MIDDLE }, { "Right", BTN_RIGHT },
	{ "Up", SETTINGS_BUTTON_UP }, { "Down", SETTINGS_BUTTON_DOWN },
	{ "Back", BTN_SIDE }, { "Forward", BTN_EXTRA },
};

static void put_mouse(struct settings *s, struct mouse_binding b) {
	for (size_t i = 0; i < s->nbuttons; i++) {
		struct mouse_binding *o = &s->buttons[i];
		if (o->context == b.context && o->event == b.event &&
				o->mods == b.mods && o->button == b.button) {
			action_list_finish(&o->actions);
			*o = b;
			return;
		}
	}
	s->buttons = xrealloc(s->buttons, (s->nbuttons + 1) * sizeof(*s->buttons));
	s->buttons[s->nbuttons++] = b;
}

/* An entry in Mouse.Context.Event. The older form, straight in Mouse, means
 * Frame and Press. */
static void load_mouse(struct loader *l, const struct conf_entry *c) {
	char path[3][64];
	int n = c->section[5] ? split(c->section + 6, '.', path, 3) : 0;
	struct mouse_binding b = { MOUSE_FRAME, MOUSE_PRESS, 0, 0, {0} };
	if (n == 1 || n == 2) {
		int ctx = find_name(context_names, MOUSE_CONTEXTS, path[0]);
		/* The theme's names for the buttons work too. */
		static const struct { const char *name; int context; } extra[] = {
			{"Minimize", MOUSE_ICONIFY}, {"Menu", MOUSE_ICON},
			{"Sticky", MOUSE_ALLDESKTOPS},
		};
		for (size_t i = 0; ctx < 0 && i < sizeof(extra) / sizeof(extra[0]);
				i++) {
			if (strcasecmp(path[0], extra[i].name) == 0) {
				ctx = extra[i].context;
			}
		}
		if (ctx < 0) {
			warnf(l, c, "unknown mouse context \"%s\"; use Titlebar, Client, "
				"Frame, Root, Top, TLCorner, Close and so on", path[0]);
			return;
		}
		if (n == 1) {
			warnf(l, c, "put %s inside an event in %s, such as %s { Press "
				"{ ... } }", c->key, path[0], path[0]);
			return;
		}
		int ev = find_name(event_names, MOUSE_EVENTS, path[1]);
		if (ev < 0) {
			warnf(l, c, "unknown mouse event \"%s\"; use Press, Release, "
				"Click, DoubleClick, Drag, Enter or Leave", path[1]);
			return;
		}
		b.context = ctx;
		b.event = ev;
	} else if (n != 0) {
		warnf(l, c, "mouse sections go Mouse { Context { Event { ... } } }");
		return;
	}

	if (b.event == MOUSE_ENTER || b.event == MOUSE_LEAVE) {
		if (b.context != MOUSE_FRAME && b.context != MOUSE_ROOT) {
			warnf(l, c, "Enter and Leave work in Frame and Root only");
			return;
		}
		if (strcasecmp(c->key, "Any") == 0) {
			b.mods = SETTINGS_MODS_ANY;
		} else if (!(b.mods = parse_modifier(c->key))) {
			warnf(l, c, "%s takes Any or modifiers such as Shift, not \"%s\"",
				event_names[b.event], c->key);
			return;
		}
	} else {
		char name[64];
		if (!parse_combo(l, c->key, c, &b.mods, name)) {
			return;
		}
		for (size_t i = 0; i < sizeof(button_names) / sizeof(button_names[0]);
				i++) {
			if (strcasecmp(name, button_names[i].name) == 0) {
				b.button = button_names[i].button;
			}
		}
		if (!b.button) {
			warnf(l, c, "unknown button \"%s\"; use Left, Middle, Right, "
				"Up, Down, Back or Forward", name);
			return;
		}
	}

	char err[200];
	if (!action_list_parse(&b.actions, c->value, ACTION_IN_MOUSE, err,
			sizeof(err))) {
		warnf(l, c, "%s: %s; skipped", c->key, err);
		return;
	}
	put_mouse(l->s, b);
}

/* Built in, so TrinityWM works with no file at all. The shipped
 * trinitywm.conf repeats them. */
static const char defaults[] =
	"Keys {\n"
	"  Mod+Return  = \"Terminal\"\n"
	"  Mod+Q       = \"Close\"\n"
	"  Mod+Shift+E = \"Exit\"\n"
	"  Mod+N       = \"NextWindow\"\n"
	"  Mod+P       = \"PreviousWindow\"\n"
	"  A-Tab       = \"NextWindow\"\n"
	"  A-S-Tab     = \"PreviousWindow\"\n"
	"}\n"
	"Mouse {\n"
	"  Client {\n"
	"    Press { Left = \"Focus; Raise\"  Middle = \"Focus; Raise\"\n"
	"            Right = \"Focus; Raise\" }\n"
	"  }\n"
	"  Titlebar {\n"
	"    Press { Left = \"Focus; Raise\"  Middle = \"Focus; Raise\"\n"
	"            Right = \"Focus; Raise\" }\n"
	"    Drag  { Left = \"Move\"  Middle = \"GroupingDrag\" }\n"
	"    DoubleClick { Left = \"ToggleMaximize\" }\n"
	"  }\n"
	"  Top    { Press { Left = \"Focus; Raise\" } Drag { Left = \"Resize\" } }\n"
	"  Bottom { Press { Left = \"Focus; Raise\" } Drag { Left = \"Resize\" } }\n"
	"  Left   { Press { Left = \"Focus; Raise\" } Drag { Left = \"Resize\" } }\n"
	"  Right  { Press { Left = \"Focus; Raise\" } Drag { Left = \"Resize\" } }\n"
	"  Close  { Click { Left = \"Close\" } }\n"
	"  Maximize { Click { Left = \"ToggleMaximize\"\n"
	"    Middle = \"ToggleMaximize vertical\"\n"
	"    Right = \"ToggleMaximize horizontal\" } }\n"
	"  Iconify { Click { Left = \"Iconify\" } }\n"
	"  Shade  { Click { Left = \"ToggleShade\" } }\n"
	"  AllDesktops { Click { Left = \"ToggleOmnipresent\" } }\n"
	"  Above  { Click { Left = \"ToggleAlwaysOnTop\" } }\n"
	"  Frame {\n"
	"    Press { Mod-Left = \"Focus; Raise\"  Mod-Right = \"Focus; Raise\" }\n"
	"    Drag  { Mod-Left = \"Move\"  Mod-Right = \"Resize\" }\n"
	"  }\n"
	"}\n";

/* The last entry for section/key, or NULL. */
static const struct conf_entry *find_entry(const struct conf *conf,
		const char *section, const char *key) {
	for (size_t i = conf->len; i-- > 0;) {
		if (strcasecmp(conf->entries[i].section, section) == 0 &&
				strcasecmp(conf->entries[i].key, key) == 0) {
			return &conf->entries[i];
		}
	}
	return NULL;
}

static const struct conf_entry *general(const struct conf *conf,
		const char *key) {
	return find_entry(conf, "General", key);
}

static void load_string(struct loader *l, const struct conf *conf,
		const char *key, char **out) {
	const struct conf_entry *e = general(conf, key);
	if (!e) {
		return;
	}
	if (!e->value[0]) {
		warnf(l, e, "%s is empty; keeping \"%s\"", key, *out);
		return;
	}
	free(*out);
	*out = xstrdup(e->value);
}

/* A number from min to max; never_ok allows "Never" as -1. e may be NULL. */
static void parse_number(struct loader *l, const struct conf_entry *e,
		const char *key, int min, int max, bool never_ok, int *out) {
	if (!e) {
		return;
	}
	if (never_ok && strcasecmp(e->value, "Never") == 0) {
		*out = -1;
		return;
	}
	char *end;
	long v = strtol(e->value, &end, 10);
	if (end == e->value || *end || v < min || v > max) {
		warnf(l, e, "%s = \"%s\": use a number from %d to %d%s; keeping %d",
			key, e->value, min, max, never_ok ? " or Never" : "", *out);
		return;
	}
	*out = (int)v;
}

/* A time in ms or a size in General. */
static void load_number(struct loader *l, const struct conf *conf,
		const char *key, int max, bool never_ok, int *out) {
	parse_number(l, general(conf, key), key, 0, max, never_ok, out);
}

static void load_bool(struct loader *l, const struct conf *conf,
		const char *key, bool *out) {
	const struct conf_entry *e = general(conf, key);
	if (e && !parse_bool(e->value, out)) {
		warnf(l, e, "%s = \"%s\": use yes or no; keeping %s", key,
			e->value, *out ? "yes" : "no");
	}
}

static bool section_is(const char *section, const char *name) {
	size_t len = strlen(name);
	return strncasecmp(section, name, len) == 0 &&
		(section[len] == '\0' || section[len] == '.');
}

static const char *const general_keys[] = {
	"Theme", "Terminal", "Modifier", "NestedModifier", "ChainQuitKey",
	"ChainTimeout", "ChainPopupDelay", "DoubleClickTime", "DragThreshold",
	"Placement", "PlaceOn", "EdgeAttract", "EdgeResist", "WindowAttract",
	"WindowResist", "FocusNew", "FocusNewChild", "FocusDelay",
	"RaiseAfterClose",
};

static const char *const keyboard_keys[] = {
	"Layout", "Variant", "Options", "RepeatRate", "RepeatDelay",
};

static struct xkb_keymap *compile_keymap(struct xkb_context *context,
		const char *layout, const char *variant, const char *options) {
	struct xkb_rule_names names = {
		.layout = layout, .variant = variant, .options = options,
	};
	return xkb_keymap_new_from_names(context, &names,
		XKB_KEYMAP_COMPILE_NO_FLAGS);
}

/* Each layout key left out uses its XKB_DEFAULT_* variable, then xkb's own
 * default. xkb would ignore a variant without a layout, and the variable's
 * variant with one, so both are filled in here. */
static void load_keyboard(struct loader *l, const struct conf *conf) {
	struct settings *s = l->s;
	parse_number(l, find_entry(conf, "Keyboard", "RepeatRate"), "RepeatRate",
		0, 1000, false, &s->repeat_rate);
	parse_number(l, find_entry(conf, "Keyboard", "RepeatDelay"),
		"RepeatDelay", 1, 10000, false, &s->repeat_delay);

	struct xkb_context *context = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
	if (!context) {
		return;
	}
	const struct conf_entry *layout = find_entry(conf, "Keyboard", "Layout"),
		*variant = find_entry(conf, "Keyboard", "Variant"),
		*options = find_entry(conf, "Keyboard", "Options");
	if (layout || variant || options) {
		const char *lay = layout ? layout->value : getenv("XKB_DEFAULT_LAYOUT");
		const char *var = variant ? variant->value :
			getenv("XKB_DEFAULT_VARIANT");
		if (!lay || !lay[0]) {
			lay = "us";
		}
		s->keymap = compile_keymap(context, lay, var,
			options ? options->value : NULL);
		if (!s->keymap) {
			warnf(l, layout ? layout : variant ? variant : options,
				"no keyboard layout \"%s\"%s%s%s", lay,
				var && var[0] ? " with variant \"" : "",
				var && var[0] ? var : "", var && var[0] ? "\"" : "");
		}
	}
	if (!s->keymap) {
		s->keymap = compile_keymap(context, NULL, NULL, NULL);
	}
	if (!s->keymap) {
		s->keymap = compile_keymap(context, "us", "", "");
	}
	xkb_context_unref(context);
}

static void load_entries(struct loader *l, const struct conf *conf) {
	for (size_t i = 0; i < conf->len; i++) {
		const struct conf_entry *c = &conf->entries[i];
		if (strcasecmp(c->section, "General") == 0) {
			if (find_name(general_keys, sizeof(general_keys) /
					sizeof(general_keys[0]), c->key) < 0) {
				warnf(l, c, "unknown setting \"%s\" in General", c->key);
			}
		} else if (strcasecmp(c->section, "Keyboard") == 0) {
			if (find_name(keyboard_keys, sizeof(keyboard_keys) /
					sizeof(keyboard_keys[0]), c->key) < 0) {
				warnf(l, c, "unknown setting \"%s\" in Keyboard", c->key);
			}
		} else if (section_is(c->section, "Keys")) {
			load_key(l, c);
		} else if (section_is(c->section, "Mouse")) {
			load_mouse(l, c);
		} else if (section_is(c->section, "Rules")) {
			/* rules_load reads these. */
		} else {
			/* Report each unknown section once, at its first setting. */
			bool seen = false;
			for (size_t j = 0; j < i && !seen; j++) {
				seen = strcasecmp(conf->entries[j].section, c->section) == 0;
			}
			if (!seen) {
				warnf(l, c, "unknown section \"%s\"; use General, "
					"Keyboard, Keys, Mouse or Rules", c->section);
			}
		}
	}
}

void settings_load(struct settings *s, const struct conf *conf, bool nested,
		const char *name, conf_warn_fn warn, void *data) {
	*s = (struct settings){
		.theme = xstrdup("smoke"),
		.terminal = xstrdup("foot"),
		.chain_quit_mods = SETTINGS_MOD_CTRL,
		.chain_quit_sym = XKB_KEY_g,
		.chain_timeout = 3000,
		.chain_popup_delay = 1000,
		.double_click_time = 500,
		.drag_threshold = 3,
		.placement = { { PLACE_CENTERED_ON_PARENT, PLACE_SMART }, 2 },
		.place_on = SETTINGS_PLACE_ON_MOUSE,
		.snap = { 10, 20, 10, 10 },
		.focus_new = true,
		.focus_new_child = true,
		.repeat_rate = 25,
		.repeat_delay = 600,
	};
	struct loader l = { s, name, warn, data };

	load_string(&l, conf, "Theme", &s->theme);
	load_string(&l, conf, "Terminal", &s->terminal);
	load_number(&l, conf, "ChainTimeout", 60000, true, &s->chain_timeout);
	if (s->chain_timeout < 0) {
		s->chain_timeout = 0;
	}
	load_number(&l, conf, "ChainPopupDelay", 60000, true,
		&s->chain_popup_delay);
	load_number(&l, conf, "DoubleClickTime", 5000, false,
		&s->double_click_time);
	load_number(&l, conf, "DragThreshold", 100, false, &s->drag_threshold);
	load_number(&l, conf, "EdgeAttract", 500, false, &s->snap.edge_attract);
	load_number(&l, conf, "EdgeResist", 500, false, &s->snap.edge_resist);
	load_number(&l, conf, "WindowAttract", 500, false, &s->snap.window_attract);
	load_number(&l, conf, "WindowResist", 500, false, &s->snap.window_resist);
	load_bool(&l, conf, "FocusNew", &s->focus_new);
	load_bool(&l, conf, "FocusNewChild", &s->focus_new_child);
	load_number(&l, conf, "FocusDelay", 10000, false, &s->focus_delay);
	const struct conf_entry *pe = general(conf, "RaiseAfterClose");
	if (pe) {
		if (strcasecmp(pe->value, "Never") == 0) {
			s->raise_after_close = SETTINGS_RAISE_NEVER;
		} else if (strcasecmp(pe->value, "Always") == 0) {
			s->raise_after_close = SETTINGS_RAISE_ALWAYS;
		} else if (strcasecmp(pe->value, "IfCovered") == 0) {
			s->raise_after_close = SETTINGS_RAISE_IF_COVERED;
		} else {
			warnf(&l, pe, "RaiseAfterClose = \"%s\": use Never, Always "
				"or IfCovered", pe->value);
		}
	}
	pe = general(conf, "Placement");
	char bad[64];
	if (pe && !place_parse(pe->value, &s->placement, bad, sizeof(bad))) {
		warnf(&l, pe, "Placement: \"%s\" isn't a method; use Smart, "
			"Centered, CenteredOnParent, UnderMouse or MouseNotUnder "
			"(at most %d)", bad, PLACE_MAX);
	}
	pe = general(conf, "PlaceOn");
	if (pe) {
		if (strcasecmp(pe->value, "Mouse") == 0) {
			s->place_on = SETTINGS_PLACE_ON_MOUSE;
		} else if (strcasecmp(pe->value, "Active") == 0) {
			s->place_on = SETTINGS_PLACE_ON_ACTIVE;
		} else if (strcasecmp(pe->value, "Primary") == 0) {
			s->place_on = SETTINGS_PLACE_ON_PRIMARY;
		} else {
			warnf(&l, pe, "PlaceOn = \"%s\": use Mouse, Active or "
				"Primary", pe->value);
		}
	}

	/* Mod must be known before any shortcut is read. */
	const char *mod_key = nested ? "NestedModifier" : "Modifier";
	s->mod = nested ? SETTINGS_MOD_CTRL | SETTINGS_MOD_ALT : SETTINGS_MOD_SUPER;
	const struct conf_entry *e = general(conf, mod_key);
	if (e) {
		uint32_t mod = parse_modifier(e->value);
		if (mod) {
			s->mod = mod;
		} else {
			char buf[32];
			warnf(&l, e, "%s = \"%s\" is not Super, Alt, Ctrl or Shift "
				"joined with +; keeping \"%s\"", mod_key, e->value,
				settings_mods_str(s->mod, buf, sizeof(buf)));
		}
	}

	e = general(conf, "ChainQuitKey");
	if (e) {
		uint32_t mods;
		xkb_keysym_t sym;
		if (parse_key(&l, e->value, e, &mods, &sym)) {
			s->chain_quit_mods = mods;
			s->chain_quit_sym = sym;
		}
	}

	struct conf builtin;
	conf_parse_string(&builtin, defaults, "built-in defaults", warn, data);
	load_entries(&l, &builtin);
	conf_finish(&builtin);
	/* Built-in keys must not count as set in any file. */
	for (size_t i = 0; i < s->nkeys; i++) {
		s->keys[i].file = NULL;
	}
	load_entries(&l, conf);
	for (size_t i = 0; i < s->nkeys; i++) {
		s->keys[i].file = NULL;
	}
	load_keyboard(&l, conf);
	rules_load(&s->rules, conf, warn, data);
}

int settings_find_key(const struct settings *s, int chain, uint32_t mods,
		xkb_keysym_t sym) {
	int i = find_child(s, chain, mods & SETTINGS_MOD_MASK,
		xkb_keysym_to_lower(sym));
	if (i < 0 || (!s->keys[i].chain && s->keys[i].actions.len == 0)) {
		return -1;
	}
	return i;
}

const struct mouse_binding *settings_find_mouse(const struct settings *s,
		enum mouse_context context, enum mouse_event event, uint32_t mods,
		uint32_t button) {
	mods &= SETTINGS_MOD_MASK;
	for (int c = context; c >= 0; c = settings_mouse_fallback(c)) {
		for (size_t i = 0; i < s->nbuttons; i++) {
			const struct mouse_binding *b = &s->buttons[i];
			if ((int)b->context == c && b->event == event &&
					b->button == button &&
					(b->mods == mods || b->mods == SETTINGS_MODS_ANY)) {
				return b->actions.len == 0 ? NULL : b;
			}
		}
	}
	return NULL;
}

void settings_finish(struct settings *s) {
	for (size_t i = 0; i < s->nkeys; i++) {
		action_list_finish(&s->keys[i].actions);
	}
	free(s->keys);
	for (size_t i = 0; i < s->nbuttons; i++) {
		action_list_finish(&s->buttons[i].actions);
	}
	free(s->buttons);
	free(s->theme);
	free(s->terminal);
	xkb_keymap_unref(s->keymap);
	rules_finish(&s->rules);
	*s = (struct settings){0};
}
