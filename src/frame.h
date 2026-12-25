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
#include <stdint.h>
#include <cairo.h>
#include "theme.h"
#include "view.h"

struct wlr_buffer;
struct wlr_scene_buffer;

/* What a point on the frame does when clicked. */
enum frame_part {
	FRAME_PART_NONE,     /* nothing: the click passes through */
	FRAME_PART_TITLEBAR, /* the titlebar */
	FRAME_PART_BORDER,   /* solid artwork elsewhere */
	FRAME_PART_RESIZE,   /* a resize zone; see edges */
	FRAME_PART_CLOSE,    /* the Close button */
};

struct frame_hit {
	enum frame_part part;
	uint32_t edges;      /* enum wlr_edges, for FRAME_PART_RESIZE */
};

struct frame {
	struct view *view;
	const struct theme *theme;
	struct wlr_scene_tree *tree;      /* node.data points back to the frame */
	struct wlr_scene_buffer *image;   /* the drawn frame, behind the view */
	struct wlr_scene_buffer *close;   /* the Close button, or NULL */
	struct wlr_buffer *close_states[THEME_BUTTON_STATES];
	bool close_hover, close_pressed;
	bool decorated, focused;
	bool attention;                   /* the window wants attention */
	double scale;                     /* pixels per logical pixel to draw at */

	/* What the picture was last drawn for, to redraw only on change. */
	int drawn_width, drawn_height;
	bool drawn_focused, drawn_attention;
	char *drawn_title;
	cairo_surface_t *drawn;           /* kept for hit testing */
	int titlebar_width;               /* as drawn: may hug the title */
};

struct frame *frame_create(struct wlr_scene_tree *parent, struct view *view,
	const struct theme *theme);
void frame_destroy(struct frame *frame);

/* Draw the frame with another theme, such as after a reload. */
void frame_set_theme(struct frame *frame, const struct theme *theme);

/* The border around the view: the theme's, or zero when undecorated. */
struct theme_box frame_border(const struct frame *frame);

void frame_set_decorated(struct frame *frame, bool decorated);
void frame_set_focused(struct frame *frame, bool focused);
/* Show the theme's Attention look, for a window that wants attention. */
void frame_set_attention(struct frame *frame, bool attention);
void frame_set_scale(struct frame *frame, double scale);

/* Place the view inside the frame and redraw if its size changed. Call it
 * after the view commits a new size. */
void frame_update(struct frame *frame);

/* What the frame does at x, y in layout coordinates. The rule: the Close
 * button, resize zones and the titlebar always catch clicks; elsewhere,
 * artwork fainter than the theme's ClickThrough lets them through. */
struct frame_hit frame_hit_at(const struct frame *frame, double x, double y);

/* Show the Close button hovered and/or pressed. */
void frame_set_close_state(struct frame *frame, bool hover, bool pressed);

/* The frame's top left corner, in layout coordinates. */
void frame_get_position(const struct frame *frame, int *x, int *y);
void frame_set_position(struct frame *frame, int x, int y);

#endif
