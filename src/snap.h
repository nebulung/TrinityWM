/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Snapping a moved or resized window to screen edges and other windows.
 * No wlroots here, so it can be tested on its own. */
#ifndef TRINITYWM_SNAP_H
#define TRINITYWM_SNAP_H

#include <stdbool.h>
#include <stddef.h>

struct snap_box {
	int x, y, width, height;
};

/* Distances in pixels; 0 turns that kind off. Attract pulls an edge onto
 * a line it comes near. Resist holds an edge at a line it is pushed
 * across, until it has gone that far past. */
struct snap_config {
	int edge_attract, edge_resist;
	int window_attract, window_resist;
};

struct snap_input {
	/* The usable area, then the whole screen: edges snap to both. */
	struct snap_box area, screen;
	const struct snap_box *others; /* windows to snap beside */
	size_t nothers;
};

enum {
	SNAP_LEFT = 1, SNAP_RIGHT = 2, SNAP_TOP = 4, SNAP_BOTTOM = 8,
};

/* Moving: prev is the window's outer box now, *want where the pointer
 * would put it. *want's position is snapped; its size is kept. */
void snap_move(const struct snap_input *in, const struct snap_config *cfg,
	struct snap_box prev, struct snap_box *want);

/* Resizing: only the edges given (SNAP_*) are snapped, and the opposite
 * edges stay where they are. */
void snap_resize(const struct snap_input *in, const struct snap_config *cfg,
	unsigned edges, struct snap_box prev, struct snap_box *want);

/* Where an edge (one SNAP_*) of box goes when it jumps to the next line
 * that way: a screen edge, or the side of a window beside it. Returns
 * the edge's own place if there is none. */
int snap_next_line(const struct snap_input *in, struct snap_box box,
	unsigned edge);

#endif
