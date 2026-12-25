// SPDX-License-Identifier: GPL-2.0-or-later
/* Placement methods. Smart is a least-overlap search like Openbox's: try
 * every spot where the window's edges meet the screen's or another
 * window's, and take the one that covers the least. Written afresh. */
#include "place.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static const struct {
	const char *name;
	enum place_method method;
} names[] = {
	{ "Smart", PLACE_SMART },
	{ "Centered", PLACE_CENTERED },
	{ "CenteredOnParent", PLACE_CENTERED_ON_PARENT },
	{ "UnderMouse", PLACE_UNDER_MOUSE },
	{ "MouseNotUnder", PLACE_MOUSE_NOT_UNDER },
};

bool place_parse(const char *text, struct place_list *out,
		char *bad, size_t bad_size) {
	struct place_list l = {0};
	const char *s = text;
	while (*s) {
		s += strspn(s, " ,\t");
		size_t len = strcspn(s, " ,\t");
		if (len == 0) {
			break;
		}
		size_t i = 0;
		while (i < sizeof(names) / sizeof(names[0]) &&
				(strlen(names[i].name) != len ||
				strncasecmp(names[i].name, s, len) != 0)) {
			i++;
		}
		if (i == sizeof(names) / sizeof(names[0]) || l.len == PLACE_MAX) {
			if (bad) {
				snprintf(bad, bad_size, "%.*s", (int)len, s);
			}
			return false;
		}
		l.method[l.len++] = names[i].method;
		s += len;
	}
	if (l.len == 0) {
		if (bad) {
			snprintf(bad, bad_size, "%s", text);
		}
		return false;
	}
	*out = l;
	return true;
}

static long overlap(int x, int y, int w, int h, const struct place_box *o) {
	int left = x > o->x ? x : o->x;
	int right = x + w < o->x + o->width ? x + w : o->x + o->width;
	int top = y > o->y ? y : o->y;
	int bottom = y + h < o->y + o->height ? y + h : o->y + o->height;
	if (right <= left || bottom <= top) {
		return 0;
	}
	return (long)(right - left) * (bottom - top);
}

static int clamp(int v, int lo, int hi) {
	return v > hi ? hi : v < lo ? lo : v;
}

/* Spots along one axis: the screen's two edges, and either side of each
 * other window, kept on the screen. */
static size_t candidates(int *out, int lo, int size, int len,
		const struct place_box *others, size_t n, bool vertical) {
	size_t c = 0;
	out[c++] = lo;
	out[c++] = lo + len - size;
	for (size_t i = 0; i < n; i++) {
		int start = vertical ? others[i].y : others[i].x;
		int extent = vertical ? others[i].height : others[i].width;
		out[c++] = start + extent;
		out[c++] = start - size;
	}
	for (size_t i = 0; i < c; i++) {
		out[i] = clamp(out[i], lo, lo + len - size);
	}
	return c;
}

/* The least covered spot, top left first among equals. Returns what it
 * covers. */
static long smart(const struct place_input *in, int w, int h,
		int *bx, int *by) {
	const struct place_box *a = &in->area;
	size_t n = in->nothers;
	int *xs = malloc((2 * n + 2) * sizeof(int));
	int *ys = malloc((2 * n + 2) * sizeof(int));
	if (!xs || !ys) {
		free(xs);
		free(ys);
		*bx = a->x;
		*by = a->y;
		return LONG_MAX;
	}
	size_t nx = candidates(xs, a->x, w, a->width, in->others, n, false);
	size_t ny = candidates(ys, a->y, h, a->height, in->others, n, true);
	long best = LONG_MAX;
	for (size_t j = 0; j < ny; j++) {
		for (size_t i = 0; i < nx; i++) {
			long cover = 0;
			for (size_t k = 0; k < n && cover <= best; k++) {
				cover += overlap(xs[i], ys[j], w, h, &in->others[k]);
			}
			if (cover < best || (cover == best &&
					(ys[j] < *by || (ys[j] == *by && xs[i] < *bx)))) {
				best = cover;
				*bx = xs[i];
				*by = ys[j];
			}
		}
	}
	free(xs);
	free(ys);
	return best;
}

struct place_box place_window(const struct place_input *in,
		const struct place_list *list) {
	const struct place_box *a = &in->area;
	struct place_box r = { a->x, a->y,
		in->width < a->width ? in->width : a->width,
		in->height < a->height ? in->height : a->height };
	bool found = false;
	for (size_t i = 0; i < list->len && !found; i++) {
		found = true;
		switch ((enum place_method)list->method[i]) {
		case PLACE_SMART:
			found = smart(in, r.width, r.height, &r.x, &r.y) == 0;
			break;
		case PLACE_CENTERED:
			r.x = a->x + (a->width - r.width) / 2;
			r.y = a->y + (a->height - r.height) / 2;
			break;
		case PLACE_CENTERED_ON_PARENT:
			found = in->has_parent;
			r.x = in->parent.x + (in->parent.width - r.width) / 2;
			r.y = in->parent.y + (in->parent.height - r.height) / 2;
			break;
		case PLACE_UNDER_MOUSE:
			r.x = in->cursor_x - r.width / 2;
			r.y = in->cursor_y - r.height / 2;
			break;
		case PLACE_MOUSE_NOT_UNDER: {
			bool left = in->cursor_x < a->x + a->width / 2;
			bool top = in->cursor_y < a->y + a->height / 2;
			r.x = left ? a->x + a->width - r.width : a->x;
			r.y = top ? a->y + a->height - r.height : a->y;
			break;
		}
		}
	}
	if (!found) {
		smart(in, r.width, r.height, &r.x, &r.y);
	}
	r.x = clamp(r.x, a->x, a->x + a->width - r.width);
	r.y = clamp(r.y, a->y, a->y + a->height - r.height);
	return r;
}

static int visible_part(int len) {
	int v = len / 10 > 8 ? len / 10 : 8;
	return v < len ? v : len;
}

struct place_box place_keep_visible(struct place_box frame,
		struct place_box area, bool top) {
	int vw = visible_part(frame.width), vh = visible_part(frame.height);
	frame.x = clamp(frame.x, area.x + vw - frame.width,
		area.x + area.width - vw);
	frame.y = clamp(frame.y, area.y + vh - frame.height,
		area.y + area.height - vh);
	if (top && frame.y < area.y) {
		frame.y = area.y;
	}
	return frame;
}
