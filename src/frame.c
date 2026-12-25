// SPDX-License-Identifier: GPL-2.0-or-later
#define _POSIX_C_SOURCE 200809L
#include <math.h>
#include <stdlib.h>
#include <drm_fourcc.h>
#include <wlr/interfaces/wlr_buffer.h>
#include <wlr/types/wlr_scene.h>
#include "frame.h"

/* ---- A wlroots buffer that shows a Cairo picture -----------------------
 *
 * The scene graph displays wlr_buffers. This one hands wlroots the pixels of
 * a Cairo image surface directly, without copying. Cairo's ARGB32 is the same
 * layout as DRM's ARGB8888, premultiplied alpha included. */

struct cairo_buffer {
	struct wlr_buffer base;
	cairo_surface_t *surface;
};

static void cairo_buffer_destroy(struct wlr_buffer *wlr_buffer) {
	struct cairo_buffer *buffer = wl_container_of(wlr_buffer, buffer, base);
	cairo_surface_destroy(buffer->surface);
	free(buffer);
}

static bool cairo_buffer_begin_access(struct wlr_buffer *wlr_buffer,
		uint32_t flags, void **data, uint32_t *format, size_t *stride) {
	struct cairo_buffer *buffer = wl_container_of(wlr_buffer, buffer, base);
	if (flags & WLR_BUFFER_DATA_PTR_ACCESS_WRITE) {
		return false;
	}
	*data = cairo_image_surface_get_data(buffer->surface);
	*format = DRM_FORMAT_ARGB8888;
	*stride = cairo_image_surface_get_stride(buffer->surface);
	return true;
}

static void cairo_buffer_end_access(struct wlr_buffer *wlr_buffer) {
}

static const struct wlr_buffer_impl cairo_buffer_impl = {
	.destroy = cairo_buffer_destroy,
	.begin_data_ptr_access = cairo_buffer_begin_access,
	.end_data_ptr_access = cairo_buffer_end_access,
};

/* Wrap surface, taking a reference. Release with wlr_buffer_drop. */
static struct wlr_buffer *buffer_from_cairo(cairo_surface_t *surface) {
	struct cairo_buffer *buffer = calloc(1, sizeof(*buffer));
	cairo_surface_flush(surface);
	buffer->surface = cairo_surface_reference(surface);
	wlr_buffer_init(&buffer->base, &cairo_buffer_impl,
		cairo_image_surface_get_width(surface),
		cairo_image_surface_get_height(surface));
	return &buffer->base;
}

/* ---- Nine-slice drawing -------------------------------------------------
 *
 * The picture is cut into nine pieces at slice (logical pixels, so times
 * scale in the picture's own pixels). Corners are drawn at their own size;
 * the four edges stretch one way and the middle both ways. */

static void draw_piece(cairo_t *cr, cairo_surface_t *image,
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

static void draw_nine_slice(cairo_t *cr, cairo_surface_t *image, double scale,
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
			draw_piece(cr, image, sxs[col], sys[row], sws[col], shs[row],
				dxs[col], dys[row], dws[col], dhs[row]);
		}
	}
}

/* ---- The frame ----------------------------------------------------------- */

struct theme_box frame_border(const struct frame *frame) {
	if (!frame->decorated) {
		return (struct theme_box){0, 0, 0, 0};
	}
	return frame->theme->border;
}

/* The whole frame's size for the view's current size. */
static void outer_size(struct frame *frame, int *width, int *height) {
	struct wlr_box geo;
	frame->view->impl->get_geometry(frame->view, &geo);
	struct theme_box b = frame_border(frame);
	*width = geo.width + b.left + b.right;
	*height = geo.height + b.top + b.bottom;
}

/* The Close button's box inside a frame of this width. */
static struct wlr_box close_box(const struct frame *frame, int width) {
	const struct theme_button *b = &frame->theme->close;
	int x = b->from_right ? width - b->x - b->width : b->x;
	return (struct wlr_box){x, b->y, b->width, b->height};
}

/* Show the Close picture for the button's state. */
static void update_close(struct frame *frame) {
	if (!frame->close) {
		return;
	}
	enum theme_button_state state = THEME_BUTTON_NORMAL;
	if (frame->close_pressed) {
		state = THEME_BUTTON_PRESSED;
	} else if (frame->close_hover) {
		state = THEME_BUTTON_HOVER;
	} else if (!frame->focused) {
		state = THEME_BUTTON_UNFOCUSED;
	}
	wlr_scene_buffer_set_buffer(frame->close, frame->close_states[state]);
	wlr_scene_buffer_set_dest_size(frame->close, frame->theme->close.width,
		frame->theme->close.height);
}

static void set_drawn_parts_enabled(struct frame *frame, bool enabled) {
	wlr_scene_node_set_enabled(&frame->image->node, enabled);
	if (frame->close) {
		wlr_scene_node_set_enabled(&frame->close->node, enabled);
	}
}

