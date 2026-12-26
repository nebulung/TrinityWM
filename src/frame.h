// SPDX-License-Identifier: GPL-2.0-or-later
/* A frame is the decoration around a window, and it holds the window.
 *
 * A frame holds one or more views as tabs, one of them shown. It owns the
 * scene tree that is placed on screen: its picture, its buttons, and the
 * views' own surfaces. It also owns the window's place and state, which
 * all its tabs share. With more than one tab the titlebar is split between
 * them, each drawn with the titlebar picture. An undecorated frame draws
 * nothing and has no border; a frame with tabs is always decorated.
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

/* The stacking layers, bottom first. */
enum frame_layer {
	FRAME_LAYER_BELOW,
	FRAME_LAYER_NORMAL,
	FRAME_LAYER_ABOVE,
	FRAME_LAYER_FULLSCREEN,
	FRAME_LAYERS,
};

/* Which ways a frame is maximised. */
enum {
	FRAME_MAX_HORIZONTAL = 1,
	FRAME_MAX_VERTICAL = 2,
};

/* What a point on the frame does when clicked. */
enum frame_part {
	FRAME_PART_NONE,     /* nothing: the click passes through */
	FRAME_PART_TITLEBAR, /* the titlebar */
	FRAME_PART_BORDER,   /* solid artwork elsewhere */
	FRAME_PART_RESIZE,   /* a resize zone; see edges */
	FRAME_PART_BUTTON,   /* a button; see button */
};

struct frame_hit {
	enum frame_part part;
	uint32_t edges;      /* enum wlr_edges, for FRAME_PART_RESIZE */
	enum theme_button_kind button; /* for FRAME_PART_BUTTON */
	struct view *tab;    /* for FRAME_PART_TITLEBAR: the tab there */
};

struct frame_button {
	struct wlr_scene_buffer *node;    /* NULL if the theme has none */
	struct wlr_buffer *states[THEME_BUTTON_STATES];
	bool hover, pressed;
};

struct frame {
	struct wl_list link;              /* server->frames */
	struct view *view;                /* the tab shown */
	struct wl_list views;             /* every tab, in order */
	const struct theme *base;         /* the theme, for every frame */
	const struct theme *theme;        /* the look drawn: base, or one of
	                                   * its variants */
	struct wlr_scene_tree *tree;      /* node.data points back to the frame */
	struct wlr_scene_buffer *image;   /* the drawn frame, behind the view */
	struct frame_button buttons[THEME_BUTTON_KINDS];
	bool decorated, focused;
	bool tagged;                      /* new windows join this frame */
	bool attention;                   /* the window wants attention */
	bool dialog;                      /* the shown tab is a dialog */
	unsigned rule_variants;           /* the shown tab's rule Variant */
	float opacity_focused, opacity_unfocused; /* the shown tab's rule
	                                   * Opacity, 0 to 1 */

	/* The window's state. The frame draws shaded and fullscreen; the rest
	 * is kept here for the window manager and for toggled buttons. */
	bool shaded;      /* rolled up to its titlebar */
	bool fullscreen;  /* no decoration, covers its output */
	bool iconified;   /* hidden until focused again */
	bool sticky;      /* on every workspace */
	unsigned maximized;               /* FRAME_MAX_* */
	enum frame_layer layer;           /* below, normal or above */
	struct wlr_box restore;           /* the window's box before maximise
	                                   * or fullscreen, layout coordinates */
	double scale;                     /* pixels per logical pixel to draw at */
	/* While NextWindow is walking the windows: its place in the stacking,
	 * from 1 at the bottom, and whether it was iconified at the start. */
	int cycle_z;
	bool cycle_iconified;

	/* What the picture was last drawn for, to redraw only on change. */
	int drawn_width, drawn_height;
	bool drawn_focused, drawn_attention;
	char *drawn_title;                /* every tab's title, and which is
	                                   * shown */
	cairo_surface_t *drawn;           /* kept for hit testing */
	int titlebar_width;               /* as drawn: may hug the title */
};

struct frame *frame_create(struct wlr_scene_tree *parent, struct view *view,
	const struct theme *theme);
void frame_destroy(struct frame *frame);

/* Draw the frame with another theme, such as after a reload. */
void frame_set_theme(struct frame *frame, const struct theme *theme);

/* Switch to the theme's variant for the frame's state (Urgent, Shaded,
 * Maximized, Dialog), if it has one. Shading and attention do this
 * themselves; call it after changing maximized or dialog. */
void frame_update_variant(struct frame *frame);

/* The border around the view: the theme's, or zero when undecorated or
 * fullscreen. */
struct theme_box frame_border(const struct frame *frame);

/* Add a tab after another (NULL: at the end). It is shown only if it is the
 * first; to show it, focus it. */
void frame_add_view(struct frame *frame, struct view *view,
	struct view *after);
/* Take a tab out, showing its neighbour if it was shown. The caller gives
 * the view another frame. */
void frame_remove_view(struct frame *frame, struct view *view);
/* Put a tab where target is, moving the tabs between along. */
void frame_move_view(struct frame *frame, struct view *view,
	struct view *target);
/* Show this tab. */
void frame_show_view(struct frame *frame, struct view *view);
int frame_count_views(const struct frame *frame);
/* The tab n places right of view (left if n < 0), wrapping round. */
struct view *frame_view_rel(const struct frame *frame, struct view *view,
	int n);

/* Decorate the frame if its shown view wants it or it has tabs. Call it
 * after either changes. */
void frame_update_decorated(struct frame *frame);
void frame_set_focused(struct frame *frame, bool focused);
/* Show the theme's Attention look, for a window that wants attention. */
void frame_set_attention(struct frame *frame, bool attention);
void frame_set_scale(struct frame *frame, double scale);
/* Roll the frame up to its border, hiding the window, or down again. */
void frame_set_shaded(struct frame *frame, bool shaded);
/* Draw no decoration. The caller places the frame. */
void frame_set_fullscreen(struct frame *frame, bool fullscreen);

/* Place the view inside the frame and redraw if its size changed. Call it
 * after the view commits a new size. */
void frame_update(struct frame *frame);

/* What the frame does at x, y in layout coordinates. The rule: buttons,
 * resize zones and the titlebar always catch clicks; elsewhere, artwork
 * fainter than the theme's ClickThrough lets them through. */
struct frame_hit frame_hit_at(const struct frame *frame, double x, double y);

/* Show a button hovered and/or pressed. */
void frame_set_button_state(struct frame *frame, enum theme_button_kind kind,
	bool hover, bool pressed);

/* Show the buttons' toggled looks after the window's state changed. */
void frame_update_buttons(struct frame *frame);

/* The frame's top left corner, in layout coordinates. */
void frame_get_position(const struct frame *frame, int *x, int *y);
void frame_set_position(struct frame *frame, int x, int y);

#endif
