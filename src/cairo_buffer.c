// SPDX-License-Identifier: GPL-2.0-or-later
#include <stdlib.h>
#include <drm_fourcc.h>
#include <wlr/interfaces/wlr_buffer.h>
#include "cairo_buffer.h"

/* The scene graph displays wlr_buffers. This one hands wlroots the pixels of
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
struct wlr_buffer *buffer_from_cairo(cairo_surface_t *surface) {
	struct cairo_buffer *buffer = calloc(1, sizeof(*buffer));
	cairo_surface_flush(surface);
	buffer->surface = cairo_surface_reference(surface);
	wlr_buffer_init(&buffer->base, &cairo_buffer_impl,
		cairo_image_surface_get_width(surface),
		cairo_image_surface_get_height(surface));
	return &buffer->base;
}
