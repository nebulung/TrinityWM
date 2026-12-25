// SPDX-License-Identifier: GPL-2.0-or-later
/* Parts: the pieces a frame is drawn from.
 *
 * A part is a rectangle cut from a picture, drawn into a rectangle of the
 * frame, either stretched or tiled to fill it. A frame's look is a list of
 * parts drawn in order. Nine-slice is one way of making that list; theme
 * format 2 and Emerald themes make it in other ways. */
#ifndef TRINITYWM_PARTS_H
#define TRINITYWM_PARTS_H

#include <stddef.h>
#include <cairo.h>
#include "theme.h"

enum part_fill {
	PART_STRETCH,   /* scale the source to the destination */
	PART_TILE,      /* repeat the source at its own size */
};

struct part {
	cairo_surface_t *image;        /* not owned */
	double sx, sy, sw, sh;         /* source, in the picture's pixels */
	double dx, dy, dw, dh;         /* destination, in logical pixels */
	enum part_fill fill;
};

/* Draw the parts in order. scale is the pictures' pixels per logical pixel,
 * which sets a tile's logical size. Parts with no area are skipped. */
void parts_draw(cairo_t *cr, const struct part *parts, size_t count,
	double scale);

/* Cut image into nine parts at slice (logical pixels) to fill x, y, w, h.
 * Corners keep their size, shrunk evenly if the area is smaller than they
 * are. fill gives the left, top, right and bottom strips' fill, or NULL for
 * all stretched; the centre always stretches. Writes nine parts to out;
 * returns 9. */
size_t parts_nine_slice(struct part out[9], cairo_surface_t *image,
	double scale, struct theme_box slice, const enum theme_fill fill[4],
	double x, double y, double w, double h);

#endif