static void redraw(struct frame *frame) {
	int width, height;
	outer_size(frame, &width, &height);
	if (!frame->decorated || width <= 0 || height <= 0) {
		set_drawn_parts_enabled(frame, false);
		return;
	}
	update_close(frame);
	if (frame->close) {
		struct wlr_box box = close_box(frame, width);
		wlr_scene_node_set_position(&frame->close->node, box.x, box.y);
	}
	if (frame->drawn && width == frame->drawn_width &&
			height == frame->drawn_height &&
			frame->focused == frame->drawn_focused) {
		set_drawn_parts_enabled(frame, true);
		return;
	}

	const struct theme *theme = frame->theme;
	double s = frame->scale;
	cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32,
		ceil(width * s), ceil(height * s));
	cairo_t *cr = cairo_create(surface);
	cairo_scale(cr, s, s);

	const struct theme_picture *pic = &theme->frame;
	draw_nine_slice(cr, frame->focused ? pic->focused : pic->unfocused,
		theme->image_scale, pic->slice, 0, 0, width, height);

	/* Optional titlebar pictures, laid over the frame. */
	const struct theme_picture *tp = &theme->titlebar.picture;
	if (tp->focused) {
		int x = theme->titlebar.left;
		int w = width - theme->titlebar.left - theme->titlebar.right;
		draw_nine_slice(cr, frame->focused ? tp->focused : tp->unfocused,
			theme->image_scale, tp->slice, x, theme->titlebar.top, w,
			theme->titlebar.height);
	}
	cairo_destroy(cr);

	struct wlr_buffer *buffer = buffer_from_cairo(surface);
	wlr_scene_buffer_set_buffer(frame->image, buffer);
	wlr_scene_buffer_set_dest_size(frame->image, width, height);
	wlr_buffer_drop(buffer);
	set_drawn_parts_enabled(frame, true);

	if (frame->drawn) {
		cairo_surface_destroy(frame->drawn);
	}
	frame->drawn = surface;
	frame->drawn_width = width;
	frame->drawn_height = height;
	frame->drawn_focused = frame->focused;
}

struct frame *frame_create(struct wlr_scene_tree *parent, struct view *view,
		const struct theme *theme) {
	struct frame *frame = calloc(1, sizeof(*frame));
	frame->view = view;
	frame->theme = theme;
	frame->scale = 1;
	frame->tree = wlr_scene_tree_create(parent);
	frame->tree->node.data = frame;
	frame->image = wlr_scene_buffer_create(frame->tree, NULL);
	wlr_scene_node_set_enabled(&frame->image->node, false);
	if (theme->close.shown) {
		/* One buffer per state, sharing the theme's pictures. */
		for (int i = 0; i < THEME_BUTTON_STATES; i++) {
			frame->close_states[i] = buffer_from_cairo(theme->close.image[i]);
		}
		frame->close = wlr_scene_buffer_create(frame->tree, NULL);
		wlr_scene_node_set_enabled(&frame->close->node, false);
	}
	view->frame = frame;
	return frame;
}

void frame_destroy(struct frame *frame) {
	for (int i = 0; i < THEME_BUTTON_STATES; i++) {
		if (frame->close_states[i]) {
			wlr_buffer_drop(frame->close_states[i]);
		}
	}
	if (frame->drawn) {
		cairo_surface_destroy(frame->drawn);
	}
	wlr_scene_node_destroy(&frame->tree->node);
	free(frame);
}

void frame_update(struct frame *frame) {
	struct wlr_box geo;
	frame->view->impl->get_geometry(frame->view, &geo);
	struct theme_box b = frame_border(frame);
	if (frame->view->content) {
		wlr_scene_node_set_position(&frame->view->content->node,
			b.left - geo.x, b.top - geo.y);
	}
	redraw(frame);
}

void frame_set_decorated(struct frame *frame, bool decorated) {
	if (frame->decorated == decorated) {
		return;
	}
	/* Keep the window itself where it is; the frame grows around it. */
	struct theme_box old = frame_border(frame);
	frame->decorated = decorated;
	struct theme_box b = frame_border(frame);
	wlr_scene_node_set_position(&frame->tree->node,
		frame->tree->node.x + old.left - b.left,
		frame->tree->node.y + old.top - b.top);
	frame_update(frame);
}

void frame_set_focused(struct frame *frame, bool focused) {
	frame->focused = focused;
	redraw(frame);
}

void frame_set_scale(struct frame *frame, double scale) {
	if (scale <= 0 || scale == frame->scale) {
		return;
	}
	frame->scale = scale;
	frame->drawn_width = 0;  /* force a redraw */
	redraw(frame);
}

void frame_get_position(const struct frame *frame, int *x, int *y) {
	*x = frame->tree->node.x;
	*y = frame->tree->node.y;
}

void frame_set_position(struct frame *frame, int x, int y) {
	wlr_scene_node_set_position(&frame->tree->node, x, y);
}
