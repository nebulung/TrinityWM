// SPDX-License-Identifier: GPL-2.0-or-later
/* trinitywm.conf turned into settings: the terminal, the Mod key, shortcuts
 * and Mod+drag. Knows nothing about wlroots, so it can be tested alone.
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
#include "conf.h"

/* The same values as wlroots' WLR_MODIFIER_*; trinitywm.c checks this. */
#define SETTINGS_MOD_SHIFT 1u
#define SETTINGS_MOD_CTRL  4u
#define SETTINGS_MOD_ALT   8u
#define SETTINGS_MOD_SUPER 64u
#define SETTINGS_MOD_MASK \
	(SETTINGS_MOD_SHIFT | SETTINGS_MOD_CTRL | SETTINGS_MOD_ALT | SETTINGS_MOD_SUPER)

enum action {
	ACTION_NONE,
	ACTION_TERMINAL,
	ACTION_CLOSE,
	ACTION_QUIT,
	ACTION_EXEC,
	ACTION_MOVE,
	ACTION_RESIZE,
};

struct key_binding {
	uint32_t mods;
	xkb_keysym_t sym; /* lower case */
	enum action action;
	char *command; /* ACTION_EXEC only */
};

struct mouse_binding {
	uint32_t mods;
	uint32_t button; /* BTN_LEFT and so on */
	enum action action;
};

struct settings {
	char *theme;
	char *terminal;
	uint32_t mod; /* what "Mod" stood for */
	struct key_binding *keys;
	size_t nkeys;
	struct mouse_binding *buttons;
	size_t nbuttons;
};

/* Fill s from conf, which may be empty. nested picks NestedModifier over
 * Modifier. name is used only in warnings. Release s with settings_finish. */
void settings_load(struct settings *s, const struct conf *conf, bool nested,
	const char *name, conf_warn_fn warn, void *data);

/* The binding for these modifiers (masked with SETTINGS_MOD_MASK) and keysym
 * (any case), or NULL. A binding switched off with "None" is never returned. */
const struct key_binding *settings_find_key(const struct settings *s,
	uint32_t mods, xkb_keysym_t sym);
const struct mouse_binding *settings_find_button(const struct settings *s,
	uint32_t mods, uint32_t button);

/* "Ctrl+Alt" and so on, for logging. buf should hold 32 bytes. */
const char *settings_mods_str(uint32_t mods, char *buf, size_t size);

void settings_finish(struct settings *s);

#endif
