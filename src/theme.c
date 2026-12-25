// SPDX-License-Identifier: GPL-2.0-or-later
#define _POSIX_C_SOURCE 200809L
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "theme.h"

/* ---- The plain built-in theme ----------------------------------------- */

/* The built-in pictures are drawn at double size, like Reliquary's. */
#define BUILTIN_SCALE 2

static cairo_surface_t *new_canvas(int width, int height, cairo_t **cr) {
	cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32,
		width * BUILTIN_SCALE, height * BUILTIN_SCALE);
	*cr = cairo_create(s);
	cairo_scale(*cr, BUILTIN_SCALE, BUILTIN_SCALE);
	return s;
}

/* A plain frame: a titlebar band, thin sides and a dark outline. It is drawn
 * just big enough for its corners and cut with Slice = Border. */
static cairo_surface_t *draw_builtin_frame(const struct theme *t, bool focused) {
	const struct theme_box *b = &t->border;
	int w = b->left + 8 + b->right, h = b->top + 8 + b->bottom;
	cairo_t *cr;
	cairo_surface_t *s = new_canvas(w, h, &cr);
	if (focused) {
		cairo_set_source_rgb(cr, 0.23, 0.29, 0.39);
	} else {
		cairo_set_source_rgb(cr, 0.19, 0.20, 0.22);
	}
	cairo_paint(cr);
	cairo_set_source_rgba(cr, 1, 1, 1, focused ? 0.10 : 0.04);
	cairo_rectangle(cr, 1, 1, w - 2, b->top / 2.0);
	cairo_fill(cr);
	cairo_set_line_width(cr, 1);
	cairo_set_source_rgb(cr, 0.05, 0.05, 0.06);
	cairo_rectangle(cr, 0.5, 0.5, w - 1, h - 1);
	cairo_rectangle(cr, b->left - 0.5, b->top - 0.5, 9, 9);
	cairo_stroke(cr);
	cairo_destroy(cr);
	return s;
}

/* A plain close button: an X, on red when the pointer is over it. */
static cairo_surface_t *theme_draw_plain_button(int width, int height,
		enum theme_button_state state) {
	cairo_t *cr;
	cairo_surface_t *s = new_canvas(width, height, &cr);
	double grey = state == THEME_BUTTON_UNFOCUSED ? 0.5 : 0.85;
	if (state == THEME_BUTTON_HOVER || state == THEME_BUTTON_PRESSED) {
		double k = state == THEME_BUTTON_PRESSED ? 0.6 : 1.0;
		cairo_set_source_rgb(cr, 0.75 * k, 0.22 * k, 0.17 * k);
		cairo_arc(cr, width / 2.0, height / 2.0, fmin(width, height) / 2.0,
			0, 2 * 3.14159265358979);
		cairo_fill(cr);
		grey = 1;
	}
	cairo_set_source_rgb(cr, grey, grey, grey);
	cairo_set_line_width(cr, 1.6);
	cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
	double m = fmin(width, height) * 0.3;
	cairo_move_to(cr, m, m);
	cairo_line_to(cr, width - m, height - m);
	cairo_move_to(cr, width - m, m);
	cairo_line_to(cr, m, height - m);
	cairo_stroke(cr);
	cairo_destroy(cr);
	return s;
}

static void set_builtin_layout(struct theme *t) {
	t->image_scale = BUILTIN_SCALE;
	t->border = (struct theme_box){4, 26, 4, 4};
	t->min_width = 100;
	t->min_height = 40;
	t->click_through = 0;
	t->titlebar.left = 4;
	t->titlebar.right = 4;
	t->titlebar.top = 4;
	t->titlebar.height = 22;
	t->titlebar.fit_title = false;
	t->title.left = 10;
	t->title.right = 30;
	t->title.middle = 15;
	t->title.align = THEME_ALIGN_LEFT;
	t->title.focused = (struct theme_colour){0.93, 0.93, 0.93, 1};
	t->title.unfocused = (struct theme_colour){0.60, 0.60, 0.60, 1};
	t->close.shown = true;
	t->close.from_right = true;
	t->close.x = 7;
	t->close.y = 7;
	t->close.width = 16;
	t->close.height = 16;
	t->resize.sides = (struct theme_box){0, 0, 0, 0};
	t->resize.outside = (struct theme_box){0, 0, 0, 0};
	t->resize.inside = (struct theme_box){4, 4, 4, 4};
	t->resize.corner = 16;
}

static void clear_picture(struct theme_picture *p) {
	if (p->unfocused && p->unfocused != p->focused) {
		cairo_surface_destroy(p->unfocused);
	}
	if (p->focused) {
		cairo_surface_destroy(p->focused);
	}
	p->focused = p->unfocused = NULL;
}

static void clear_button(struct theme_button *b) {
	for (int i = 0; i < THEME_BUTTON_STATES; i++) {
		if (b->image[i]) {
			cairo_surface_destroy(b->image[i]);
			b->image[i] = NULL;
		}
	}
}

/* Use the plain built-in frame, with the built-in layout to match. */
static void use_builtin_frame(struct theme *t) {
	clear_picture(&t->frame);
	clear_picture(&t->titlebar.picture);
	clear_button(&t->close);
	set_builtin_layout(t);
	t->frame.focused = draw_builtin_frame(t, true);
	t->frame.unfocused = draw_builtin_frame(t, false);
	t->frame.slice = t->border;
	for (int i = 0; i < THEME_BUTTON_STATES; i++) {
		t->close.image[i] = theme_draw_plain_button(t->close.width,
			t->close.height, i);
	}
}

struct theme *theme_builtin(void) {
	struct theme *t = calloc(1, sizeof(*t));
	t->name = strdup("built-in");
	t->title.font = strdup("Sans Bold 10");
	use_builtin_frame(t);
	return t;
}

void theme_destroy(struct theme *t) {
	if (!t) {
		return;
	}
	clear_picture(&t->frame);
	clear_picture(&t->titlebar.picture);
	clear_button(&t->close);
	free(t->name);
	free(t->title.font);
	free(t);
}
