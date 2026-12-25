// SPDX-License-Identifier: GPL-2.0-or-later
/* Actions: one language for keys, mouse, menus, rules and trinitywm-ctl.
 *
 * A binding holds a list of actions run in order, separated by ;
 * such as "Raise; Execute foot". A ; inside single or double quotes belongs
 * to the action. Names follow Openbox where Openbox has the action, and
 * ignore case. "None" or "" is an empty list, which switches a binding off.
 *
 * Each action says where it may be used. The parser refuses an action in the
 * wrong place, or one that is planned but not built yet, with a message
 * that says why. Knows nothing about wlroots, so it can be tested alone.
 */
#ifndef TRINITYWM_ACTION_H
#define TRINITYWM_ACTION_H

#include <stdbool.h>
#include <stddef.h>

enum action_type {
	ACTION_EXECUTE,     /* run arg with /bin/sh -c */
	ACTION_TERMINAL,    /* run the Terminal setting */
	ACTION_CLOSE,
	ACTION_FOCUS,
	ACTION_RAISE,
	ACTION_LOWER,
	ACTION_MOVE,        /* drag the window, from a mouse binding */
	ACTION_RESIZE,      /* drag the nearest corner, from a mouse binding */
	ACTION_RECONFIGURE, /* reload settings and theme */
	ACTION_EXIT,
	ACTION_BREAKCHROOT, /* leave the key chain mode you are in */
};

/* Where an action list is used. */
enum action_where {
	ACTION_IN_KEY   = 1u << 0,
	ACTION_IN_MOUSE = 1u << 1,
	ACTION_IN_MENU  = 1u << 2,
	ACTION_IN_CTL   = 1u << 3,
};

struct action {
	enum action_type type;
	char *arg; /* NULL when the action takes none */
};

struct action_list {
	struct action *v;
	size_t len;
};

/* Parse text into out, for use in where. On a mistake, returns false with a
 * message in err and out empty. Release out with action_list_finish either
 * way. */
bool action_list_parse(struct action_list *out, const char *text,
	enum action_where where, char *err, size_t err_size);

void action_list_finish(struct action_list *list);

/* A deep copy. */
void action_list_copy(struct action_list *dst, const struct action_list *src);

/* The action's name as written in a config file. */
const char *action_name(enum action_type type);

/* list written back as text, for logging. */
const char *action_list_str(const struct action_list *list, char *buf,
	size_t size);

#endif
