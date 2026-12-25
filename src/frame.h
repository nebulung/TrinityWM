// SPDX-License-Identifier: GPL-2.0-or-later
/* A frame is the decoration around a window, and it holds the window.
 *
 * In milestone one a frame always holds exactly one view; grouping later
 * means a frame holding several. The frame owns the scene tree that is
 * placed on screen: its picture, its buttons, and the view's own surfaces.
 * An undecorated frame draws nothing and has no border.
 */
#ifndef TRINITYWM_FRAME_H
#define TRINITYWM_FRAME_H

#include <stdbool.h>
#include <cairo.h>
#include "theme.h"
#include "view.h"

struct wlr_buffer;
struct wlr_scene_buffer;

struct frame {
	struct view *view;
	const struct theme *theme;
	struct wlr_scene_tree *tree;      /* node.data points back to the frame */
	struct wlr_scene_buffer *image;   /* the drawn frame, behind the view */
	struct wlr_scene_buffer *close;   /* the Close button, or NULL */
	struct wlr_buffer *close_states[THEME_BUTTON_STATES];
	bool close_hover, close_pressed;
	bool decorated, focused;
	double scale;                     /* pixels per logical pixel to draw at */

	/* What the picture was last drawn for, to redraw only on change. */
	int drawn_width, drawn_height;
	bool drawn_focused;
	char *drawn_title;
	cairo_surface_t *drawn;           /* kept for hit testing */
	int titlebar_width;               /* as drawn: may hug the title */
};

struct frame *frame_create(struct wlr_scene_tree *parent, struct view *view,
	const struct theme *theme);
void frame_destroy(struct frame *frame);

/* The border around the view: the theme's, or zero when undecorated. */
struct theme_box frame_border(const struct frame *frame);

void frame_set_decorated(struct frame *frame, bool decorated);
void frame_set_focused(struct frame *frame, bool focused);
void frame_set_scale(struct frame *frame, double scale);

/* Place the view inside the frame and redraw if its size changed. Call it
 * after the view commits a new size. */
void frame_update(struct frame *frame);

/* The frame's top left corner, in layout coordinates. */
void frame_get_position(const struct frame *frame, int *x, int *y);
void frame_set_position(struct frame *frame, int x, int y);

#endif
