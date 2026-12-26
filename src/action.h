// SPDX-License-Identifier: GPL-2.0-or-later
/* Actions: one language for keys, mouse, menus, rules and trinitywm-ctl.
 *
 * A binding holds a list of actions run in order, separated by ;
 * such as "Raise; Execute foot". A ; inside single or double quotes belongs
 * to the action. Names follow Openbox where Openbox has the action, and
 * ignore case. "None" or "" is an empty list, which switches a binding off.
 *
 * If and ForEach choose actions by what a window is like:
 *   If app_id=firefox { Focus; Raise } Else { Execute firefox }
 *   ForEach !focused { Lower }
 *   ForEach { If app_id=foot { Focus; Stop } }; Terminal
 * Conditions are separated by spaces and must all hold; ! turns one round.
 * focused, decorated, maximized, maximizedhorizontal, maximizedvertical,
 * iconified, shaded, omnipresent, fullscreen, marked, tagged and tabbed
 * are yes or no; app_id= and
 * title= take a pattern
 * with * and ?, capitals ignored, quoted if it holds spaces. ForEach runs
 * its { } on every window that meets its conditions, and Else on the rest.
 * Stop ends the whole list, ForEach included.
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
	ACTION_RAISELOWER,      /* raise if covered, else lower */
	ACTION_UNFOCUS,
	ACTION_FOCUSTOBOTTOM,
	ACTION_MOVE,        /* drag the window; from a key, with the arrows */
	ACTION_RESIZE,      /* drag the nearest corner; from a key, arrows */
	ACTION_RECONFIGURE, /* reload settings and theme */
	ACTION_EXIT,
	ACTION_BREAKCHROOT, /* leave the key chain mode you are in */
	ACTION_IF,
	ACTION_FOREACH,
	ACTION_STOP,
	ACTION_ICONIFY,
	ACTION_MAXIMIZE,        /* value: which axes, ACTION_DIR_* */
	ACTION_UNMAXIMIZE,
	ACTION_TOGGLEMAXIMIZE,
	ACTION_SHADE,
	ACTION_UNSHADE,
	ACTION_TOGGLESHADE,
	ACTION_SHADELOWER,      /* shade, or lower if already shaded */
	ACTION_UNSHADERAISE,    /* unshade, or raise if not shaded */
	ACTION_TOGGLEFULLSCREEN,
	ACTION_TOGGLEOMNIPRESENT,
	ACTION_TOGGLEALWAYSONTOP,
	ACTION_TOGGLEALWAYSONBOTTOM,
	ACTION_SENDTOTOPLAYER,
	ACTION_SENDTONORMALLAYER,
	ACTION_SENDTOBOTTOMLAYER,
	ACTION_SENDTOLAYER,     /* value: 0 bottom, 1 normal, 2 top (enum frame_layer) */
	ACTION_ACTIVATECLIENTREL,  /* value: tabs to the right, < 0 left */
	ACTION_ACTIVATECLIENTNUM,  /* value: the tab's place, from 1 */
	ACTION_MOVECLIENTREL,      /* value: places to move the tab right */
	ACTION_DETACH,             /* the tab into a frame of its own */
	ACTION_DETACHSPLITHORZ,    /* ... taking the right half of the frame */
	ACTION_DETACHSPLITVERT,    /* ... taking the bottom half */
	ACTION_TOGGLEMARKED,
	ACTION_ATTACHMARKED,       /* the marked windows join this frame */
	ACTION_TOGGLETAGGED,       /* new windows join this frame */
	ACTION_ATTACHCLIENTINNEXTFRAME,
	ACTION_ATTACHCLIENTINPREVFRAME,
	ACTION_GROUPINGDRAG,       /* drag a tab onto another frame, or off */
	ACTION_NEXTWINDOW,         /* the window focused before, and so on */
	ACTION_PREVIOUSWINDOW,     /* the other way: longest ago first */
};

/* The axes Maximize and its kin work on. */
enum action_dir {
	ACTION_DIR_HORIZONTAL = 1,
	ACTION_DIR_VERTICAL = 2,
	ACTION_DIR_BOTH = 3,
};

enum action_query_type {
	QUERY_FOCUSED,
	QUERY_DECORATED,
	QUERY_APP_ID,
	QUERY_TITLE,
	QUERY_MAXIMIZED,            /* both ways */
	QUERY_MAXIMIZEDHORIZONTAL,
	QUERY_MAXIMIZEDVERTICAL,
	QUERY_ICONIFIED,
	QUERY_SHADED,
	QUERY_OMNIPRESENT,
	QUERY_FULLSCREEN,
	QUERY_MARKED,
	QUERY_TAGGED,               /* its frame takes new windows */
	QUERY_TABBED,               /* its frame holds more than one */
};

struct action_query {
	enum action_query_type type;
	bool negate;
	char *pattern; /* app_id and title */
};

/* What If and ForEach test a window by. */
struct action_window {
	bool focused, decorated;
	bool maximized_horizontal, maximized_vertical;
	bool iconified, shaded, omnipresent, fullscreen;
	bool marked, tagged, tabbed;
	const char *app_id, *title; /* may be NULL */
};

/* Where an action list is used. */
enum action_where {
	ACTION_IN_KEY   = 1u << 0,
	ACTION_IN_MOUSE = 1u << 1,
	ACTION_IN_MENU  = 1u << 2,
	ACTION_IN_CTL   = 1u << 3,
};

struct action_list;

struct action {
	enum action_type type;
	char *arg; /* NULL when the action takes none */
	int value; /* Maximize and its kin: enum action_dir; tabs: a number */
	/* If and ForEach: */
	struct action_query *queries;
	size_t nqueries;
	struct action_list *then, *otherwise; /* never NULL for these two */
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

/* Whether w meets every condition of an If or ForEach. NULL, for no
 * window, meets none, but !condition holds for it. */
bool action_test(const struct action *action, const struct action_window *w);

/* The action's name as written in a config file. */
const char *action_name(enum action_type type);

/* list written back as text, for logging. */
const char *action_list_str(const struct action_list *list, char *buf,
	size_t size);

#endif
