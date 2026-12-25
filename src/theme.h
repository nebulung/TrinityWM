// SPDX-License-Identifier: GPL-2.0-or-later
/* A theme: theme.conf and its pictures, loaded into one object.
 *
 * theme_load always returns a complete theme. Anything missing or broken is
 * reported through the warn callback and replaced: a missing frame picture
 * means the plain built-in frame, a missing button picture means a plain
 * drawn one. Nothing here knows about wlroots, so it can be tested alone.
 *
 * All sizes are logical pixels (pixels on a normal screen). Pictures are
 * Cairo image surfaces, ImageScale times bigger than they are drawn.
 */
#ifndef TRINITYWM_THEME_H
#define TRINITYWM_THEME_H

#include <stdbool.h>
#include <cairo.h>
#include "conf.h"

/* Four numbers: left top right bottom. */
struct theme_box {
	int left, top, right, bottom;
};

struct theme_colour {
	double r, g, b, a;
};

enum theme_align {
	THEME_ALIGN_LEFT,
	THEME_ALIGN_CENTER,
	THEME_ALIGN_RIGHT,
};

/* A button's pictures, in the order of a strip: focused normal, hover,
 * pressed, then the same unfocused; then all six again for the toggled
 * look (maximised, shaded, sticky, above). */
enum theme_button_state {
	THEME_BUTTON_NORMAL,
	THEME_BUTTON_HOVER,
	THEME_BUTTON_PRESSED,
	THEME_BUTTON_UNFOCUSED,
	THEME_BUTTON_UNFOCUSED_HOVER,
	THEME_BUTTON_UNFOCUSED_PRESSED,
	THEME_BUTTON_TOGGLED,
	THEME_BUTTON_STATES = 2 * THEME_BUTTON_TOGGLED,
};

/* The state for a button that is so. */
static inline enum theme_button_state theme_button_state(bool focused,
		bool hover, bool pressed, bool toggled) {
	return (toggled ? THEME_BUTTON_TOGGLED : 0) +
		(focused ? 0 : THEME_BUTTON_UNFOCUSED) +
		(pressed ? THEME_BUTTON_PRESSED : hover ? THEME_BUTTON_HOVER : 0);
}

enum theme_button_kind {
	THEME_BUTTON_CLOSE,
	THEME_BUTTON_MAXIMIZE,
	THEME_BUTTON_MINIMIZE,  /* iconify */
	THEME_BUTTON_SHADE,
	THEME_BUTTON_MENU,      /* the window menu */
	THEME_BUTTON_STICKY,    /* on every workspace */
	THEME_BUTTON_ABOVE,     /* always on top */
	THEME_BUTTON_KINDS,
};

/* The button's section name, such as "Maximize" for Buttons.Maximize. */
const char *theme_button_name(enum theme_button_kind kind);

/* How a strip between two corners fills its length. */
enum theme_fill {
	THEME_FILL_STRETCH,
	THEME_FILL_TILE,
};

/* A nine-slice picture: corners keep their shape, the strips stretch or
 * tile. */
struct theme_picture {
	/* unfocused and attention may equal focused */
	cairo_surface_t *focused, *unfocused, *attention;
	struct theme_box slice;
	enum theme_fill fill[4];  /* left top right bottom strips */
};

struct theme_button {
	bool shown;
	bool from_right;  /* x is measured from the frame's right edge */
	int x, y, width, height;
	cairo_surface_t *image[THEME_BUTTON_STATES]; /* never NULL when shown */
};

/* Kinds of window that a theme can draw differently, with a Variant
 * block. Order matters: when several apply, the first one the theme has
 * wins (see theme_pick). */
enum theme_variant {
	THEME_VARIANT_URGENT,
	THEME_VARIANT_SHADED,
	THEME_VARIANT_MAXIMIZED,
	THEME_VARIANT_BORDERLESS,
	THEME_VARIANT_DIALOG,
	THEME_VARIANTS
};

struct theme {
	char *name;
	/* The main theme with each Variant block laid over it, or NULL if the
	 * theme has no such block. Variants have no variants. */
	struct theme *variants[THEME_VARIANTS];
	double image_scale;

	struct theme_picture frame;   /* always present */
	struct theme_box border;      /* where the window sits inside the frame */
	int min_width, min_height;
	int click_through;            /* percent */

	struct {
		int left, right, top, height;
		bool fit_title;           /* Width = "Title" */
		struct theme_picture picture; /* optional: focused may be NULL */
	} titlebar;

	struct {
		int left, right, middle;
		enum theme_align align;
		char *font;
		struct theme_colour focused, unfocused, attention;
	} title;

	/* Each shown only if the theme has its block. */
	struct theme_button buttons[THEME_BUTTON_KINDS];

	struct {
		struct theme_box sides, outside, inside;
		int corner;
	} resize;

	/* Small boxes of text, such as the keys typed in a key chain. With a
	 * picture it is drawn nine-slice; without, as a plain box. */
	struct {
		cairo_surface_t *picture;   /* may be NULL */
		struct theme_box slice;
		enum theme_fill fill[4];
		struct theme_box padding;   /* room around the text */
		char *font;
		struct theme_colour text, background, border_colour;
		int border_width;
	} popup;
};

/* The plain built-in theme. */
struct theme *theme_builtin(void);

/* The theme in folder name, searched for in each of dirs (NULL-terminated)
 * in turn. Falls back to the built-in theme. */
struct theme *theme_load(const char *name, const char *const *dirs,
	conf_warn_fn warn, void *data);

/* The theme in this folder. */
struct theme *theme_load_dir(const char *dir, conf_warn_fn warn, void *data);

void theme_destroy(struct theme *theme);

/* The name a Variant block uses, such as "Dialog". */
const char *theme_variant_name(enum theme_variant variant);

/* The look for a window: the first variant in enum order whose bit
 * (1 << variant) is set in kinds and that the theme has, else the theme. */
const struct theme *theme_pick(const struct theme *theme, unsigned kinds);

/* The smallest width a resize zone can have, whatever the theme says. */
#define THEME_MIN_GRAB 4

#endif
