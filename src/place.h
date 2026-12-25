// SPDX-License-Identifier: GPL-2.0-or-later
/* Where a new window opens: an ordered list of methods, tried in turn
 * until one finds a spot, such as "CenteredOnParent Smart UnderMouse".
 * No wlroots here, so it can be tested on its own. */
#ifndef TRINITYWM_PLACE_H
#define TRINITYWM_PLACE_H

#include <stdbool.h>
#include <stddef.h>

enum place_method {
	PLACE_SMART,              /* a free spot; else the least covered one */
	PLACE_CENTERED,           /* the middle of the screen */
	PLACE_CENTERED_ON_PARENT, /* over the window it belongs to */
	PLACE_UNDER_MOUSE,        /* its middle at the pointer */
	PLACE_MOUSE_NOT_UNDER,    /* the corner farthest from the pointer */
};

#define PLACE_MAX 8 /* methods in one list */

struct place_list {
	unsigned char method[PLACE_MAX];
	size_t len; /* 0: not set */
};

struct place_box {
	int x, y, width, height;
};

struct place_input {
	struct place_box area;  /* the screen it opens on, panels left out */
	int width, height;      /* the new window with its frame */
	const struct place_box *others; /* windows already shown */
	size_t nothers;
	bool has_parent;
	struct place_box parent;
	int cursor_x, cursor_y;
};

/* Read a list such as "Smart UnderMouse". Returns false, with the bad word
 * in bad (if not NULL), if a word isn't a method or there are too many. */
bool place_parse(const char *text, struct place_list *out,
	char *bad, size_t bad_size);

/* The top left corner for the frame: the first method in list that finds a
 * spot. Smart finds one only where nothing is covered, and CenteredOnParent
 * only with a parent; if no method finds one, the least covered spot is
 * used. The window is kept on the screen, shrunk if it is too big (out
 * gets the size too). */
struct place_box place_window(const struct place_input *in,
	const struct place_list *list);

/* Move frame the least so a tenth of it (at least 8 px) stays inside area
 * each way, and, if top, so its top edge (the titlebar) isn't above the
 * area's. (Openbox's rule.) */
struct place_box place_keep_visible(struct place_box frame,
	struct place_box area, bool top);

#endif
