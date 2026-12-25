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

static const struct { const char *name; uint32_t mod; } mod_names[] = {
	{ "Super", SETTINGS_MOD_SUPER },
	{ "Alt", SETTINGS_MOD_ALT },
	{ "Ctrl", SETTINGS_MOD_CTRL },
	{ "Shift", SETTINGS_MOD_SHIFT },
};

static uint32_t mod_from_name(const char *name) {
	for (size_t i = 0; i < sizeof(mod_names) / sizeof(mod_names[0]); i++) {
		if (strcasecmp(name, mod_names[i].name) == 0) {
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

/* Split "A+B+C" into parts. Returns the number of parts, or -1 if there are
 * too many or one is empty. */
static int split_plus(const char *text, char parts[][64], int max) {
	int n = 0;
	const char *p = text;
	for (;;) {
		const char *end = strchr(p, '+');
		size_t len = end ? (size_t)(end - p) : strlen(p);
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

/* A Modifier setting: modifier names only, at least one. 0 if invalid. */
static uint32_t parse_modifier(const char *text) {
	char parts[8][64];
	int n = split_plus(text, parts, 8);
	uint32_t mods = 0;
	for (int i = 0; i < n; i++) {
		uint32_t mod = mod_from_name(parts[i]);
		if (!mod) {
			return 0;
		}
		mods |= mod;
	}
	return mods;
}

/* A shortcut: modifiers (Mod included) and exactly one other part, which
 * the caller turns into a key or button. Returns false after warning. */
static bool parse_combo(struct loader *l, const char *text, const struct conf_entry *at,
		uint32_t *mods, char last[64]) {
	char parts[8][64];
	int n = split_plus(text, parts, 8);
	if (n < 0) {
		warnf(l, at, "\"%s\" is not a shortcut: join keys with single +", text);
		return false;
	}
	*mods = 0;
	last[0] = '\0';
	for (int i = 0; i < n; i++) {
		uint32_t mod = strcasecmp(parts[i], "Mod") == 0 ?
			l->s->mod : mod_from_name(parts[i]);
		if (mod) {
			*mods |= mod;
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

static void add_key(struct loader *l, const char *combo, const char *value,
		const struct conf_entry *at) {
	uint32_t mods;
	char keyname[64];
	if (!parse_combo(l, combo, at, &mods, keyname)) {
		return;
	}
	xkb_keysym_t sym = xkb_keysym_from_name(keyname,
		XKB_KEYSYM_CASE_INSENSITIVE);
	if (sym == XKB_KEY_NoSymbol) {
		warnf(l, at, "unknown key \"%s\" in \"%s\"", keyname, combo);
		return;
	}
	sym = xkb_keysym_to_lower(sym);

	enum action action;
	const char *command = NULL;
	if (strcasecmp(value, "Terminal") == 0) {
		action = ACTION_TERMINAL;
	} else if (strcasecmp(value, "Close") == 0) {
		action = ACTION_CLOSE;
	} else if (strcasecmp(value, "Quit") == 0) {
		action = ACTION_QUIT;
	} else if (strcasecmp(value, "None") == 0) {
		action = ACTION_NONE;
	} else if (strncasecmp(value, "Exec", 4) == 0 &&
			(value[4] == '\0' || isspace((unsigned char)value[4]))) {
		command = value + 4;
		while (isspace((unsigned char)*command)) {
			command++;
		}
		if (!*command) {
			warnf(l, at, "\"Exec\" needs a command after it");
			return;
		}
		action = ACTION_EXEC;
	} else {
		warnf(l, at, "unknown action \"%s\"; use Terminal, Close, Quit, "
			"Exec command or None", value);
		return;
	}

	struct settings *s = l->s;
	struct key_binding *b = NULL;
	for (size_t i = 0; i < s->nkeys; i++) {
		if (s->keys[i].mods == mods && s->keys[i].sym == sym) {
			b = &s->keys[i];
			free(b->command);
			break;
		}
	}
	if (!b) {
		s->keys = xrealloc(s->keys, (s->nkeys + 1) * sizeof(*s->keys));
		b = &s->keys[s->nkeys++];
	}
	*b = (struct key_binding){ mods, sym, action,
		command ? xstrdup(command) : NULL };
}

static void add_button(struct loader *l, const char *combo, const char *value,
		const struct conf_entry *at) {
	uint32_t mods;
	char name[64];
	if (!parse_combo(l, combo, at, &mods, name)) {
		return;
	}
	uint32_t button;
	if (strcasecmp(name, "Left") == 0) {
		button = BTN_LEFT;
	} else if (strcasecmp(name, "Middle") == 0) {
		button = BTN_MIDDLE;
	} else if (strcasecmp(name, "Right") == 0) {
		button = BTN_RIGHT;
	} else {
		warnf(l, at, "unknown button \"%s\"; use Left, Middle or Right", name);
		return;
	}

	enum action action;
	if (strcasecmp(value, "Move") == 0) {
		action = ACTION_MOVE;
	} else if (strcasecmp(value, "Resize") == 0) {
		action = ACTION_RESIZE;
	} else if (strcasecmp(value, "None") == 0) {
		action = ACTION_NONE;
	} else {
		warnf(l, at, "unknown action \"%s\"; use Move, Resize or None", value);
		return;
	}

	struct settings *s = l->s;
	struct mouse_binding *b = NULL;
	for (size_t i = 0; i < s->nbuttons; i++) {
		if (s->buttons[i].mods == mods && s->buttons[i].button == button) {
			b = &s->buttons[i];
			break;
		}
	}
	if (!b) {
		s->buttons = xrealloc(s->buttons,
			(s->nbuttons + 1) * sizeof(*s->buttons));
		b = &s->buttons[s->nbuttons++];
	}
	*b = (struct mouse_binding){ mods, button, action };
}

/* The last entry for General/key, or NULL. */
static const struct conf_entry *general(const struct conf *conf,
		const char *key) {
	for (size_t i = conf->len; i-- > 0;) {
		if (strcasecmp(conf->entries[i].section, "General") == 0 &&
				strcasecmp(conf->entries[i].key, key) == 0) {
			return &conf->entries[i];
		}
	}
	return NULL;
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

void settings_load(struct settings *s, const struct conf *conf, bool nested,
		const char *name, conf_warn_fn warn, void *data) {
	*s = (struct settings){
		.theme = xstrdup("reliquary"),
		.terminal = xstrdup("foot"),
	};
	struct loader l = { s, name, warn, data };

	load_string(&l, conf, "Theme", &s->theme);
	load_string(&l, conf, "Terminal", &s->terminal);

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

	add_key(&l, "Mod+Return", "Terminal", 0);
	add_key(&l, "Mod+Q", "Close", 0);
	add_key(&l, "Mod+Shift+E", "Quit", 0);
	add_button(&l, "Mod+Left", "Move", 0);
	add_button(&l, "Mod+Right", "Resize", 0);

	for (size_t i = 0; i < conf->len; i++) {
		const struct conf_entry *c = &conf->entries[i];
		if (strcasecmp(c->section, "General") == 0) {
			if (strcasecmp(c->key, "Theme") != 0 &&
					strcasecmp(c->key, "Terminal") != 0 &&
					strcasecmp(c->key, "Modifier") != 0 &&
					strcasecmp(c->key, "NestedModifier") != 0) {
				warnf(&l, c, "unknown setting \"%s\" in General", c->key);
			}
		} else if (strcasecmp(c->section, "Keys") == 0) {
			add_key(&l, c->key, c->value, c);
		} else if (strcasecmp(c->section, "Mouse") == 0) {
			add_button(&l, c->key, c->value, c);
		} else {
			/* Report each unknown section once, at its first setting. */
			bool seen = false;
			for (size_t j = 0; j < i && !seen; j++) {
				seen = strcasecmp(conf->entries[j].section, c->section) == 0;
			}
			if (!seen) {
				warnf(&l, c, "unknown section \"%s\"; use General, "
					"Keys or Mouse", c->section);
			}
		}
	}
}

const struct key_binding *settings_find_key(const struct settings *s,
		uint32_t mods, xkb_keysym_t sym) {
	mods &= SETTINGS_MOD_MASK;
	sym = xkb_keysym_to_lower(sym);
	for (size_t i = 0; i < s->nkeys; i++) {
		if (s->keys[i].mods == mods && s->keys[i].sym == sym) {
			return s->keys[i].action == ACTION_NONE ? NULL : &s->keys[i];
		}
	}
	return NULL;
}

const struct mouse_binding *settings_find_button(const struct settings *s,
		uint32_t mods, uint32_t button) {
	mods &= SETTINGS_MOD_MASK;
	for (size_t i = 0; i < s->nbuttons; i++) {
		if (s->buttons[i].mods == mods && s->buttons[i].button == button) {
			return s->buttons[i].action == ACTION_NONE ? NULL : &s->buttons[i];
		}
	}
	return NULL;
}

void settings_finish(struct settings *s) {
	for (size_t i = 0; i < s->nkeys; i++) {
		free(s->keys[i].command);
	}
	free(s->keys);
	free(s->buttons);
	free(s->theme);
	free(s->terminal);
	*s = (struct settings){0};
}
