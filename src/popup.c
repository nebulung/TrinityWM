// SPDX-License-Identifier: GPL-2.0-or-later
#include <math.h>
#include <stdlib.h>
#include <pango/pangocairo.h>
#include <wlr/types/wlr_buffer.h>
#include <wlr/types/wlr_scene.h>
#include "cairo_buffer.h"
#include "parts.h"
#include "popup.h"

struct popup {
	struct wlr_scene_buffer *buffer;
};

static bool never_accepts_input(struct wlr_scene_buffer *buffer,
		double *sx, double *sy) {
	return false;
}

struct popup *popup_create(struct wlr_scene_tree *parent) {
	struct popup *popup = calloc(1, sizeof(*popup));
	popup->buffer = wlr_scene_buffer_create(parent, NULL);
	popup->buffer->point_accepts_input = never_accepts_input;
	wlr_scene_node_set_enabled(&popup->buffer->node, false);
	return popup;
}

void popup_destroy(struct popup *popup) {
	if (popup) {
		wlr_scene_node_destroy(&popup->buffer->node);
		free(popup);
	}
}

static void set_colour(cairo_t *cr, const struct theme_colour *c) {
	cairo_set_source_rgba(cr, c->r, c->g, c->b, c->a);
}

static PangoLayout *make_layout(cairo_t *cr, const struct theme *theme,
		const char *text) {
	PangoLayout *layout = pango_cairo_create_layout(cr);
	pango_cairo_context_set_resolution(pango_layout_get_context(layout), 96);
	PangoFontDescription *font =
		pango_font_description_from_string(theme->popup.font);
	pango_layout_set_font_description(layout, font);
	pango_font_description_free(font);
	pango_layout_set_text(layout, text, -1);
	return layout;
}

void popup_show(struct popup *popup, const struct theme *theme,
		const char *text, double scale, int x, int y) {
	/* Measure the text first, on a scratch surface. */
	cairo_surface_t *scratch =
		cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 1, 1);
	cairo_t *cr = cairo_create(scratch);
	PangoLayout *layout = make_layout(cr, theme, text);
	PangoRectangle logical;
	pango_layout_get_pixel_extents(layout, NULL, &logical);
	g_object_unref(layout);
	cairo_destroy(cr);
	cairo_surface_destroy(scratch);

	const struct theme_box *pad = &theme->popup.padding;
	int width = logical.width + pad->left + pad->right;
	int height = logical.height + pad->top + pad->bottom;
	cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32,
		ceil(width * scale), ceil(height * scale));
	cr = cairo_create(surface);
	cairo_scale(cr, scale, scale);
	if (theme->popup.picture) {
		struct part parts[9];
		size_t n = parts_nine_slice(parts, theme->popup.picture,
			theme->image_scale, theme->popup.slice, theme->popup.fill,
			0, 0, width, height);
		parts_draw(cr, parts, n, theme->image_scale);
	} else {
		double bw = theme->popup.border_width;
		set_colour(cr, &theme->popup.border_colour);
		cairo_paint(cr);
		set_colour(cr, &theme->popup.background);
		cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
		cairo_rectangle(cr, bw, bw, width - 2 * bw, height - 2 * bw);
		cairo_fill(cr);
		cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
	}
	layout = make_layout(cr, theme, text);
	set_colour(cr, &theme->popup.text);
	cairo_move_to(cr, pad->left - logical.x, pad->top - logical.y);
	pango_cairo_show_layout(cr, layout);
	g_object_unref(layout);
	cairo_destroy(cr);

	struct wlr_buffer *buffer = buffer_from_cairo(surface);
	cairo_surface_destroy(surface);
	wlr_scene_buffer_set_buffer(popup->buffer, buffer);
	wlr_scene_buffer_set_dest_size(popup->buffer, width, height);
	wlr_buffer_drop(buffer);
	wlr_scene_node_set_position(&popup->buffer->node, x, y);
	wlr_scene_node_set_enabled(&popup->buffer->node, true);
}

void popup_hide(struct popup *popup) {
	wlr_scene_node_set_enabled(&popup->buffer->node, false);
}
