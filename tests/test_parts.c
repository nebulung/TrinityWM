// SPDX-License-Identifier: GPL-2.0-or-later
/* Tests for parts: nine-slice through parts must draw exactly what the old
 * nine-slice code drew, and tiling must repeat. Argument: the Reliquary
 * folder. */
#include "../src/parts.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { \
		fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
		failures++; \
	} \
} while (0)

/* The nine-slice code from before parts, kept as the reference. */
static void ref_piece(cairo_t *cr, cairo_surface_t *image,
		double sx, double sy, double sw, double sh,
		double dx, double dy, double dw, double dh) {
	if (sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0) {
		return;
	}
	/* Drawing from a sub-surface with EXTEND_PAD keeps the stretched pixels
	 * from bleeding in from the neighbouring piece. */
	cairo_surface_t *piece = cairo_surface_create_for_rectangle(image,
		sx, sy, sw, sh);
	cairo_save(cr);
	cairo_rectangle(cr, dx, dy, dw, dh);
	cairo_clip(cr);
	cairo_translate(cr, dx, dy);
	cairo_scale(cr, dw / sw, dh / sh);
	cairo_set_source_surface(cr, piece, 0, 0);
	cairo_pattern_set_extend(cairo_get_source(cr), CAIRO_EXTEND_PAD);
	cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_GOOD);
	cairo_paint(cr);
	cairo_restore(cr);
	cairo_surface_destroy(piece);
}

static void ref_nine_slice(cairo_t *cr, cairo_surface_t *image, double scale,
		struct theme_box slice, double x, double y, double w, double h) {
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
	for (int row = 0; row < 3; row++) {
		for (int col = 0; col < 3; col++) {
			ref_piece(cr, image, sxs[col], sys[row], sws[col], shs[row],
				dxs[col], dys[row], dws[col], dhs[row]);
		}
	}
}

static cairo_surface_t *blank(int w, int h) {
	return cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
}

static int same_pixels(cairo_surface_t *a, cairo_surface_t *b) {
	cairo_surface_flush(a);
	cairo_surface_flush(b);
	int h = cairo_image_surface_get_height(a);
	int stride = cairo_image_surface_get_stride(a);
	return memcmp(cairo_image_surface_get_data(a),
		cairo_image_surface_get_data(b), (size_t)h * stride) == 0;
}

/* Draw picture both ways at several sizes and output scales. */
static void compare(cairo_surface_t *image, double image_scale,
		struct theme_box slice) {
	static const int sizes[][2] = {{300, 200}, {641, 97}, {10, 5}, {1, 1}};
	static const double scales[] = {1, 1.5, 2};
	for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
		for (size_t j = 0; j < sizeof(scales) / sizeof(scales[0]); j++) {
			int w = sizes[i][0], h = sizes[i][1];
			double s = scales[j];
			cairo_surface_t *a = blank(w * s + 1, h * s + 1);
			cairo_surface_t *b = blank(w * s + 1, h * s + 1);
			cairo_t *cr = cairo_create(a);
			cairo_scale(cr, s, s);
			ref_nine_slice(cr, image, image_scale, slice, 0, 0, w, h);
			cairo_destroy(cr);
			cr = cairo_create(b);
			cairo_scale(cr, s, s);
			struct part parts[9];
			size_t n = parts_nine_slice(parts, image, image_scale, slice, NULL,
				0, 0, w, h);
			parts_draw(cr, parts, n, image_scale);
			cairo_destroy(cr);
			CHECK(n == 9);
			CHECK(same_pixels(a, b));
			cairo_surface_destroy(a);
			cairo_surface_destroy(b);
		}
	}
}

static void test_reliquary(const char *dir) {
	struct theme *t = theme_load_dir(dir, NULL, NULL);
	CHECK(t);
	compare(t->frame.focused, t->image_scale, t->frame.slice);
	compare(t->frame.unfocused, t->image_scale, t->frame.slice);
	if (t->titlebar.picture.focused) {
		compare(t->titlebar.picture.focused, t->image_scale,
			t->titlebar.picture.slice);
	}
	theme_destroy(t);
}

/* A 2x1 picture, red then blue, tiled across 6 pixels: red blue red... */
static void test_tile(void) {
	cairo_surface_t *img = blank(2, 1);
	cairo_surface_flush(img);
	unsigned int *px = (unsigned int *)cairo_image_surface_get_data(img);
	px[0] = 0xffff0000;
	px[1] = 0xff0000ff;
	cairo_surface_mark_dirty(img);
	cairo_surface_t *out = blank(6, 1);
	cairo_t *cr = cairo_create(out);
	struct part p = {img, 0, 0, 2, 1, 0, 0, 6, 1, PART_TILE};
	parts_draw(cr, &p, 1, 1);
	cairo_destroy(cr);
	cairo_surface_flush(out);
	unsigned int *o = (unsigned int *)cairo_image_surface_get_data(out);
	for (int x = 0; x < 6; x++) {
		CHECK(o[x] == (x % 2 ? 0xff0000ffu : 0xffff0000u));
	}
	cairo_surface_destroy(out);
	cairo_surface_destroy(img);
}

/* Fill picks which of the nine parts tile: only the four strips. */
static void test_nine_slice_fill(void) {
	cairo_surface_t *img = blank(30, 30);
	struct theme_box slice = {10, 10, 10, 10};
	const enum theme_fill fill[4] = {THEME_FILL_TILE, THEME_FILL_STRETCH,
		THEME_FILL_STRETCH, THEME_FILL_TILE};
	struct part parts[9];
	parts_nine_slice(parts, img, 1, slice, fill, 0, 0, 100, 100);
	/* Row-major: 3 = left strip, 1 = top, 5 = right, 7 = bottom. */
	for (int i = 0; i < 9; i++) {
		bool tile = i == 3 || i == 7;
		CHECK(parts[i].fill == (tile ? PART_TILE : PART_STRETCH));
	}
	parts_nine_slice(parts, img, 1, slice, NULL, 0, 0, 100, 100);
	for (int i = 0; i < 9; i++) {
		CHECK(parts[i].fill == PART_STRETCH);
	}
	cairo_surface_destroy(img);
}

int main(int argc, char **argv) {
	if (argc < 2) {
		fprintf(stderr, "usage: %s RELIQUARY_DIR\n", argv[0]);
		return 2;
	}
	test_reliquary(argv[1]);
	test_tile();
	test_nine_slice_fill();
	if (failures) {
		fprintf(stderr, "%d failure(s)\n", failures);
		return 1;
	}
	printf("parts: all passed\n");
	return 0;
}
