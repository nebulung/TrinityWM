// SPDX-License-Identifier: GPL-2.0-or-later
/* A view is one application window, whatever protocol it speaks.
 *
 * Window management and frames only use these functions, never xdg-shell
 * directly, so XWayland windows can be added later as a second set of them.
 */
#ifndef TRINITYWM_VIEW_H
#define TRINITYWM_VIEW_H

#include <stdbool.h>
#include <wayland-server-core.h>
#include <wlr/util/box.h>

struct view;
struct frame;
struct wlr_surface;
struct wlr_scene_tree;

struct view_impl {
	/* The surface that gets keyboard focus. */
	struct wlr_surface *(*surface)(struct view *view);
	/* The window itself inside its surface: apps may draw a shadow around
	 * it, which this leaves out. */
	void (*get_geometry)(struct view *view, struct wlr_box *box);
	/* 0 means no limit. */
	void (*get_size_limits)(struct view *view, int *min_width,
		int *min_height, int *max_width, int *max_height);
	const char *(*get_title)(struct view *view);
	const char *(*get_app_id)(struct view *view);
	void (*set_size)(struct view *view, int width, int height);
	void (*set_activated)(struct view *view, bool activated);
	void (*close)(struct view *view);
};

struct view {
	const struct view_impl *impl;
	struct trinitywm_server *server;
	unsigned int id;                   /* for trinitywm-ctl; never reused */
	struct wl_list link;               /* server->views, front first */
	struct frame *frame;               /* holds this view */
	struct wlr_scene_tree *content;    /* the app's own surfaces */
	bool mapped;
};

#endif
