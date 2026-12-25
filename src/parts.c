// SPDX-License-Identifier: GPL-2.0-or-later
#include "parts.h"

#include <stdbool.h>

static void draw_stretched(cairo_t *cr, const struct part *p) {
	/* Drawing from a sub-surface with EXTEND_PAD keeps the stretched pixels
	 * from bleeding in from the neighbouring piece. */
	cairo_surface_t *piece = cairo_surface_create_for_rectangle(p->image,
		p->sx, p->sy, p->sw, p->sh);
	cairo_save(cr);
	cairo_rectangle(cr, p->dx, p->dy, p->dw, p->dh);
	cairo_clip(cr);
	cairo_translate(cr, p->dx, p->dy);
	cairo_scale(cr, p->dw / p->sw, p->dh / p->sh);
	cairo_set_source_surface(cr, piece, 0, 0);
	cairo_pattern_set_extend(cairo_get_source(cr), CAIRO_EXTEND_PAD);
	cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_GOOD);
	cairo_paint(cr);
	cairo_restore(cr);
	cairo_surface_destroy(piece);
}

static void draw_tiled(cairo_t *cr, const struct part *p, double scale) {
	/* Tiles start at the destination's top left and repeat at the source's
	 * logical size. */
	cairo_surface_t *piece = cairo_surface_create_for_rectangle(p->image,
		p->sx, p->sy, p->sw, p->sh);
	cairo_save(cr);
	cairo_rectangle(cr, p->dx, p->dy, p->dw, p->dh);
	cairo_clip(cr);
	cairo_translate(cr, p->dx, p->dy);
	cairo_scale(cr, 1 / scale, 1 / scale);
	cairo_set_source_surface(cr, piece, 0, 0);
	cairo_pattern_set_extend(cairo_get_source(cr), CAIRO_EXTEND_REPEAT);
	cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_GOOD);
	cairo_paint(cr);
	cairo_restore(cr);
	cairo_surface_destroy(piece);
}

void parts_draw(cairo_t *cr, const struct part *parts, size_t count,
		double scale) {
	for (size_t i = 0; i < count; i++) {
		const struct part *p = &parts[i];
		if (!p->image || p->sw <= 0 || p->sh <= 0 || p->dw <= 0 ||
				p->dh <= 0) {
			continue;
		}
		if (p->fill == PART_TILE && scale > 0) {
			draw_tiled(cr, p, scale);
		} else {
			draw_stretched(cr, p);
		}
	}
}

size_t parts_nine_slice(struct part out[9], cairo_surface_t *image,
		double scale, struct theme_box slice, const enum theme_fill fill[4],
		double x, double y, double w, double h) {
	double iw = cairo_image_surface_get_width(image);
	double ih = cairo_image_surface_get_height(image);
	/* Logical sizes of the left/right and top/bottom pieces. If the area is
	 * smaller than the corners, shrink them evenly rather than overlap. */
	double l = slice.left, r = slice.right, t = slice.top, b = slice.bottom;
	if (l + r > w && l + r > 0) {
		double k = w / (l + r);
		l *= k;
		r *= k;
	}
	if (t + b > h && t + b > 0) {
		double k = h / (t + b);
		t *= k;
		b *= k;
	}
	double sxs[3] = {0, slice.left * scale, iw - slice.right * scale};
	double sws[3] = {slice.left * scale, iw - (slice.left + slice.right) * scale,
		slice.right * scale};
	double sys[3] = {0, slice.top * scale, ih - slice.bottom * scale};
	double shs[3] = {slice.top * scale, ih - (slice.top + slice.bottom) * scale,
		slice.bottom * scale};
	double dxs[3] = {x, x + l, x + w - r};
	double dws[3] = {l, w - l - r, r};
	double dys[3] = {y, y + t, y + h - b};
	double dhs[3] = {t, h - t - b, b};
	/* Which fill[] entry each strip uses; -1 for corners and centre. */
	static const int strip[3][3] = {{-1, 1, -1}, {0, -1, 2}, {-1, 3, -1}};
	size_t n = 0;
	for (int row = 0; row < 3; row++) {
		for (int col = 0; col < 3; col++) {
			int k = strip[row][col];
			bool tile = fill && k >= 0 && fill[k] == THEME_FILL_TILE;
			out[n++] = (struct part){
				.image = image,
				.sx = sxs[col], .sy = sys[row], .sw = sws[col], .sh = shs[row],
				.dx = dxs[col], .dy = dys[row], .dw = dws[col], .dh = dhs[row],
				.fill = tile ? PART_TILE : PART_STRETCH,
			};
		}
	}
	return n;
}
