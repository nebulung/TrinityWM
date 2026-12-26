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
	/* The size the app was last asked to be, while it hasn't drawn it
	 * yet; otherwise its size now. */
	void (*get_target_size)(struct view *view, int *width, int *height);
	const char *(*get_title)(struct view *view);
	const char *(*get_app_id)(struct view *view);
	void (*set_size)(struct view *view, int width, int height);
	void (*set_activated)(struct view *view, bool activated);
	/* Tell the app it is maximised one or both ways, or fullscreen, so it
	 * can draw itself to suit. */
	void (*set_maximized)(struct view *view, bool horizontal, bool vertical);
	void (*set_fullscreen)(struct view *view, bool fullscreen);
	void (*close)(struct view *view);
};

struct view {
	const struct view_impl *impl;
	struct trinitywm_server *server;
	unsigned int id;                   /* for trinitywm-ctl; never reused */
	struct wl_list link;               /* server->views, front first */
	int cycle_order;                   /* its place in the focus order when
	                                    * NextWindow started, from 0 */
	struct frame *frame;               /* holds this view */
	struct wl_list tab_link;           /* frame->views, in tab order */
	struct wlr_scene_tree *content;    /* the app's own surfaces */
	bool mapped;
	bool decorated;                    /* the app wants TrinityWM's frame */
	bool marked;                       /* for AttachMarked */
	int rule_decor;                    /* -1, or a rule's Decor: 0 or 1 */
	char *group;                       /* a rule's Group, or NULL */
	unsigned rule_variants;            /* theme variants its rules turn on,
	                                    * as 1 << enum theme_variant */
	unsigned rule_deny;                /* RULE_DENY_*: app requests refused */
	unsigned rule_allowed;             /* RULE_ACT_*: actions allowed */
	float opacity_focused, opacity_unfocused; /* a rule's Opacity, 0-1 */
	char *shown_title;                 /* its title as a Title rule
	                                    * rewrote it, or NULL */
};

/* The title to show for a window. */
static inline const char *view_title(struct view *view) {
	const char *t = view->shown_title ? view->shown_title :
		view->impl->get_title(view);
	return t ? t : "";
}

#endif
