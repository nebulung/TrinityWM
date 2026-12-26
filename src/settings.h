// SPDX-License-Identifier: GPL-2.0-or-later
/* trinitywm.conf turned into settings: the terminal, the Mod key, keys and
 * key chains, mouse bindings and the keyboard layout. Knows nothing about wlroots, so it can be tested alone.
 *
 * Every setting starts at its default. A bad value is reported through the
 * warn callback with its line number and leaves the default in place.
 */
#ifndef TRINITYWM_SETTINGS_H
#define TRINITYWM_SETTINGS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <xkbcommon/xkbcommon.h>
#include "action.h"
#include "conf.h"
#include "place.h"
#include "snap.h"
#include "rules.h"

/* The same values as wlroots' WLR_MODIFIER_*; trinitywm.c checks this. */
#define SETTINGS_MOD_SHIFT 1u
#define SETTINGS_MOD_CTRL  4u
#define SETTINGS_MOD_ALT   8u
#define SETTINGS_MOD_SUPER 64u
#define SETTINGS_MOD_MASK \
	(SETTINGS_MOD_SHIFT | SETTINGS_MOD_CTRL | SETTINGS_MOD_ALT | SETTINGS_MOD_SUPER)

/* Keys form a tree. A chain is a key that leads to more keys, such as C-x
 * then b; keys inside it have its index as parent. */
struct key_binding {
	uint32_t mods;
	xkb_keysym_t sym; /* lower case */
	int parent;       /* the chain it is in; -1 at the top, -2 if dropped */
	bool chain;
	bool chroot;      /* a chain that stays active until left */
	struct action_list actions; /* not for chains; empty: switched off */
	const char *file; /* where it was set; valid only while loading */
};

/* Where on screen a mouse binding applies: Openbox's contexts, plus Border
 * for solid frame artwork outside the titlebar and resize zones. */
enum mouse_context {
	MOUSE_ROOT,       /* the desktop: no window */
	MOUSE_CLIENT,     /* inside the app's window */
	MOUSE_FRAME,      /* anywhere on a window, the app included */
	MOUSE_TITLEBAR,
	MOUSE_BORDER,
	MOUSE_TOP, MOUSE_BOTTOM, MOUSE_LEFT, MOUSE_RIGHT,
	MOUSE_TLCORNER, MOUSE_TRCORNER, MOUSE_BLCORNER, MOUSE_BRCORNER,
	MOUSE_CLOSE, MOUSE_MAXIMIZE, MOUSE_ICONIFY, MOUSE_SHADE,
	MOUSE_ALLDESKTOPS, MOUSE_ICON, MOUSE_ABOVE,
	MOUSE_CONTEXTS,
};

enum mouse_event {
	MOUSE_PRESS, MOUSE_RELEASE, MOUSE_CLICK, MOUSE_DOUBLECLICK, MOUSE_DRAG,
	MOUSE_ENTER, MOUSE_LEAVE,
	MOUSE_EVENTS,
};

/* Scroll steps, which act as buttons named Up and Down. */
#define SETTINGS_BUTTON_UP   0x10001u
#define SETTINGS_BUTTON_DOWN 0x10002u
/* Enter and Leave have no button; "Any" matches any modifiers. */
#define SETTINGS_MODS_ANY    0x80000000u

struct mouse_binding {
	enum mouse_context context;
	enum mouse_event event;
	uint32_t mods;
	uint32_t button; /* BTN_LEFT and so on; 0 for Enter and Leave */
	struct action_list actions;
};

/* Which screen a new window without a parent opens on. */
enum settings_place_on {
	SETTINGS_PLACE_ON_MOUSE,   /* the one with the pointer */
	SETTINGS_PLACE_ON_ACTIVE,  /* the focused window's */
	SETTINGS_PLACE_ON_PRIMARY, /* the first one */
};

/* Whether the window focused after a close is raised too. */
enum settings_raise_after_close {
	SETTINGS_RAISE_NEVER,
	SETTINGS_RAISE_ALWAYS,
	SETTINGS_RAISE_IF_COVERED, /* only when another window overlaps it */
};

struct settings {
	struct rules rules;
	char *theme;
	char *terminal;
	uint32_t mod; /* what "Mod" stood for */
	struct key_binding *keys;
	size_t nkeys;
	uint32_t chain_quit_mods; /* leaves every chain at once */
	xkb_keysym_t chain_quit_sym;
	int chain_timeout;        /* ms; 0: chains never time out */
	int chain_popup_delay;    /* ms before the typed keys show; -1: never */
	struct mouse_binding *buttons;
	size_t nbuttons;
	int double_click_time;    /* ms */
	int drag_threshold;       /* pixels */
	struct place_list placement; /* where new windows open */
	enum settings_place_on place_on;
	struct snap_config snap;  /* EdgeAttract, EdgeResist, WindowAttract, WindowResist */
	bool focus_new;           /* new windows take focus */
	bool focus_new_child;     /* so do new dialogs of the focused window */
	int focus_delay;          /* ms before a window's Enter actions run */
	enum settings_raise_after_close raise_after_close;
	/* The layout the Keyboard section and XKB_DEFAULT_* name. If it doesn't
	 * compile, the one without the section's keys, then plain "us". NULL
	 * only if xkb has no layouts at all. */
	struct xkb_keymap *keymap;
	int repeat_rate;          /* keys a second; 0: held keys don't repeat */
	int repeat_delay;         /* ms */
};

/* Fill s from conf, which may be empty. nested picks NestedModifier over
 * Modifier. name is used only in warnings. Release s with settings_finish. */
void settings_load(struct settings *s, const struct conf *conf, bool nested,
	const char *name, conf_warn_fn warn, void *data);

/* The key for these modifiers (masked with SETTINGS_MOD_MASK) and keysym
 * (any case) inside chain (-1: the top), as an index into s->keys, or -1.
 * A key switched off with "None" is never returned. */
int settings_find_key(const struct settings *s, int chain, uint32_t mods,
	xkb_keysym_t sym);

/* The binding for this event, falling back from a corner to its edge, from
 * a button or Border to Titlebar, and from any part of a window to Frame.
 * NULL if none, or if it was switched off with "None". */
const struct mouse_binding *settings_find_mouse(const struct settings *s,
	enum mouse_context context, enum mouse_event event, uint32_t mods,
	uint32_t button);

/* Where context falls back to, or -1. */
int settings_mouse_fallback(enum mouse_context context);

const char *settings_context_name(enum mouse_context context);

/* "Ctrl+Alt" and so on, for logging. buf should hold 32 bytes. */
const char *settings_mods_str(uint32_t mods, char *buf, size_t size);

/* A key written the Openbox way, such as "C-S-x". buf should hold 64. */
const char *settings_key_str(uint32_t mods, xkb_keysym_t sym, char *buf,
	size_t size);

void settings_finish(struct settings *s);

#endif
