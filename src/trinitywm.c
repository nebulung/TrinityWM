// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * TrinityWM: a minimal compositor, adapted from tinywl (wlroots 0.17.1).
 *
 * TrinityWM is free software under the GNU General Public License, version 2
 * or (at your option) any later version. See LICENSE.
 *
 * tinywl's notice, which applies to the code taken from it:
 *
 * Copyright (c) 2017, 2018 Drew DeVault
 * Copyright (c) 2014 Jari Vetoniemi
 * Copyright (c) 2023 The wlroots contributors
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy of
 * this software and associated documentation files (the "Software"), to deal in
 * the Software without restriction, including without limitation the rights to
 * use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
 * of the Software, and to permit persons to whom the Software is furnished to do
 * so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <getopt.h>
#include <signal.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <linux/input-event-codes.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>
#include <wayland-server-core.h>
#include <wlr/backend.h>
#include <wlr/backend/session.h>
#include <wlr/interfaces/wlr_keyboard.h>
#include <wlr/render/allocator.h>
#include <wlr/render/wlr_renderer.h>
#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_data_device.h>
#include <wlr/types/wlr_input_device.h>
#include <wlr/types/wlr_keyboard.h>
#include <wlr/types/wlr_keyboard_shortcuts_inhibit_v1.h>
#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_output_layout.h>
#include <wlr/types/wlr_pointer.h>
#include <wlr/types/wlr_primary_selection.h>
#include <wlr/types/wlr_primary_selection_v1.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/types/wlr_server_decoration.h>
#include <wlr/types/wlr_subcompositor.h>
#include <wlr/types/wlr_xcursor_manager.h>
#include <wlr/types/wlr_xdg_activation_v1.h>
#include <wlr/types/wlr_xdg_decoration_v1.h>
#include <wlr/types/wlr_xdg_shell.h>
#include <wlr/util/log.h>
#include <wlr/xcursor.h>
#include <xkbcommon/xkbcommon.h>
#include "conf.h"
#include "ctl.h"
#include "frame.h"
#include "popup.h"
#include "settings.h"
#include "theme.h"
#include "view.h"

_Static_assert(SETTINGS_MOD_SHIFT == WLR_MODIFIER_SHIFT &&
	SETTINGS_MOD_CTRL == WLR_MODIFIER_CTRL &&
	SETTINGS_MOD_ALT == WLR_MODIFIER_ALT &&
	SETTINGS_MOD_SUPER == WLR_MODIFIER_LOGO,
	"settings.h modifier values must match wlroots");

/* For brevity's sake, struct members are annotated where they are used. */
enum trinitywm_cursor_mode {
	TINYWL_CURSOR_PASSTHROUGH,
	TINYWL_CURSOR_MOVE,
	TINYWL_CURSOR_RESIZE,
	TINYWL_CURSOR_GROUP,  /* GroupingDrag: a tab is being dragged */
};

struct trinitywm_server {
	struct wl_display *wl_display;
	const char *config_path; /* -c, or NULL for the usual place */
	bool nested; /* in another desktop's window: Mod is NestedModifier */
	bool reconfigure_pending;
	unsigned int last_view_id;
	struct ctl *ctl;
	struct wlr_backend *backend;
	struct wlr_session *session; /* NULL when nested or headless */
	struct wlr_renderer *renderer;
	struct wlr_allocator *allocator;
	struct wlr_scene *scene;
	struct wlr_scene_output_layout *scene_layout;
	struct wlr_scene_tree *view_tree;    /* windows, in layers: */
	struct wlr_scene_tree *layers[FRAME_LAYERS];
	struct wlr_scene_tree *overlay_tree; /* popups, above every window */
	struct wlr_scene_tree *drag_tree;    /* the drag icon, on top of all */
	/* Apps such as VMs and remote desktops may ask for every key. */
	struct wlr_keyboard_shortcuts_inhibit_manager_v1 *inhibit_mgr;
	struct wl_listener new_inhibitor;

	struct wlr_xdg_shell *xdg_shell;
	struct wl_listener new_xdg_surface;
	struct wl_list views; /* mapped views, front (focused) first */
	struct wl_list frames; /* every frame, also those of hidden windows */

	/* Decorations: xdg-decoration, and KDE's older protocol that some GTK3
	 * and Qt apps use instead. */
	struct wlr_xdg_decoration_manager_v1 *xdg_decoration_mgr;
	struct wl_listener new_xdg_decoration;
	struct wlr_server_decoration_manager *kde_decoration_mgr;
	struct wl_listener new_kde_decoration;

	/* xdg-activation: apps asking to be focused, e.g. a link opening in a
	 * browser that is already running. */
	struct wlr_xdg_activation_v1 *xdg_activation;
	struct wl_listener request_activate;

	struct theme *theme;

	struct wlr_cursor *cursor;
	struct wlr_xcursor_manager *cursor_mgr;
	struct wl_listener cursor_motion;
	struct wl_listener cursor_motion_absolute;
	struct wl_listener cursor_button;
	struct wl_listener cursor_axis;
	struct wl_listener cursor_frame;

	struct wlr_seat *seat;
	struct wl_listener new_input;
	struct wl_listener request_cursor;
	struct wl_listener request_set_selection;
	struct wl_listener request_set_primary;
	struct wl_listener request_start_drag;
	struct wl_listener start_drag;
	struct wl_listener drag_destroy;
	struct wl_listener pointer_grab_end;
	/* A menu closed, and the window under the pointer may not know yet that
	 * it has the pointer. */
	bool pointer_stale;
	struct wl_event_source *pointer_idle;
	struct wl_list keyboards;
	enum trinitywm_cursor_mode cursor_mode;
	struct view *grabbed_view;
	struct frame *tagged;   /* the frame new windows join, or NULL */
	double grab_x, grab_y;
	struct wlr_box grab_geobox;
	uint32_t resize_edges;
	/* The ways a resized window was maximised, on the sides dragged. */
	unsigned grab_max;
	/* A move or resize driven by the arrow keys, not the pointer. */
	bool grab_keys;
	/* The grabbed frame as it was, for Esc to put back. */
	struct {
		int x, y, width, height;
		unsigned maximized;
		struct wlr_box restore;
	} grab_orig;
	/* Holding an arrow during a keyboard grab repeats it. */
	struct wl_event_source *repeat_timer;
	struct trinitywm_keyboard *repeat_keyboard;
	uint32_t repeat_keycode;
	/* The button of a Mod+drag grab, which the client never saw pressed;
	 * 0 for a move or resize the client asked for. */
	uint32_t grab_button;
	/* The frame button the pointer is over, and the one pressed and not
	 * yet released. frame is NULL for none. */
	struct button_ref {
		struct frame *frame;
		enum theme_button_kind kind;
	} button_hover, button_pressed;

	struct settings settings;

	/* Key chains: the chain being typed (an index into settings.keys, or
	 * -1), and the keys whose press was used, so the app doesn't see their
	 * release either. */
	int chain;
	struct wl_event_source *chain_timer;
	struct wl_event_source *chain_popup_timer;
	struct popup *chain_popup;
	bool chain_popup_shown;
	uint32_t used_keys[16];
	size_t nused_keys;

	/* The mouse button held down, for Click, DoubleClick, Drag and Release
	 * bindings. swallowed: the app never saw the press. */
	struct {
		bool active, dragged, swallowed;
		uint32_t button, mods;
		enum mouse_context context;
		struct view *view;
		double x, y;
	} press;
	struct last_click {
		uint32_t button, time;
		enum mouse_context context;
		struct view *view;
	} last_click;
	/* What the pointer is over, for Enter and Leave: a window, or the
	 * desktop when NULL. Unknown until the pointer first moves. */
	bool hover_known;
	struct view *hover_view;
	/* A window's Enter actions, waiting FocusDelay ms; NULL: none. */
	struct view *enter_pending;
	struct wl_event_source *enter_timer;
	int scroll_acc; /* wheel steps in 120ths, for Up and Down */

	/* NextWindow and PreviousWindow, until the modifiers held at the
	 * first press are let go. stepping: focus_view is called by them. */
	struct {
		bool active, stepping;
		uint32_t mods;
	} cycle;

	struct wlr_output_layout *output_layout;
	struct wl_listener layout_change;
	struct wl_list outputs;
	struct wl_listener new_output;
};

struct trinitywm_output {
	struct wl_list link;
	struct trinitywm_server *server;
	struct wlr_output *wlr_output;
	struct wl_listener frame;
	struct wl_listener request_state;
	struct wl_listener destroy;
};

/* An xdg-shell window: the view functions below, and its listeners. */
struct xdg_view {
	struct view view;
	struct wlr_xdg_toplevel *xdg_toplevel;
	struct wl_listener map;
	struct wl_listener unmap;
	struct wl_listener commit;
	struct wl_listener destroy;
	struct wl_listener request_move;
	struct wl_listener request_resize;
	struct wl_listener request_maximize;
	struct wl_listener request_fullscreen;
	struct wl_listener request_minimize;
	struct wl_listener set_title;

	/* What the app asked for through xdg-decoration, if anything. */
	struct wlr_xdg_toplevel_decoration_v1 *decoration;
	struct wl_listener decoration_request_mode;
	struct wl_listener decoration_destroy;
	/* Its KDE server-decoration object, if it made one. */
	struct wlr_server_decoration *kde_decoration;
	struct wl_listener kde_decoration_mode;
	struct wl_listener kde_decoration_destroy;
};

struct trinitywm_keyboard {
	struct wl_list link;
	struct trinitywm_server *server;
	struct wlr_keyboard *wlr_keyboard;

	struct wl_listener modifiers;
	struct wl_listener key;
	struct wl_listener destroy;
};

/* Show a tab in its frame. The frame's size and state are the window's:
 * the tab is asked to take them, now that it is seen. */
/* Tell the frame whether its shown tab is a dialog, for the theme's
 * Dialog variant. */
/* Take the frame's variant from its shown tab: Dialog if it is one, and
 * any its rules turn on. */
_Static_assert((int)RULE_VARIANTS == (int)THEME_VARIANTS &&
	(int)RULE_VARIANT_BORDERLESS == (int)THEME_VARIANT_BORDERLESS &&
	(int)RULE_VARIANT_DIALOG == (int)THEME_VARIANT_DIALOG,
	"rule variants must follow enum theme_variant");
static void frame_set_dialog(struct view *view) {
	struct xdg_view *xv = wl_container_of(view, xv, view);
	struct frame *f = view->frame;
	bool dialog = xv->xdg_toplevel->parent != NULL;
	if (f->view != view) {
		return;
	}
	f->opacity_focused = view->opacity_focused;
	f->opacity_unfocused = view->opacity_unfocused;
	if (f->dialog != dialog || f->rule_variants != view->rule_variants) {
		f->dialog = dialog;
		f->rule_variants = view->rule_variants;
		frame_update_variant(f);
	}
}

/* Rewrite the shown title by the Title rules, after the app changes it. */
static void update_shown_title(struct view *view) {
	struct xdg_view *xv = wl_container_of(view, xv, view);
	free(view->shown_title);
	view->shown_title = rules_title(&view->server->settings.rules,
		view->impl->get_app_id(view), view->impl->get_title(view),
		xv->xdg_toplevel->parent != NULL);
}

static void show_tab(struct view *view) {
	struct frame *f = view->frame;
	struct view *old = f->view;
	if (old == view) {
		return;
	}
	int width, height, w, h;
	old->impl->get_target_size(old, &width, &height);
	frame_show_view(f, view);
	frame_set_dialog(view);
	frame_update(f); /* at the tab's own opacity */
	view->impl->set_maximized(view, f->maximized & FRAME_MAX_HORIZONTAL,
		f->maximized & FRAME_MAX_VERTICAL);
	view->impl->set_fullscreen(view, f->fullscreen);
	view->impl->get_target_size(view, &w, &h);
	if (width > 0 && height > 0 && (w != width || h != height)) {
		view->impl->set_size(view, width, height);
	}
}

/* The window to focus when the focused one goes: the first in focus order
 * that is a shown tab and not iconified. */
static struct view *next_focus(struct trinitywm_server *server) {
	struct view *view;
	wl_list_for_each(view, &server->views, link) {
		if (view == view->frame->view && !view->frame->iconified) {
			return view;
		}
	}
	return NULL;
}

static void raise_view(struct view *view);
static void restack_fullscreen(struct trinitywm_server *server);
static void cycle_end(struct trinitywm_server *server);

static void focus_view(struct view *view) {
	/* Note: this function only deals with keyboard focus. */
	if (view == NULL) {
		return;
	}
	struct trinitywm_server *server = view->server;
	if (!server->cycle.stepping) {
		cycle_end(server);
	}
	struct wlr_seat *seat = server->seat;
	struct wlr_surface *surface = view->impl->surface(view);
	show_tab(view);
	if (view->frame->iconified) {
		/* Focusing an iconified window brings it back. */
		view->frame->iconified = false;
		wlr_scene_node_set_enabled(&view->frame->tree->node, true);
		raise_view(view);
	}
	if (!wl_list_empty(&server->views)) {
		struct view *prev = wl_container_of(server->views.next, prev, link);
		if (prev == view && view->frame->focused &&
				seat->keyboard_state.focused_surface == surface) {
			/* Don't re-focus an already focused view. Its frame isn't
			 * focused if it just moved there as a tab. */
			return;
		}
		if (prev != view) {
			/*
			 * Deactivate the previously focused view. This lets the client
			 * know it no longer has focus and the client will repaint
			 * accordingly, e.g. stop displaying a caret.
			 */
			prev->impl->set_activated(prev, false);
			frame_set_focused(prev->frame, false);
		}
	}
	struct wlr_keyboard *keyboard = wlr_seat_get_keyboard(seat);
	/* Being focused answers a request for attention. */
	frame_set_attention(view->frame, false);
	/* To the front of the focus order. Raising is separate. */
	wl_list_remove(&view->link);
	wl_list_insert(&server->views, &view->link);
	/* Activate the new view */
	view->impl->set_activated(view, true);
	frame_set_focused(view->frame, true);
	/*
	 * Tell the seat to have the keyboard enter this surface. wlroots will keep
	 * track of this and automatically send key events to the appropriate
	 * clients without additional work on your part.
	 */
	if (keyboard != NULL) {
		wlr_seat_keyboard_notify_enter(seat, surface,
			keyboard->keycodes, keyboard->num_keycodes, &keyboard->modifiers);
	}
	restack_fullscreen(server);
}

/* The mapped window whose dialog view is, or NULL. */
static struct view *view_parent(struct view *view) {
	struct xdg_view *xv = wl_container_of(view, xv, view);
	struct wlr_xdg_toplevel *parent = xv->xdg_toplevel->parent;
	struct view *v;
	if (parent == NULL) {
		return NULL;
	}
	wl_list_for_each(v, &view->server->views, link) {
		struct xdg_view *pv = wl_container_of(v, pv, view);
		if (v->mapped && pv->xdg_toplevel == parent) {
			return v;
		}
	}
	return NULL;
}

/* Whether view is a dialog of anc, or a dialog of one of its dialogs. */
static bool view_descends(struct view *view, struct view *anc) {
	for (int depth = 0; view && depth < 32; depth++) {
		view = view_parent(view);
		if (view == anc) {
			return true;
		}
	}
	return false;
}

static struct view *view_root(struct view *view) {
	struct view *p;
	for (int depth = 0; depth < 32 && (p = view_parent(view)); depth++) {
		view = p;
	}
	return view;
}

/* Raise view's dialogs, and theirs, above it. */
static void raise_dialogs(struct view *view, struct view *last) {
	struct view *v, *tmp;
	wl_list_for_each_safe(v, tmp, &view->server->views, link) {
		if (v != last && v->frame != view->frame && view_parent(v) == view) {
			wlr_scene_node_raise_to_top(&v->frame->tree->node);
			raise_dialogs(v, last);
		}
	}
}

/* Raise the window with its family: its parent and the parent's other
 * dialogs come up too, dialogs stay above their parent, and view ends
 * on top of its family. */
static void raise_view(struct view *view) {
	if (view == NULL) {
		return;
	}
	struct view *root = view_root(view);
	wlr_scene_node_raise_to_top(&root->frame->tree->node);
	raise_dialogs(root, view);
	if (view != root) {
		wlr_scene_node_raise_to_top(&view->frame->tree->node);
		raise_dialogs(view, NULL);
	}
}

/* Keep view's dialogs just above it, in their order. */
static void place_dialogs(struct view *view) {
	struct view *v;
	wl_list_for_each(v, &view->server->views, link) {
		struct wlr_scene_node *n = &v->frame->tree->node,
			*pn = &view->frame->tree->node;
		if (v->frame != view->frame && view_parent(v) == view) {
			if (n->parent == pn->parent) {
				wlr_scene_node_place_above(n, pn);
			}
			place_dialogs(v);
		}
	}
}

/* Lower the window's whole family to the bottom of its layer. */
static void lower_view(struct view *view) {
	if (view == NULL) {
		return;
	}
	struct view *root = view_root(view);
	wlr_scene_node_lower_to_bottom(&root->frame->tree->node);
	place_dialogs(root);
}

/* Which scene tree a frame belongs in. A fullscreen window is above the
 * rest only while it, or one of its dialogs, has focus: then Alt-Tab
 * away from a game shows the window you went to. */
static struct view *focused_view(struct trinitywm_server *server);

static struct wlr_scene_tree *frame_layer_tree(struct view *view) {
	struct trinitywm_server *server = view->server;
	struct frame *f = view->frame;
	if (f->fullscreen) {
		struct view *focus = focused_view(server);
		if (focus && (focus->frame == f || view_descends(focus, f->view))) {
			return server->layers[FRAME_LAYER_FULLSCREEN];
		}
	}
	return server->layers[f->layer];
}

/* Move fullscreen windows in or out of the top layer as focus changes. */
static void restack_fullscreen(struct trinitywm_server *server) {
	struct view *v, *focus = focused_view(server);
	wl_list_for_each(v, &server->views, link) {
		if (v != v->frame->view || !v->frame->fullscreen) {
			continue;
		}
		struct wlr_scene_tree *tree = frame_layer_tree(v);
		struct wlr_scene_node *n = &v->frame->tree->node;
		if (n->parent == tree) {
			continue;
		}
		wlr_scene_node_reparent(n, tree);
		if (focus && focus->frame != v->frame &&
				focus->frame->tree->node.parent == tree) {
			/* Out of the top layer: under the window that took focus. */
			wlr_scene_node_place_below(n, &focus->frame->tree->node);
		}
		place_dialogs(v);
	}
}

static void focus_raise(struct view *view) {
	focus_view(view);
	raise_view(view);
}

/* The focused view, which is always at the front of the list, or NULL:
 * none, or Unfocus took focus away. */
static struct view *focused_view(struct trinitywm_server *server) {
	if (wl_list_empty(&server->views)) {
		return NULL;
	}
	struct view *view = wl_container_of(server->views.next, view, link);
	return view->frame->focused ? view : NULL;
}

/* No window has the keyboard. */
static void unfocus_all(struct trinitywm_server *server) {
	struct view *view = focused_view(server);
	if (view) {
		view->impl->set_activated(view, false);
		frame_set_focused(view->frame, false);
	}
	wlr_seat_keyboard_notify_clear_focus(server->seat);
	restack_fullscreen(server);
}

/* How high a frame is: its layer first, then its place in the layer. */
static bool frame_is_above(struct frame *a, struct frame *b) {
	struct wlr_scene_node *na = &a->tree->node, *nb = &b->tree->node;
	if (na->parent != nb->parent) {
		struct wlr_scene_tree **layers = a->view->server->layers;
		int la = 0, lb = 0;
		for (int i = 0; i < FRAME_LAYERS; i++) {
			la = layers[i] == na->parent ? i : la;
			lb = layers[i] == nb->parent ? i : lb;
		}
		return la > lb;
	}
	for (struct wl_list *l = nb->link.next; l != &nb->parent->children;
			l = l->next) {
		if (l == &na->link) {
			return true;
		}
	}
	return false;
}

static struct wlr_box outer_box(struct view *view);

/* Whether another shown window overlaps view from above. */
static bool view_is_covered(struct view *view) {
	struct wlr_box box = outer_box(view), o, both;
	struct view *v;
	wl_list_for_each(v, &view->server->views, link) {
		if (v->frame == view->frame || v != v->frame->view ||
				v->frame->iconified || !frame_is_above(v->frame, view->frame)) {
			continue;
		}
		o = outer_box(v);
		if (wlr_box_intersection(&both, &box, &o)) {
			return true;
		}
	}
	return false;
}

/* Whether a window's Enter focuses it: sloppy focus. */
static bool focus_follows_mouse(struct trinitywm_server *server) {
	const struct mouse_binding *b = settings_find_mouse(&server->settings,
		MOUSE_FRAME, MOUSE_ENTER, 0, 0);
	for (size_t i = 0; b && i < b->actions.len; i++) {
		if (b->actions.v[i].type == ACTION_FOCUS) {
			return true;
		}
	}
	return false;
}

static uint32_t keyboard_mods(struct trinitywm_server *server);

static void keyboard_handle_modifiers(
		struct wl_listener *listener, void *data) {
	/* This event is raised when a modifier key, such as shift or alt, is
	 * pressed. We simply communicate this to the client. */
	struct trinitywm_keyboard *keyboard =
		wl_container_of(listener, keyboard, modifiers);
	/*
	 * A seat can only have one keyboard, but this is a limitation of the
	 * Wayland protocol - not wlroots. We assign all connected keyboards to the
	 * same seat. You can swap out the underlying wlr_keyboard like this and
	 * wlr_seat handles this transparently.
	 */
	wlr_seat_set_keyboard(keyboard->server->seat, keyboard->wlr_keyboard);
	/* Send modifiers to the client. */
	wlr_seat_keyboard_notify_modifiers(keyboard->server->seat,
		&keyboard->wlr_keyboard->modifiers);
	if (keyboard->server->cycle.active &&
			!(keyboard_mods(keyboard->server) & keyboard->server->cycle.mods)) {
		cycle_end(keyboard->server);
	}
}

/* Run a shell command, detached: the child forks again and exits, so the
 * command is adopted by init and never left as a zombie. */
static void spawn(const char *command) {
	pid_t pid = fork();
	if (pid < 0) {
		wlr_log_errno(WLR_ERROR, "fork failed");
		return;
	}
	if (pid == 0) {
		setsid();
		sigset_t set;
		sigemptyset(&set);
		sigprocmask(SIG_SETMASK, &set, NULL);
		if (fork() == 0) {
			execl("/bin/sh", "/bin/sh", "-c", command, (void *)NULL);
			_exit(127);
		}
		_exit(0);
	}
	waitpid(pid, NULL, 0);
}

static void start_grab(struct view *view, enum trinitywm_cursor_mode mode,
	uint32_t edges);
static void reset_cursor_mode(struct trinitywm_server *server);
static bool grab_key(struct trinitywm_keyboard *keyboard, uint32_t keycode);
static void stop_repeat(struct trinitywm_server *server);
static void grab_unmaximize(struct view *view, uint32_t edges);
static void forget_buttons(struct trinitywm_server *server,
	struct frame *frame);
static void idle_reconfigure(void *data);
static void configure_keyboard(struct trinitywm_server *server,
	struct wlr_keyboard *keyboard);
static struct wlr_box view_box(struct view *view);
static struct view *view_at(struct trinitywm_server *server, double lx,
	double ly, struct wlr_scene_node **node_out,
	struct wlr_surface **surface, double *sx, double *sy);

static void reset_chains(struct trinitywm_server *server, int break_chroots);
static void process_cursor_motion(struct trinitywm_server *server,
	uint32_t time);

/* The resize edges of an edge or corner context, or 0. */
static uint32_t context_edges(int context) {
	switch (context) {
	case MOUSE_TOP:      return WLR_EDGE_TOP;
	case MOUSE_BOTTOM:   return WLR_EDGE_BOTTOM;
	case MOUSE_LEFT:     return WLR_EDGE_LEFT;
	case MOUSE_RIGHT:    return WLR_EDGE_RIGHT;
	case MOUSE_TLCORNER: return WLR_EDGE_TOP | WLR_EDGE_LEFT;
	case MOUSE_TRCORNER: return WLR_EDGE_TOP | WLR_EDGE_RIGHT;
	case MOUSE_BLCORNER: return WLR_EDGE_BOTTOM | WLR_EDGE_LEFT;
	case MOUSE_BRCORNER: return WLR_EDGE_BOTTOM | WLR_EDGE_RIGHT;
	}
	return 0;
}

/* Start dragging view with the pointer: move it, or resize it from the
 * edge or corner clicked, or else the corner nearest the pointer. */
static void drag_view(struct trinitywm_server *server, struct view *view,
		bool resize, int context) {
	if (!resize) {
		start_grab(view, TINYWL_CURSOR_MOVE, 0);
		return;
	}
	if (context_edges(context)) {
		start_grab(view, TINYWL_CURSOR_RESIZE, context_edges(context));
		return;
	}
	struct wlr_box box = view_box(view);
	double mid_x = box.x + box.width / 2.0;
	double mid_y = box.y + box.height / 2.0;
	uint32_t edges =
		(server->cursor->x < mid_x ? WLR_EDGE_LEFT : WLR_EDGE_RIGHT) |
		(server->cursor->y < mid_y ? WLR_EDGE_TOP : WLR_EDGE_BOTTOM);
	start_grab(view, TINYWL_CURSOR_RESIZE, edges);
}

/* ---- Window states -------------------------------------------------------- */

/* The output a window is on: the one under its middle, or the nearest. */
static struct wlr_box output_area(struct view *view) {
	struct trinitywm_server *server = view->server;
	struct wlr_box box = view_box(view), area = {0};
	double x, y;
	wlr_output_layout_closest_point(server->output_layout, NULL,
		box.x + box.width / 2.0, box.y + box.height / 2.0, &x, &y);
	struct wlr_output *output =
		wlr_output_layout_output_at(server->output_layout, x, y);
	if (output) {
		wlr_output_layout_get_box(server->output_layout, output, &area);
	}
	return area;
}

/* Put the window's own box (without its frame) at g, in layout
 * coordinates. The app may take a while to draw at the new size. */
static void set_view_box(struct view *view, struct wlr_box g) {
	struct theme_box b = frame_border(view->frame);
	frame_set_position(view->frame, g.x - b.left, g.y - b.top);
	view->impl->set_size(view, g.width, g.height);
}

/* Remember the window's box before it is first maximised or made
 * fullscreen, to go back to. */
static void save_geometry(struct view *view) {
	if (!view->frame->maximized && !view->frame->fullscreen) {
		struct wlr_box *r = &view->frame->restore;
		*r = view_box(view);
		/* The size it is about to be, if it was just asked to change. */
		view->impl->get_target_size(view, &r->width, &r->height);
	}
}

/* Place the window as its state says: fullscreen over its output,
 * maximised ways across it, and its saved box the other ways. */
static void apply_geometry(struct view *view) {
	struct frame *f = view->frame;
	struct wlr_box area = output_area(view);
	if (area.width <= 0 || area.height <= 0) {
		return;
	}
	struct wlr_box g = f->restore;
	if (f->fullscreen) {
		g = area;
	} else {
		struct theme_box b = frame_border(f);
		if (f->maximized & FRAME_MAX_HORIZONTAL) {
			g.x = area.x + b.left;
			g.width = area.width - b.left - b.right;
		}
		if (f->maximized & FRAME_MAX_VERTICAL) {
			g.y = area.y + b.top;
			g.height = area.height - b.top - b.bottom;
		}
	}
	set_view_box(view, g);
}

static void view_set_layer(struct view *view, enum frame_layer layer) {
	view->frame->layer = layer;
	wlr_scene_node_reparent(&view->frame->tree->node, frame_layer_tree(view));
	place_dialogs(view);
	frame_update_buttons(view->frame);
}

static void view_maximize(struct view *view, unsigned ways) {
	view = view->frame->view; /* the frame's state, through its shown tab */
	struct frame *f = view->frame;
	if (ways == f->maximized) {
		return;
	}
	save_geometry(view);
	f->maximized = ways;
	view->impl->set_maximized(view, ways & FRAME_MAX_HORIZONTAL,
		ways & FRAME_MAX_VERTICAL);
	frame_update_variant(f);
	frame_update_buttons(f);
	if (!f->fullscreen) {
		apply_geometry(view);
	}
}

static void view_set_fullscreen(struct view *view, bool fullscreen) {
	view = view->frame->view;
	struct frame *f = view->frame;
	if (fullscreen == f->fullscreen) {
		return;
	}
	save_geometry(view);
	frame_set_fullscreen(f, fullscreen);
	view->impl->set_fullscreen(view, fullscreen);
	view_set_layer(view, f->layer);
	apply_geometry(view);
}

/* Only a window with a titlebar can be shaded. */
static void view_set_shaded(struct view *view, bool shaded) {
	struct frame *f = view->frame;
	if (shaded && (!f->decorated || f->fullscreen)) {
		return;
	}
	if (shaded != f->shaded) {
		frame_set_shaded(f, shaded);
	}
}

/* After the focused window closes or is iconified: with sloppy focus the
 * window under the pointer, else the last one focused. RaiseAfterClose
 * says whether it is raised too. */
static void focus_fallback(struct trinitywm_server *server) {
	struct view *next = NULL;
	if (focus_follows_mouse(server)) {
		double sx, sy;
		struct wlr_surface *surface;
		next = view_at(server, server->cursor->x, server->cursor->y, NULL,
			&surface, &sx, &sy);
		next = next ? next->frame->view : NULL;
	}
	if (!next) {
		next = next_focus(server);
	}
	if (!next) {
		wlr_seat_keyboard_notify_clear_focus(server->seat);
		return;
	}
	enum settings_raise_after_close r = server->settings.raise_after_close;
	bool raise = r == SETTINGS_RAISE_ALWAYS ||
		(r == SETTINGS_RAISE_IF_COVERED && view_is_covered(next));
	focus_view(next);
	if (raise) {
		raise_view(next);
	}
}

/* Hide the window and give focus to the next one. Focusing it again
 * brings it back. */
static void view_iconify(struct view *view) {
	view = view->frame->view;
	struct trinitywm_server *server = view->server;
	struct frame *f = view->frame;
	if (f->iconified || !view->mapped) {
		return;
	}
	cycle_end(server);
	if (view == server->grabbed_view) {
		reset_cursor_mode(server);
	}
	struct view *focused = focused_view(server);
	bool was_focused = focused && focused->frame == f;
	forget_buttons(server, f);
	f->iconified = true;
	wlr_scene_node_set_enabled(&f->tree->node, false);
	view->impl->set_activated(view, false);
	frame_set_focused(f, false);
	/* Every tab to the back of the focus order. */
	struct view *tab;
	wl_list_for_each(tab, &f->views, tab_link) {
		wl_list_remove(&tab->link);
		wl_list_insert(server->views.prev, &tab->link);
	}
	if (was_focused) {
		focus_fallback(server);
	}
}

/* ---- NextWindow and PreviousWindow --------------------------------------- */

/* Each step really focuses a window, so it looks focused, but the order the
 * steps follow is the one from the start: otherwise the second step would
 * lead back to the first window. Windows passed over go back to where they
 * were in the stacking, or to being iconified. */
static void cycle_start(struct trinitywm_server *server) {
	int n = 0;
	struct view *view;
	wl_list_for_each(view, &server->views, link) {
		view->cycle_order = n++;
		view->frame->cycle_iconified = view->frame->iconified;
	}
	n = 0;
	for (int i = 0; i < FRAME_LAYERS; i++) {
		struct wlr_scene_node *node;
		wl_list_for_each(node, &server->layers[i]->children, link) {
			struct frame *f = node->data;
			f->cycle_z = ++n;
		}
	}
	/* Shift only turns the direction round, unless it is all there is. */
	uint32_t mods = keyboard_mods(server);
	server->cycle.mods = mods & ~WLR_MODIFIER_SHIFT ?
		mods & ~WLR_MODIFIER_SHIFT : mods;
	server->cycle.active = true;
}

static struct view *cycle_view(struct trinitywm_server *server, int order) {
	struct view *view;
	wl_list_for_each(view, &server->views, link) {
		if (view->cycle_order == order) {
			return view;
		}
	}
	return NULL;
}

/* Every frame back to its place in the stacking at the start. */
static void cycle_restack(struct trinitywm_server *server) {
	int n = wl_list_length(&server->frames);
	for (int z = 1; z <= n; z++) {
		struct frame *f;
		wl_list_for_each(f, &server->frames, link) {
			if (f->cycle_z == z) {
				wlr_scene_node_raise_to_top(&f->tree->node);
			}
		}
	}
}

/* Keep the window reached. It goes to the front of the focus order, and
 * the rest stay in the order they had. */
static void cycle_end(struct trinitywm_server *server) {
	if (!server->cycle.active) {
		return;
	}
	server->cycle.active = false;
	struct view *reached = focused_view(server);
	for (int i = wl_list_length(&server->views) - 1; i >= 0; i--) {
		struct view *view = cycle_view(server, i);
		if (view) {
			wl_list_remove(&view->link);
			wl_list_insert(&server->views, &view->link);
		}
	}
	if (reached) {
		wl_list_remove(&reached->link);
		wl_list_insert(&server->views, &reached->link);
	}
}

/* Go to the next window in the focus order (step 1), or the previous one
 * (-1), iconified ones too. A frame counts once, as its shown tab. Returns
 * the window reached, or NULL if there is none. */
static struct view *cycle_step(struct trinitywm_server *server, int step) {
	if (!server->cycle.active) {
		cycle_start(server);
	}
	int n = wl_list_length(&server->views);
	struct view *from = focused_view(server), *to = NULL;
	int at = from ? from->cycle_order : step > 0 ? -1 : n;
	for (int i = 0; i < n && !to; i++) {
		at = (at + step + n) % n;
		struct view *view = cycle_view(server, at);
		if (view && view == view->frame->view) {
			to = view;
		}
	}
	if (to && to != from) {
		server->cycle.stepping = true;
		focus_view(to);
		server->cycle.stepping = false;
		if (from && from->frame->cycle_iconified) {
			forget_buttons(server, from->frame);
			from->frame->iconified = true;
			wlr_scene_node_set_enabled(&from->frame->tree->node, false);
		}
		cycle_restack(server);
		raise_view(to);
	}
	if (!server->cycle.mods) {
		/* No modifier to wait for, as from trinitywm-ctl or a chain. */
		cycle_end(server);
	}
	return to;
}

/* ---- Tabs ---------------------------------------------------------------- */

/* Every frame is made here and goes in destroy_frame(), so that a reload
 * can reach them all. */
static struct frame *new_frame(struct trinitywm_server *server,
		enum frame_layer layer, struct view *view, const struct theme *theme) {
	struct frame *f = frame_create(server->layers[layer], view, theme);
	wl_list_insert(&server->frames, &f->link);
	return f;
}

static void destroy_frame(struct trinitywm_server *server, struct frame *f) {
	forget_buttons(server, f);
	wl_list_remove(&f->link);
	if (server->tagged == f) {
		server->tagged = NULL;
	}
	frame_destroy(f);
}

/* Take a tab out of its frame, showing the next one if it was shown. The
 * caller gives it another frame before the old one may go. */
static void take_tab_out(struct view *view) {
	struct frame *f = view->frame;
	if (f->view == view && frame_count_views(f) > 1) {
		show_tab(frame_view_rel(f, view, 1));
		frame_set_focused(f, false); /* any focus leaves with the tab */
	}
	frame_remove_view(f, view);
}

/* Put the window in another frame, after a tab (NULL: at the end), at that
 * frame's size and state. Its old frame goes if left empty. */
static void move_to_frame(struct view *view, struct frame *to,
		struct view *after) {
	struct trinitywm_server *server = view->server;
	struct frame *from = view->frame;
	if (from == to) {
		return;
	}
	if (view == server->grabbed_view &&
			server->cursor_mode != TINYWL_CURSOR_GROUP) {
		reset_cursor_mode(server);
	}
	bool had_focus = focused_view(server) == view;
	struct view *shown = to->view;
	int width, height;
	shown->impl->get_target_size(shown, &width, &height);
	take_tab_out(view);
	frame_add_view(to, view, after);
	view->impl->set_maximized(view, to->maximized & FRAME_MAX_HORIZONTAL,
		to->maximized & FRAME_MAX_VERTICAL);
	view->impl->set_fullscreen(view, to->fullscreen);
	view->impl->set_size(view, width, height);
	if (!from->view) {
		destroy_frame(server, from);
	}
	if (had_focus) {
		focus_view(view); /* shows it: the keyboard must not go to a
		                   * hidden tab */
	}
}

/* ---- Per-app rules -------------------------------------------------------- */

static void xdg_view_update_decoration(struct xdg_view *xv);

/* A dialog: a window with a parent. */
static bool xdg_parent(struct view *view) {
	struct xdg_view *xv = wl_container_of(view, xv, view);
	return xv->xdg_toplevel->parent != NULL;
}

static int rule_length(const struct rule_length *len, int span) {
	return len->percent ? span * len->value / 100 : len->value;
}

/* A rule's Geometry: the size is the window's own, without its frame; the
 * position is the frame's, from the left/top or, with -, the right/bottom
 * edge of the usable area. */
static void apply_rule_geometry(struct view *view,
		const struct rule_geometry *g) {
	struct frame *f = view->frame;
	struct wlr_box area = output_area(view);
	if (area.width <= 0 || area.height <= 0) {
		return;
	}
	struct theme_box b = frame_border(f);
	bool held = f->maximized || f->fullscreen;
	struct wlr_box box = f->restore;
	if (!held) {
		box = view_box(view);
		view->impl->get_target_size(view, &box.width, &box.height);
	}
	if (g->has_size) {
		box.width = rule_length(&g->width, area.width);
		box.height = rule_length(&g->height, area.height);
		if (g->width.percent) {
			box.width -= b.left + b.right;
		}
		if (g->height.percent) {
			box.height -= b.top + b.bottom;
		}
		box.width = box.width < 1 ? 1 : box.width;
		box.height = box.height < 1 ? 1 : box.height;
	}
	if (g->has_position) {
		int fw = box.width + b.left + b.right;
		int fh = box.height + b.top + b.bottom;
		int x = rule_length(&g->x, area.width);
		int y = rule_length(&g->y, area.height);
		box.x = area.x + (g->x.from_end ? area.width - fw - x : x) + b.left;
		box.y = area.y + (g->y.from_end ? area.height - fh - y : y) + b.top;
		struct place_box fb = place_keep_visible(
			(struct place_box){ box.x - b.left, box.y - b.top, fw, fh },
			(struct place_box){ area.x, area.y, area.width, area.height },
			true);
		box.x = fb.x + b.left;
		box.y = fb.y + b.top;
	}
	if (held) {
		f->restore = box; /* where it goes back to */
	} else {
		set_view_box(view, box);
	}
}

/* Another open window in this group, to join as a tab. */
static struct view *group_member(struct view *view, const char *group) {
	struct view *other;
	wl_list_for_each(other, &view->server->views, link) {
		if (other != view && other->mapped && other->group &&
				other->frame != view->frame &&
				strcmp(other->group, group) == 0) {
			return other;
		}
	}
	return NULL;
}

/* ---- Placement ------------------------------------------------------------ */

static struct place_box frame_place_box(struct view *view) {
	struct wlr_box box = view_box(view);
	struct theme_box b = frame_border(view->frame);
	return (struct place_box){ box.x - b.left, box.y - b.top,
		box.width + b.left + b.right,
		view->frame->shaded ? b.top : box.height + b.top + b.bottom };
}

/* The outer boxes of the other shown windows, for placing or snapping
 * beside them. The caller frees the list; it is NULL if there are none. */
static struct place_box *other_frames(struct view *view, size_t *count) {
	size_t n = 0, cap = 0;
	struct place_box *others = NULL;
	struct view *v;
	wl_list_for_each(v, &view->server->views, link) {
		if (v->frame == view->frame || !v->mapped ||
				v->frame->view != v || v->frame->iconified) {
			continue;
		}
		if (n == cap) {
			cap = cap ? cap * 2 : 16;
			struct place_box *grown = realloc(others, cap * sizeof(*others));
			if (!grown) {
				break;
			}
			others = grown;
		}
		others[n++] = frame_place_box(v);
	}
	*count = n;
	return others;
}

static struct wlr_box output_box(struct trinitywm_server *server,
		struct wlr_output *output) {
	struct wlr_box area = {0};
	if (output) {
		wlr_output_layout_get_box(server->output_layout, output, &area);
	}
	return area;
}

/* The output a rule's Monitor names: a number from 1, in the order the
 * outputs came, or an output's name such as HDMI-A-1. */
static struct wlr_output *find_monitor(struct trinitywm_server *server,
		const char *spec) {
	char *end;
	long n = strtol(spec, &end, 10);
	bool number = end != spec && *end == '\0';
	struct trinitywm_output *o;
	wl_list_for_each_reverse(o, &server->outputs, link) {
		if (number ? --n == 0 : strcasecmp(o->wlr_output->name, spec) == 0) {
			return o->wlr_output;
		}
	}
	return NULL;
}

/* Open a new window where the Placement list says (the rule's, else the
 * one in General): on its parent's screen, else the one PlaceOn picks. */
static void place_new_view(struct view *view, const struct rule_props *rp) {
	struct trinitywm_server *server = view->server;
	struct xdg_view *xv = wl_container_of(view, xv, view);
	struct view *parent = NULL, *v;
	wl_list_for_each(v, &server->views, link) {
		struct xdg_view *pv = wl_container_of(v, pv, view);
		if (v->mapped && xv->xdg_toplevel->parent == pv->xdg_toplevel) {
			parent = v;
			break;
		}
	}

	struct wlr_box area;
	struct view *focused = focused_view(server);
	struct wlr_output *monitor = rp->monitor ?
		find_monitor(server, rp->monitor) : NULL;
	if (monitor) {
		area = output_box(server, monitor);
	} else if (parent) {
		area = output_area(parent);
	} else if (server->settings.place_on == SETTINGS_PLACE_ON_ACTIVE &&
			focused && focused != view) {
		area = output_area(focused);
	} else if (server->settings.place_on == SETTINGS_PLACE_ON_PRIMARY &&
			!wl_list_empty(&server->outputs)) {
		struct trinitywm_output *o =
			wl_container_of(server->outputs.prev, o, link);
		area = output_box(server, o->wlr_output);
	} else {
		area = output_box(server, wlr_output_layout_output_at(
			server->output_layout, server->cursor->x, server->cursor->y));
	}
	if (area.width <= 0 || area.height <= 0) {
		return;
	}

	struct theme_box b = frame_border(view->frame);
	struct wlr_box geo;
	view->impl->get_geometry(view, &geo);
	int width = geo.width, height = geo.height;
	if (rp->has_geometry && rp->geometry.has_size) {
		/* The size the rule will give it, as apply_rule_geometry works
		 * it out. */
		width = rule_length(&rp->geometry.width, area.width) -
			(rp->geometry.width.percent ? b.left + b.right : 0);
		height = rule_length(&rp->geometry.height, area.height) -
			(rp->geometry.height.percent ? b.top + b.bottom : 0);
	}

	size_t n;
	struct place_box *others = other_frames(view, &n);

	struct place_input in = {
		.area = { area.x, area.y, area.width, area.height },
		.width = width + b.left + b.right,
		.height = height + b.top + b.bottom,
		.others = others, .nothers = n,
		.has_parent = parent != NULL,
		.cursor_x = (int)server->cursor->x,
		.cursor_y = (int)server->cursor->y,
	};
	if (parent) {
		in.parent = frame_place_box(parent);
	}
	const struct place_list *list = rp->placement.len ?
		&rp->placement : &server->settings.placement;
	struct place_box r = place_window(&in, list);
	free(others);
	frame_set_position(view->frame, r.x, r.y);
	if (r.width < in.width || r.height < in.height) {
		/* Too big for the screen: shrunk to fit. */
		view->impl->set_size(view, r.width - b.left - b.right,
			r.height - b.top - b.bottom);
	}
}

/* Move a window to the monitor a rule names, at the same place relative
 * to it, unless it is there already. */
static void move_to_monitor(struct view *view, const char *spec) {
	struct trinitywm_server *server = view->server;
	struct wlr_output *output = find_monitor(server, spec);
	if (!output) {
		return; /* not plugged in: stay put */
	}
	struct wlr_box from = output_area(view), to = output_box(server, output);
	if (wlr_box_equal(&from, &to) || to.width <= 0) {
		return;
	}
	struct place_box o = frame_place_box(view);
	struct place_box r = place_keep_visible((struct place_box){
		o.x - from.x + to.x, o.y - from.y + to.y, o.width, o.height},
		(struct place_box){to.x, to.y, to.width, to.height}, true);
	frame_set_position(view->frame, r.x, r.y);
	if (view->frame->maximized || view->frame->fullscreen) {
		apply_geometry(view);
	}
}

/* Apply what rules set for the window itself, whichever frame it is in. */
static void apply_window_rules(struct view *view, const struct rule_props *p) {
	if (p->opacity >= 0) {
		view->opacity_focused = p->opacity / 100.0f;
		view->opacity_unfocused = p->opacity_unfocused / 100.0f;
	}
	if (p->variants >= 0) {
		view->rule_variants = (unsigned)p->variants;
	}
	if (p->variants >= 0 || p->opacity >= 0) {
		frame_set_dialog(view);
		frame_update(view->frame);
	}
	if (p->deny >= 0) {
		view->rule_deny = (unsigned)p->deny;
	}
	if (p->allowed >= 0) {
		view->rule_allowed = (unsigned)p->allowed;
	}
	if (p->decor >= 0 && p->decor != view->rule_decor) {
		view->rule_decor = p->decor;
		struct xdg_view *xv = wl_container_of(view, xv, view);
		xdg_view_update_decoration(xv);
	}
}

/* Apply what the rules set. Returns false if the window was made a tab of
 * another frame by its Group, which then decides its state. */
static bool apply_rules(struct view *view, const struct rule_props *p) {
	if (p->group) {
		free(view->group);
		view->group = strdup(p->group);
		struct view *other = group_member(view, p->group);
		if (other) {
			move_to_frame(view, other->frame, NULL);
			apply_window_rules(view, p);
			return false;
		}
	}
	apply_window_rules(view, p);
	if (view->frame->view != view) {
		return true; /* a hidden tab: its frame's state is the shown tab's */
	}
	if (p->layer >= 0) {
		static const enum frame_layer layers[] = {
			[RULE_LAYER_BELOW] = FRAME_LAYER_BELOW,
			[RULE_LAYER_NORMAL] = FRAME_LAYER_NORMAL,
			[RULE_LAYER_ABOVE] = FRAME_LAYER_ABOVE,
		};
		view_set_layer(view, layers[p->layer]);
	}
	if (p->monitor) {
		move_to_monitor(view, p->monitor);
	}
	if (p->has_geometry) {
		apply_rule_geometry(view, &p->geometry);
	}
	if (p->maximized >= 0) {
		view_maximize(view, (unsigned)p->maximized);
	}
	if (p->fullscreen >= 0) {
		view_set_fullscreen(view, p->fullscreen);
	}
	if (p->shaded >= 0) {
		view_set_shaded(view, p->shaded);
	}
	return true;
}

/* Place a frame by its outside edges. */
static void set_outer_box(struct view *view, struct wlr_box o) {
	struct theme_box b = frame_border(view->frame);
	set_view_box(view, (struct wlr_box){o.x + b.left, o.y + b.top,
		o.width - b.left - b.right, o.height - b.top - b.bottom});
}

/* The frame's outside edges, at the size it is asked to be. */
static struct wlr_box outer_box(struct view *view) {
	struct theme_box b = frame_border(view->frame);
	struct wlr_box box = view_box(view->frame->view);
	view->frame->view->impl->get_target_size(view->frame->view, &box.width,
		&box.height);
	return (struct wlr_box){box.x - b.left, box.y - b.top,
		box.width + b.left + b.right, box.height + b.top + b.bottom};
}

/* Give a tab a frame of its own with these outside edges. */
static void detach_to(struct view *view, struct wlr_box o) {
	struct trinitywm_server *server = view->server;
	struct frame *from = view->frame;
	struct frame *f = new_frame(server, from->layer, NULL, from->base);
	f->layer = from->layer;
	frame_set_scale(f, from->scale);
	take_tab_out(view);
	frame_add_view(f, view, NULL);
	view->impl->set_maximized(view, false, false);
	view->impl->set_fullscreen(view, false);
	set_outer_box(view, o);
	focus_raise(view);
}

/* Detach, a little below and right; split, sharing the frame's room: the
 * old frame keeps the left or top half. */
static void view_detach(struct view *view, int split) {
	struct frame *from = view->frame;
	if (frame_count_views(from) < 2) {
		return;
	}
	if (split) {
		view_set_fullscreen(view, false);
		if (from->maximized) {
			from->maximized = 0;
			from->view->impl->set_maximized(from->view, false, false);
			frame_update_buttons(from);
		}
	}
	struct wlr_box o = outer_box(view), keep = o;
	if (split == ACTION_DETACHSPLITHORZ) {
		keep.width = o.width / 2;
		o.x += keep.width;
		o.width -= keep.width;
	} else if (split == ACTION_DETACHSPLITVERT) {
		keep.height = o.height / 2;
		o.y += keep.height;
		o.height -= keep.height;
	} else {
		o.x += 32;
		o.y += 32;
	}
	detach_to(view, o);
	if (split) {
		set_outer_box(from->view, keep);
	}
}

/* The frame dir places on from in focus order, wrapping round. */
static struct frame *frame_rel(struct trinitywm_server *server,
		struct frame *from, int dir) {
	struct frame *frames[256];
	int n = 0, cur = -1;
	struct view *v;
	wl_list_for_each(v, &server->views, link) {
		if (v == v->frame->view && !v->frame->iconified && n < 256) {
			if (v->frame == from) {
				cur = n;
			}
			frames[n++] = v->frame;
		}
	}
	if (n < 2 || cur < 0) {
		return NULL;
	}
	return frames[((cur + dir) % n + n) % n];
}

/* A dragged tab let go: onto another frame it joins it, before the tab
 * under the pointer; onto its own titlebar it moves there; elsewhere it
 * gets a frame of its own. */
static void drop_tab(struct trinitywm_server *server) {
	struct view *view = server->grabbed_view;
	if (!view || !view->mapped) {
		return;
	}
	double x = server->cursor->x, y = server->cursor->y, sx, sy;
	struct wlr_surface *surface;
	struct view *under = view_at(server, x, y, NULL, &surface, &sx, &sy);
	struct frame *from = view->frame;
	if (under && under->frame != from) {
		struct frame_hit hit = frame_hit_at(under->frame, x, y);
		struct view *after = hit.part == FRAME_PART_TITLEBAR && hit.tab ?
			hit.tab : NULL;
		move_to_frame(view, under->frame, after);
		focus_raise(view);
	} else if (under) {
		struct frame_hit hit = frame_hit_at(from, x, y);
		if (hit.part == FRAME_PART_TITLEBAR && hit.tab) {
			frame_move_view(from, view, hit.tab);
		}
	} else if (frame_count_views(from) > 1) {
		struct wlr_box o = outer_box(view);
		struct theme_box b = frame_border(from);
		o.x = x - 40;
		o.y = y - b.top / 2;
		detach_to(view, o);
	}
}

static bool test_view(const struct action *a, struct view *view) {
	if (!view) {
		return action_test(a, NULL);
	}
	struct action_window w = {
		.focused = view->frame->focused,
		.decorated = view->frame->decorated,
		.maximized_horizontal = view->frame->maximized & FRAME_MAX_HORIZONTAL,
		.maximized_vertical = view->frame->maximized & FRAME_MAX_VERTICAL,
		.iconified = view->frame->iconified,
		.shaded = view->frame->shaded,
		.marked = view->marked,
		.tagged = view->frame->tagged,
		.tabbed = frame_count_views(view->frame) > 1,
		.omnipresent = view->frame->sticky,
		.fullscreen = view->frame->fullscreen,
		.app_id = view->impl->get_app_id(view),
		.title = view->impl->get_title(view),
	};
	return action_test(a, &w);
}

static bool run_list(struct trinitywm_server *server,
	const struct action_list *list, struct view *view, int context);

/* ForEach: the windows are listed first, as running actions may reorder
 * or close them. Returns true on Stop. */
static bool run_foreach(struct trinitywm_server *server,
		const struct action *a, int context) {
	size_t n = wl_list_length(&server->views), i = 0;
	unsigned int *ids = calloc(n ? n : 1, sizeof(*ids));
	struct view *view;
	wl_list_for_each(view, &server->views, link) {
		ids[i++] = view->id;
	}
	bool stop = false;
	for (i = 0; i < n && !stop; i++) {
		wl_list_for_each(view, &server->views, link) {
			if (view->id == ids[i]) {
				stop = run_list(server, test_view(a, view) ? a->then :
					a->otherwise, view, context);
				break;
			}
		}
	}
	free(ids);
	return stop;
}

/* Run a list of actions in order. view is the window they act on, or NULL
 * if there is none; actions that need one then do nothing. context is the
 * mouse context clicked, or -1 for keys and trinitywm-ctl. */
static void run_actions(struct trinitywm_server *server,
		const struct action_list *list, struct view *view, int context) {
	run_list(server, list, view, context);
}

/* The kind of action a rule's AllowedActions can forbid, or 0. */
static unsigned rule_action_kind(enum action_type type) {
	switch (type) {
	case ACTION_MOVE:
		return RULE_ACT_MOVE;
	case ACTION_RESIZE:
		return RULE_ACT_RESIZE;
	case ACTION_ICONIFY:
		return RULE_ACT_ICONIFY;
	case ACTION_SHADE: case ACTION_UNSHADE: case ACTION_TOGGLESHADE:
	case ACTION_SHADELOWER: case ACTION_UNSHADERAISE:
		return RULE_ACT_SHADE;
	case ACTION_MAXIMIZE: case ACTION_UNMAXIMIZE: case ACTION_TOGGLEMAXIMIZE:
		return RULE_ACT_MAXIMIZE;
	case ACTION_TOGGLEFULLSCREEN:
		return RULE_ACT_FULLSCREEN;
	case ACTION_CLOSE:
		return RULE_ACT_CLOSE;
	case ACTION_TOGGLEALWAYSONTOP: case ACTION_TOGGLEALWAYSONBOTTOM:
	case ACTION_SENDTOTOPLAYER: case ACTION_SENDTONORMALLAYER:
	case ACTION_SENDTOBOTTOMLAYER: case ACTION_SENDTOLAYER:
		return RULE_ACT_LAYER;
	case ACTION_TOGGLEOMNIPRESENT:
		return RULE_ACT_OMNIPRESENT;
	default:
		return 0;
	}
}

/* run_actions; returns true if a Stop ended the list. */
static bool run_list(struct trinitywm_server *server,
		const struct action_list *list, struct view *view, int context) {
	for (size_t i = 0; i < list->len; i++) {
		const struct action *a = &list->v[i];
		unsigned kind = rule_action_kind(a->type);
		if (view && kind && !(view->rule_allowed & kind)) {
			continue; /* its rules forbid this */
		}
		if (a->type != ACTION_NEXTWINDOW && a->type != ACTION_PREVIOUSWINDOW &&
				a->type != ACTION_IF && a->type != ACTION_STOP) {
			cycle_end(server); /* doing something with the window reached */
		}
		switch (a->type) {
		case ACTION_EXECUTE:
			spawn(a->arg);
			break;
		case ACTION_TERMINAL:
			spawn(server->settings.terminal);
			break;
		case ACTION_CLOSE:
			if (view) {
				view->impl->close(view);
			}
			break;
		case ACTION_FOCUS:
			focus_view(view);
			break;
		case ACTION_RAISE:
			raise_view(view);
			break;
		case ACTION_LOWER:
			lower_view(view);
			break;
		case ACTION_RAISELOWER:
			if (view && view_is_covered(view)) {
				raise_view(view);
			} else {
				lower_view(view);
			}
			break;
		case ACTION_UNFOCUS:
			unfocus_all(server);
			break;
		case ACTION_FOCUSTOBOTTOM:
			/* To the end of the focus order; if it had focus, the
			 * window before it takes over. */
			if (view && view->mapped) {
				bool had = focused_view(server) == view;
				if (had) {
					unfocus_all(server);
				}
				wl_list_remove(&view->link);
				wl_list_insert(server->views.prev, &view->link);
				if (had) {
					focus_view(next_focus(server));
				}
			}
			break;
		case ACTION_MOVE:
		case ACTION_RESIZE:
			if (view && server->cursor_mode == TINYWL_CURSOR_PASSTHROUGH &&
					context < 0) {
				/* From a key: move or resize with the arrows. */
				server->grab_keys = true;
				start_grab(view, a->type == ACTION_RESIZE ?
					TINYWL_CURSOR_RESIZE : TINYWL_CURSOR_MOVE, 0);
				if (server->cursor_mode == TINYWL_CURSOR_PASSTHROUGH) {
					server->grab_keys = false;
				}
			} else if (view &&
					server->cursor_mode == TINYWL_CURSOR_PASSTHROUGH) {
				drag_view(server, view, a->type == ACTION_RESIZE, context);
				if (server->press.active &&
						server->cursor_mode != TINYWL_CURSOR_PASSTHROUGH) {
					server->grab_button = server->press.button;
				}
			}
			break;
		case ACTION_BREAKCHROOT:
			reset_chains(server, 1);
			break;
		case ACTION_ICONIFY:
			if (view) {
				view_iconify(view);
			}
			break;
		case ACTION_MAXIMIZE:
		case ACTION_UNMAXIMIZE:
		case ACTION_TOGGLEMAXIMIZE:
			if (view) {
				unsigned ways = view->frame->maximized;
				bool on = a->type == ACTION_MAXIMIZE ||
					(a->type == ACTION_TOGGLEMAXIMIZE &&
					(ways & (unsigned)a->value) != (unsigned)a->value);
				view_maximize(view, on ? ways | a->value : ways & ~a->value);
			}
			break;
		case ACTION_SHADE:
		case ACTION_UNSHADE:
		case ACTION_TOGGLESHADE:
			if (view) {
				view_set_shaded(view, a->type == ACTION_SHADE ||
					(a->type == ACTION_TOGGLESHADE && !view->frame->shaded));
			}
			break;
		case ACTION_SHADELOWER:
			if (view && view->frame->shaded) {
				lower_view(view);
			} else if (view) {
				view_set_shaded(view, true);
			}
			break;
		case ACTION_UNSHADERAISE:
			if (view && view->frame->shaded) {
				view_set_shaded(view, false);
			} else if (view) {
				raise_view(view);
			}
			break;
		case ACTION_TOGGLEFULLSCREEN:
			if (view) {
				view_set_fullscreen(view, !view->frame->fullscreen);
			}
			break;
		case ACTION_TOGGLEOMNIPRESENT:
			/* Takes effect with workspaces, in milestone 6. */
			if (view) {
				view->frame->sticky = !view->frame->sticky;
				frame_update_buttons(view->frame);
			}
			break;
		case ACTION_TOGGLEALWAYSONTOP:
		case ACTION_TOGGLEALWAYSONBOTTOM:
		case ACTION_SENDTOTOPLAYER:
		case ACTION_SENDTONORMALLAYER:
		case ACTION_SENDTOBOTTOMLAYER:
		case ACTION_SENDTOLAYER:
			if (view) {
				enum frame_layer layer = FRAME_LAYER_NORMAL;
				if (a->type == ACTION_SENDTOLAYER) {
					layer = a->value;
				} else if (a->type == ACTION_SENDTOTOPLAYER ||
						(a->type == ACTION_TOGGLEALWAYSONTOP &&
						view->frame->layer != FRAME_LAYER_ABOVE)) {
					layer = FRAME_LAYER_ABOVE;
				} else if (a->type == ACTION_SENDTOBOTTOMLAYER ||
						(a->type == ACTION_TOGGLEALWAYSONBOTTOM &&
						view->frame->layer != FRAME_LAYER_BELOW)) {
					layer = FRAME_LAYER_BELOW;
				}
				view_set_layer(view, layer);
			}
			break;
		case ACTION_ACTIVATECLIENTREL:
			if (view) {
				focus_raise(frame_view_rel(view->frame, view, a->value));
			}
			break;
		case ACTION_ACTIVATECLIENTNUM:
			if (view && a->value >= 1 &&
					a->value <= frame_count_views(view->frame)) {
				struct view *first = wl_container_of(
					view->frame->views.next, first, tab_link);
				focus_raise(frame_view_rel(view->frame, first, a->value - 1));
			}
			break;
		case ACTION_MOVECLIENTREL:
			if (view) {
				/* Along the tabs, stopping at the ends. */
				struct wl_list *head = &view->frame->views;
				struct wl_list *link = &view->tab_link;
				for (int n = a->value; n > 0 && link->next != head; n--) {
					link = link->next;
				}
				for (int n = a->value; n < 0 && link->prev != head; n++) {
					link = link->prev;
				}
				struct view *target = wl_container_of(link, target, tab_link);
				frame_move_view(view->frame, view, target);
			}
			break;
		case ACTION_DETACH:
		case ACTION_DETACHSPLITHORZ:
		case ACTION_DETACHSPLITVERT:
			if (view) {
				view_detach(view, a->type == ACTION_DETACH ? 0 : a->type);
			}
			break;
		case ACTION_TOGGLEMARKED:
			if (view) {
				view->marked = !view->marked;
			}
			break;
		case ACTION_ATTACHMARKED:
			if (view) {
				struct view *v;
				wl_list_for_each(v, &server->views, link) {
					if (v->marked && v != view && v->mapped) {
						move_to_frame(v, view->frame, NULL);
					}
					v->marked = false;
				}
				view->marked = false;
				focus_raise(view);
			}
			break;
		case ACTION_TOGGLETAGGED:
			if (view) {
				struct frame *f = view->frame;
				if (server->tagged) {
					server->tagged->tagged = false;
				}
				server->tagged = server->tagged == f ? NULL : f;
				f->tagged = server->tagged == f;
			}
			break;
		case ACTION_ATTACHCLIENTINNEXTFRAME:
		case ACTION_ATTACHCLIENTINPREVFRAME:
			if (view) {
				struct frame *to = frame_rel(server, view->frame,
					a->type == ACTION_ATTACHCLIENTINNEXTFRAME ? 1 : -1);
				if (to) {
					move_to_frame(view, to, NULL);
					focus_raise(view);
				}
			}
			break;
		case ACTION_GROUPINGDRAG:
			if (view && server->cursor_mode == TINYWL_CURSOR_PASSTHROUGH &&
					server->press.active) {
				start_grab(view, TINYWL_CURSOR_GROUP, 0);
				server->grab_button = server->press.button;
			}
			break;
		case ACTION_NEXTWINDOW:
		case ACTION_PREVIOUSWINDOW: {
			/* Later actions in the list act on the window reached. */
			struct view *to = cycle_step(server,
				a->type == ACTION_NEXTWINDOW ? 1 : -1);
			view = to ? to : view;
			break;
		}
		case ACTION_IF:
			if (run_list(server, test_view(a, view) ? a->then :
					a->otherwise, view, context)) {
				return true;
			}
			break;
		case ACTION_FOREACH:
			if (run_foreach(server, a, context)) {
				return true;
			}
			break;
		case ACTION_STOP:
			return true;
		case ACTION_RECONFIGURE:
			/* Later, as reloading frees this list. */
			if (!server->reconfigure_pending) {
				server->reconfigure_pending = true;
				wl_event_loop_add_idle(
					wl_display_get_event_loop(server->wl_display),
					idle_reconfigure, server);
			}
			break;
		case ACTION_EXIT:
			wl_display_terminate(server->wl_display);
			break;
		}
	}
	return false;
}

/* The key for this keycode inside chain (-1: the top), as an index into
 * settings.keys, or -1. Looked up by the key's unshifted symbol first, so
 * Mod+Shift+E matches although Shift turns e into E, then by the symbol the
 * key produces now. */
static int find_key(struct trinitywm_keyboard *keyboard, uint32_t keycode,
		int chain) {
	struct trinitywm_server *server = keyboard->server;
	struct xkb_state *state = keyboard->wlr_keyboard->xkb_state;
	uint32_t mods = wlr_keyboard_get_modifiers(keyboard->wlr_keyboard);
	const xkb_keysym_t *syms;
	int nsyms = xkb_keymap_key_get_syms_by_level(
		keyboard->wlr_keyboard->keymap, keycode,
		xkb_state_key_get_layout(state, keycode), 0, &syms);
	for (int i = 0; i < nsyms; i++) {
		int k = settings_find_key(&server->settings, chain, mods, syms[i]);
		if (k >= 0) {
			return k;
		}
	}
	nsyms = xkb_state_key_get_syms(state, keycode, &syms);
	for (int i = 0; i < nsyms; i++) {
		int k = settings_find_key(&server->settings, chain, mods, syms[i]);
		if (k >= 0) {
			return k;
		}
	}
	return -1;
}

static bool is_modifier_key(struct trinitywm_keyboard *keyboard,
		uint32_t keycode) {
	const xkb_keysym_t *syms;
	int nsyms = xkb_state_key_get_syms(keyboard->wlr_keyboard->xkb_state,
		keycode, &syms);
	for (int i = 0; i < nsyms; i++) {
		if ((syms[i] >= XKB_KEY_Shift_L && syms[i] <= XKB_KEY_Hyper_R) ||
				(syms[i] >= XKB_KEY_ISO_Lock &&
				 syms[i] <= XKB_KEY_ISO_Last_Group_Lock) ||
				syms[i] == XKB_KEY_Mode_switch ||
				syms[i] == XKB_KEY_Num_Lock) {
			return true;
		}
	}
	return false;
}

/* The keys typed so far in the chain, such as "C-x r". */
static void chain_text(struct trinitywm_server *server, char *buf,
		size_t size) {
	int path[16];
	int n = 0;
	for (int k = server->chain; k >= 0 && n < 16;
			k = server->settings.keys[k].parent) {
		path[n++] = k;
	}
	buf[0] = '\0';
	size_t len = 0;
	while (n-- > 0 && len + 1 < size) {
		char key[64];
		const struct key_binding *b = &server->settings.keys[path[n]];
		settings_key_str(b->mods, b->sym, key, sizeof(key));
		len += snprintf(buf + len, size - len, "%s%s", len ? " " : "", key);
		if (len >= size) {
			break;
		}
	}
}

static double frame_scale(struct trinitywm_server *server);

/* The keys typed so far, at the top left of the first screen, as in
 * Openbox. */
static void show_chain_popup(struct trinitywm_server *server) {
	char text[256];
	chain_text(server, text, sizeof(text));
	struct wlr_box area = {0};
	if (!wl_list_empty(&server->outputs)) {
		struct trinitywm_output *output =
			wl_container_of(server->outputs.prev, output, link);
		wlr_output_layout_get_box(server->output_layout,
			output->wlr_output, &area);
	}
	popup_show(server->chain_popup, server->theme, text, frame_scale(server),
		area.x + 10, area.y + 10);
	server->chain_popup_shown = true;
}

static int chain_popup_timeout(void *data) {
	struct trinitywm_server *server = data;
	if (server->chain >= 0) {
		show_chain_popup(server);
	}
	return 0;
}

/* After ChainPopupDelay in a chain, show the keys typed so far. */
static void chain_popup_update(struct trinitywm_server *server) {
	if (!server->chain_popup || !server->chain_popup_timer) {
		return;
	}
	int delay = server->settings.chain_popup_delay;
	if (server->chain < 0 || delay < 0) {
		wl_event_source_timer_update(server->chain_popup_timer, 0);
		popup_hide(server->chain_popup);
		server->chain_popup_shown = false;
	} else if (server->chain_popup_shown || delay == 0) {
		show_chain_popup(server);
	} else {
		wl_event_source_timer_update(server->chain_popup_timer, delay);
	}
}

static void set_chain(struct trinitywm_server *server, int chain) {
	server->chain = chain;
	if (server->chain_timer) {
		wl_event_source_timer_update(server->chain_timer,
			chain >= 0 && !server->settings.keys[chain].chroot ?
			server->settings.chain_timeout : 0);
	}
	chain_popup_update(server);
}

/* Leave the chain being typed: up to the nearest chroot if break_chroots
 * is 0, past that many chroots if more, or all the way if -1. Adapted from
 * keyboard_reset_chains() in Openbox's keyboard.c,
 * Copyright (c) 2003-2007 Dana Jansens, GPL-2.0-or-later. */
static void reset_chains(struct trinitywm_server *server, int break_chroots) {
	int p = server->chain;
	for (; p >= 0; p = server->settings.keys[p].parent) {
		if (server->settings.keys[p].chroot) {
			if (break_chroots == 0) {
				break;
			}
			if (break_chroots > 0) {
				break_chroots--;
			}
		}
	}
	set_chain(server, p);
}

static int chain_timeout(void *data) {
	reset_chains(data, 0);
	return 0;
}

/* Whether the focused app holds every key, through
 * keyboard-shortcuts-inhibit. Focusing another window gives them back. */
static bool shortcuts_inhibited(struct trinitywm_server *server) {
	struct wlr_surface *focused = server->seat->keyboard_state.focused_surface;
	struct wlr_keyboard_shortcuts_inhibitor_v1 *inhibitor;
	wl_list_for_each(inhibitor, &server->inhibit_mgr->inhibitors, link) {
		if (inhibitor->active && inhibitor->seat == server->seat &&
				inhibitor->surface == focused) {
			return true;
		}
	}
	return false;
}

static void handle_new_inhibitor(struct wl_listener *listener, void *data) {
	wlr_keyboard_shortcuts_inhibitor_v1_activate(data);
}

/* Ctrl+Alt+F1 to F12: switch to that virtual terminal. Without a session,
 * nested or headless, there is none to switch and the key is like any other. */
static bool switch_vt(struct trinitywm_keyboard *keyboard, uint32_t keycode) {
	struct wlr_session *session = keyboard->server->session;
	if (!session) {
		return false;
	}
	const xkb_keysym_t *syms;
	int nsyms = xkb_state_key_get_syms(keyboard->wlr_keyboard->xkb_state,
		keycode, &syms);
	for (int i = 0; i < nsyms; i++) {
		if (syms[i] >= XKB_KEY_XF86Switch_VT_1 &&
				syms[i] <= XKB_KEY_XF86Switch_VT_12) {
			unsigned vt = syms[i] - XKB_KEY_XF86Switch_VT_1 + 1;
			if (!wlr_session_change_vt(session, vt)) {
				wlr_log(WLR_ERROR, "Can't switch to VT %u", vt);
			}
			return true;
		}
	}
	return false;
}

/* A key was pressed. Returns true if TrinityWM used it. */
static bool handle_key_press(struct trinitywm_keyboard *keyboard,
		uint32_t keycode) {
	struct trinitywm_server *server = keyboard->server;
	const struct settings *s = &server->settings;
	/* First, so that no grab, chain or app can lock you in. */
	if (switch_vt(keyboard, keycode)) {
		return true;
	}
	if (grab_key(keyboard, keycode)) {
		return true;
	}
	if (server->chain < 0 && shortcuts_inhibited(server)) {
		return false;
	}
	if (server->chain >= 0) {
		/* The quit key leaves every chain. */
		uint32_t mods = wlr_keyboard_get_modifiers(keyboard->wlr_keyboard) &
			SETTINGS_MOD_MASK;
		const xkb_keysym_t *syms;
		int nsyms = xkb_state_key_get_syms(keyboard->wlr_keyboard->xkb_state,
			keycode, &syms);
		for (int i = 0; i < nsyms; i++) {
			if (mods == s->chain_quit_mods &&
					xkb_keysym_to_lower(syms[i]) == s->chain_quit_sym) {
				reset_chains(server, -1);
				return true;
			}
		}
	}
	int k = find_key(keyboard, keycode, server->chain);
	if (k < 0) {
		if (server->chain < 0 || is_modifier_key(keyboard, keycode)) {
			return false;
		}
		/* Another key leaves a chain, but not a chroot. Either way the
		 * app doesn't get it. */
		if (!s->keys[server->chain].chroot) {
			reset_chains(server, 0);
		}
		return true;
	}
	if (s->keys[k].chain) {
		set_chain(server, k);
		return true;
	}
	reset_chains(server, 0);
	run_actions(server, &s->keys[k].actions, focused_view(server), -1);
	return true;
}

static void keyboard_handle_key(
		struct wl_listener *listener, void *data) {
	/* This event is raised when a key is pressed or released. */
	struct trinitywm_keyboard *keyboard =
		wl_container_of(listener, keyboard, key);
	struct trinitywm_server *server = keyboard->server;
	struct wlr_keyboard_key_event *event = data;
	struct wlr_seat *seat = server->seat;

	/* Translate libinput keycode -> xkbcommon */
	uint32_t keycode = event->keycode + 8;
	if (event->state == WL_KEYBOARD_KEY_STATE_PRESSED) {
		if (handle_key_press(keyboard, keycode)) {
			if (server->nused_keys < sizeof(server->used_keys) /
					sizeof(server->used_keys[0])) {
				server->used_keys[server->nused_keys++] = keycode;
			}
			return;
		}
	} else {
		if (keycode == server->repeat_keycode) {
			stop_repeat(server);
		}
		for (size_t i = 0; i < server->nused_keys; i++) {
			if (server->used_keys[i] == keycode) {
				server->used_keys[i] =
					server->used_keys[--server->nused_keys];
				return;
			}
		}
	}

	/* Otherwise, we pass it along to the client. */
	wlr_seat_set_keyboard(seat, keyboard->wlr_keyboard);
	wlr_seat_keyboard_notify_key(seat, event->time_msec,
		event->keycode, event->state);
}

static void keyboard_handle_destroy(struct wl_listener *listener, void *data) {
	/* This event is raised by the keyboard base wlr_input_device to signal
	 * the destruction of the wlr_keyboard. It will no longer receive events
	 * and should be destroyed.
	 */
	struct trinitywm_keyboard *keyboard =
		wl_container_of(listener, keyboard, destroy);
	if (keyboard->server->repeat_keyboard == keyboard) {
		stop_repeat(keyboard->server);
	}
	cycle_end(keyboard->server);
	wl_list_remove(&keyboard->modifiers.link);
	wl_list_remove(&keyboard->key.link);
	wl_list_remove(&keyboard->destroy.link);
	wl_list_remove(&keyboard->link);
	free(keyboard);
}

/* Give a keyboard the layout and repeat from the settings. */
static void configure_keyboard(struct trinitywm_server *server,
		struct wlr_keyboard *keyboard) {
	const struct settings *s = &server->settings;
	/* Left alone if it is the same, as a new keymap goes back to the first
	 * of several layouts. */
	if (!keyboard->keymap ||
			!wlr_keyboard_keymaps_match(keyboard->keymap, s->keymap)) {
		uint32_t locked = keyboard->modifiers.locked;
		wlr_keyboard_set_keymap(keyboard, s->keymap);
		/* Caps Lock and Num Lock stay as they were. */
		wlr_keyboard_notify_modifiers(keyboard,
			keyboard->modifiers.depressed, 0, locked, 0);
	}
	wlr_keyboard_set_repeat_info(keyboard, s->repeat_rate, s->repeat_delay);
}

static void server_new_keyboard(struct trinitywm_server *server,
		struct wlr_input_device *device) {
	struct wlr_keyboard *wlr_keyboard = wlr_keyboard_from_input_device(device);

	struct trinitywm_keyboard *keyboard = calloc(1, sizeof(*keyboard));
	keyboard->server = server;
	keyboard->wlr_keyboard = wlr_keyboard;

	configure_keyboard(server, wlr_keyboard);

	/* Here we set up listeners for keyboard events. */
	keyboard->modifiers.notify = keyboard_handle_modifiers;
	wl_signal_add(&wlr_keyboard->events.modifiers, &keyboard->modifiers);
	keyboard->key.notify = keyboard_handle_key;
	wl_signal_add(&wlr_keyboard->events.key, &keyboard->key);
	keyboard->destroy.notify = keyboard_handle_destroy;
	wl_signal_add(&device->events.destroy, &keyboard->destroy);

	wlr_seat_set_keyboard(server->seat, keyboard->wlr_keyboard);

	/* And add the keyboard to our list of keyboards */
	wl_list_insert(&server->keyboards, &keyboard->link);
}

static void server_new_pointer(struct trinitywm_server *server,
		struct wlr_input_device *device) {
	/* We don't do anything special with pointers. All of our pointer handling
	 * is proxied through wlr_cursor. On another compositor, you might take this
	 * opportunity to do libinput configuration on the device to set
	 * acceleration, etc. */
	wlr_cursor_attach_input_device(server->cursor, device);
}

static void server_new_input(struct wl_listener *listener, void *data) {
	/* This event is raised by the backend when a new input device becomes
	 * available. */
	struct trinitywm_server *server =
		wl_container_of(listener, server, new_input);
	struct wlr_input_device *device = data;
	switch (device->type) {
	case WLR_INPUT_DEVICE_KEYBOARD:
		server_new_keyboard(server, device);
		break;
	case WLR_INPUT_DEVICE_POINTER:
		server_new_pointer(server, device);
		break;
	default:
		break;
	}
	/* We need to let the wlr_seat know what our capabilities are, which is
	 * communiciated to the client. In TinyWL we always have a cursor, even if
	 * there are no pointer devices, so we always include that capability. */
	uint32_t caps = WL_SEAT_CAPABILITY_POINTER;
	if (!wl_list_empty(&server->keyboards)) {
		caps |= WL_SEAT_CAPABILITY_KEYBOARD;
	}
	wlr_seat_set_capabilities(server->seat, caps);
}

static void seat_request_cursor(struct wl_listener *listener, void *data) {
	struct trinitywm_server *server = wl_container_of(
			listener, server, request_cursor);
	/* This event is raised by the seat when a client provides a cursor image */
	struct wlr_seat_pointer_request_set_cursor_event *event = data;
	struct wlr_seat_client *focused_client =
		server->seat->pointer_state.focused_client;
	/* This can be sent by any client, so we check to make sure this one is
	 * actually has pointer focus first. */
	if (focused_client == event->seat_client) {
		/* Once we've vetted the client, we can tell the cursor to use the
		 * provided surface as the cursor image. It will set the hardware cursor
		 * on the output that it's currently on and continue to do so as the
		 * cursor moves between outputs. */
		wlr_cursor_set_surface(server->cursor, event->surface,
				event->hotspot_x, event->hotspot_y);
	}
}

static void seat_request_set_selection(struct wl_listener *listener, void *data) {
	/* This event is raised by the seat when a client wants to set the selection,
	 * usually when the user copies something. wlroots allows compositors to
	 * ignore such requests if they so choose, but in tinywl we always honor
	 */
	struct trinitywm_server *server = wl_container_of(
			listener, server, request_set_selection);
	struct wlr_seat_request_set_selection_event *event = data;
	wlr_seat_set_selection(server->seat, event->source, event->serial);
}

/* The primary selection: text is selected, for a middle click to paste.
 * wlroots has checked the serial already. */
static void seat_request_set_primary(struct wl_listener *listener, void *data) {
	struct trinitywm_server *server = wl_container_of(
			listener, server, request_set_primary);
	struct wlr_seat_request_set_primary_selection_event *event = data;
	wlr_seat_set_primary_selection(server->seat, event->source,
		event->serial);
}

/* An app wants to start a drag and drop: only with the button that is held
 * down on it now, and not while TrinityWM moves a window with it. */
static void seat_request_start_drag(struct wl_listener *listener, void *data) {
	struct trinitywm_server *server = wl_container_of(
			listener, server, request_start_drag);
	struct wlr_seat_request_start_drag_event *event = data;
	if (!server->seat->drag &&
			server->cursor_mode == TINYWL_CURSOR_PASSTHROUGH &&
			wlr_seat_validate_pointer_grab_serial(server->seat,
				event->origin, event->serial)) {
		wlr_seat_start_pointer_drag(server->seat, event->drag,
			event->serial);
		return;
	}
	/* This also tells the app that the drag is cancelled. */
	wlr_data_source_destroy(event->drag->source);
}

static void seat_start_drag(struct wl_listener *listener, void *data) {
	struct trinitywm_server *server = wl_container_of(
			listener, server, start_drag);
	struct wlr_drag *drag = data;
	wl_signal_add(&drag->events.destroy, &server->drag_destroy);
	if (drag->icon) {
		/* It goes away with the icon. */
		wlr_scene_drag_icon_create(server->drag_tree, drag->icon);
		wlr_scene_node_set_position(&server->drag_tree->node,
			server->cursor->x, server->cursor->y);
	}
}

/* The drag is over. While it lasted the seat ignored focus changes, and no
 * window had the pointer, so bring both up to date. */
static void seat_drag_destroy(struct wl_listener *listener, void *data) {
	struct trinitywm_server *server = wl_container_of(
			listener, server, drag_destroy);
	wl_list_remove(&server->drag_destroy.link);
	struct wlr_seat *seat = server->seat;
	struct view *view = focused_view(server);
	struct wlr_keyboard *keyboard = wlr_seat_get_keyboard(seat);
	if (view && keyboard && !view->frame->iconified) {
		wlr_seat_keyboard_notify_enter(seat, view->impl->surface(view),
			keyboard->keycodes, keyboard->num_keycodes,
			&keyboard->modifiers);
	} else if (!view) {
		wlr_seat_keyboard_notify_clear_focus(seat);
	}
	struct timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	process_cursor_motion(server, now.tv_sec * 1000 + now.tv_nsec / 1000000);
}

/* Give the pointer to whatever is under it after a menu closed. While a
 * button is held this waits: the click that closed the menu is not the
 * window's. */
static void refresh_pointer(struct trinitywm_server *server) {
	if (!server->pointer_stale || server->press.active) {
		return;
	}
	server->pointer_stale = false;
	struct timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	process_cursor_motion(server, now.tv_sec * 1000 + now.tv_nsec / 1000000);
}

static void pointer_idle(void *data) {
	struct trinitywm_server *server = data;
	server->pointer_idle = NULL;
	refresh_pointer(server);
}

/* An open menu closed. While it was open, no other app's window could have
 * the pointer. The menu may be half destroyed here, so update later. */
static void seat_pointer_grab_end(struct wl_listener *listener, void *data) {
	struct trinitywm_server *server = wl_container_of(
			listener, server, pointer_grab_end);
	server->pointer_stale = true;
	if (!server->pointer_idle) {
		server->pointer_idle = wl_event_loop_add_idle(
			wl_display_get_event_loop(server->wl_display), pointer_idle,
			server);
	}
}

/* What is under the pointer at lx, ly: the view whose frame holds it, and
 * the app's own surface if the pointer is over one rather than the frame. */
static struct view *view_at(struct trinitywm_server *server, double lx,
		double ly, struct wlr_scene_node **node_out,
		struct wlr_surface **surface, double *sx, double *sy) {
	*surface = NULL;
	/* Not the whole scene: a drag icon is always under the pointer. */
	struct wlr_scene_node *node = wlr_scene_node_at(
		&server->overlay_tree->node, lx, ly, sx, sy);
	if (node == NULL) {
		node = wlr_scene_node_at(&server->view_tree->node, lx, ly, sx, sy);
	}
	if (node_out) {
		*node_out = node;
	}
	if (node == NULL) {
		return NULL;
	}
	if (node->type == WLR_SCENE_NODE_BUFFER) {
		struct wlr_scene_surface *scene_surface =
			wlr_scene_surface_try_from_buffer(wlr_scene_buffer_from_node(node));
		if (scene_surface) {
			*surface = scene_surface->surface;
		}
	}
	/* Walk up to the frame's tree, the only tree whose data we set. */
	struct wlr_scene_tree *tree = node->parent;
	while (tree != NULL && tree->node.data == NULL) {
		tree = tree->node.parent;
	}
	if (tree == NULL) {
		return NULL;
	}
	struct frame *frame = tree->node.data;
	return frame->view;
}

static void reset_cursor_mode(struct trinitywm_server *server) {
	/* Reset the cursor mode to passthrough. */
	server->cursor_mode = TINYWL_CURSOR_PASSTHROUGH;
	server->grabbed_view = NULL;
	server->grab_button = 0;
	server->grab_keys = false;
	stop_repeat(server);
}

static struct snap_box to_snap_box(struct place_box b) {
	return (struct snap_box){ b.x, b.y, b.width, b.height };
}

/* What a grabbed window snaps to: the edges of the screen under the
 * pointer (else its own), and the other windows. Free in->others. */
static void snap_input(struct view *view, struct snap_input *in) {
	struct trinitywm_server *server = view->server;
	struct wlr_box area = output_box(server, wlr_output_layout_output_at(
		server->output_layout, server->cursor->x, server->cursor->y));
	if (area.width <= 0 || area.height <= 0) {
		area = output_area(view);
	}
	/* Until panels can reserve space, the usable area is the screen. */
	in->area = (struct snap_box){ area.x, area.y, area.width, area.height };
	in->screen = in->area;
	size_t n;
	struct place_box *others = other_frames(view, &n);
	struct snap_box *boxes = n ? calloc(n, sizeof(*boxes)) : NULL;
	for (size_t i = 0; boxes && i < n; i++) {
		boxes[i] = to_snap_box(others[i]);
	}
	free(others);
	in->others = boxes;
	in->nothers = boxes ? n : 0;
}

static void process_cursor_move(struct trinitywm_server *server, uint32_t time) {
	/* Move the grabbed view's frame to the new position, snapped. */
	struct view *view = server->grabbed_view;
	struct snap_box prev = to_snap_box(frame_place_box(view));
	struct snap_box want = prev;
	want.x = server->cursor->x - server->grab_x;
	want.y = server->cursor->y - server->grab_y;
	struct snap_input in;
	snap_input(view, &in);
	snap_move(&in, &server->settings.snap, prev, &want);
	free((void *)in.others);
	frame_set_position(view->frame, want.x, want.y);
}

/* The smallest and largest size this view may be resized to: the app's own
 * limits (0 means none), and the theme's MinimumSize while it has a frame.
 * An app whose largest size is smaller than the theme's minimum gets it. */
static void view_size_limits(struct view *view, int *min_w, int *min_h,
		int *max_w, int *max_h) {
	view->impl->get_size_limits(view, min_w, min_h, max_w, max_h);
	if (view->frame->decorated) {
		const struct theme *theme = view->frame->theme;
		int tw = theme->min_width, th = theme->min_height;
		if (*max_w > 0 && *max_w < tw) {
			tw = *max_w;
		}
		if (*max_h > 0 && *max_h < th) {
			th = *max_h;
		}
		if (*min_w < tw) {
			*min_w = tw;
		}
		if (*min_h < th) {
			*min_h = th;
		}
	}
}

static int clamp_size(int size, int min, int max) {
	if (max > 0 && size > max) {
		size = max;
	}
	if (size < min) {
		size = min;
	}
	return size < 1 ? 1 : size;
}

/* The window's own box, without its frame, in layout coordinates. */
static struct wlr_box view_box(struct view *view) {
	struct wlr_box geo;
	view->impl->get_geometry(view, &geo);
	struct theme_box b = frame_border(view->frame);
	int x, y;
	frame_get_position(view->frame, &x, &y);
	return (struct wlr_box){x + b.left, y + b.top, geo.width, geo.height};
}

static void process_cursor_resize(struct trinitywm_server *server, uint32_t time) {
	/*
	 * Resizing the grabbed view can be a little bit complicated, because we
	 * could be resizing from any corner or edge. This not only resizes the
	 * view on one or two axes, but can also move the view if you resize
	 * from the top or left edges (or top-left corner).
	 *
	 * Note that some shortcuts are taken here. In a more fleshed-out
	 * compositor, you'd wait for the client to prepare a buffer at the new
	 * size, then commit any movement that was prepared.
	 */
	struct view *view = server->grabbed_view;
	double border_x = server->cursor->x - server->grab_x;
	double border_y = server->cursor->y - server->grab_y;
	int new_left = server->grab_geobox.x;
	int new_right = server->grab_geobox.x + server->grab_geobox.width;
	int new_top = server->grab_geobox.y;
	int new_bottom = server->grab_geobox.y + server->grab_geobox.height;

	if (server->resize_edges & WLR_EDGE_TOP) {
		new_top = border_y;
		if (new_top >= new_bottom) {
			new_top = new_bottom - 1;
		}
	} else if (server->resize_edges & WLR_EDGE_BOTTOM) {
		new_bottom = border_y;
		if (new_bottom <= new_top) {
			new_bottom = new_top + 1;
		}
	}
	if (server->resize_edges & WLR_EDGE_LEFT) {
		new_left = border_x;
		if (new_left >= new_right) {
			new_left = new_right - 1;
		}
	} else if (server->resize_edges & WLR_EDGE_RIGHT) {
		new_right = border_x;
		if (new_right <= new_left) {
			new_right = new_left + 1;
		}
	}

	/* Snap the dragged edges, using the frame's outer box. */
	struct theme_box fb = frame_border(view->frame);
	unsigned snap_edges =
		(server->resize_edges & WLR_EDGE_LEFT ? SNAP_LEFT : 0) |
		(server->resize_edges & WLR_EDGE_RIGHT ? SNAP_RIGHT : 0) |
		(server->resize_edges & WLR_EDGE_TOP ? SNAP_TOP : 0) |
		(server->resize_edges & WLR_EDGE_BOTTOM ? SNAP_BOTTOM : 0);
	struct snap_box want = { new_left - fb.left, new_top - fb.top,
		new_right - new_left + fb.left + fb.right,
		new_bottom - new_top + fb.top + fb.bottom };
	struct snap_input in;
	snap_input(view, &in);
	snap_resize(&in, &server->settings.snap, snap_edges,
		to_snap_box(frame_place_box(view)), &want);
	free((void *)in.others);
	new_left = want.x + fb.left;
	new_top = want.y + fb.top;
	new_right = want.x + want.width - fb.right;
	new_bottom = want.y + want.height - fb.bottom;

	/* Respect the size limits. Keep the edge that is not being dragged
	 * fixed. */
	int min_w, min_h, max_w, max_h;
	view_size_limits(view, &min_w, &min_h, &max_w, &max_h);
	int w = clamp_size(new_right - new_left, min_w, max_w);
	int h = clamp_size(new_bottom - new_top, min_h, max_h);
	if (server->resize_edges & WLR_EDGE_LEFT) {
		new_left = new_right - w;
	} else {
		new_right = new_left + w;
	}
	if (server->resize_edges & WLR_EDGE_TOP) {
		new_top = new_bottom - h;
	} else {
		new_bottom = new_top + h;
	}

	struct theme_box b = frame_border(view->frame);
	frame_set_position(view->frame, new_left - b.left, new_top - b.top);
	view->impl->set_size(view, new_right - new_left, new_bottom - new_top);
}

/* End a move or resize. A maximised side dragged away stays at its new
 * size; one dragged back to the screen's edges is maximised again. */
static void end_grab(struct trinitywm_server *server) {
	struct view *view = server->grabbed_view;
	if (server->cursor_mode == TINYWL_CURSOR_RESIZE && view &&
			server->grab_max) {
		struct frame *f = view->frame;
		struct wlr_box area = output_area(view);
		struct wlr_box box = view_box(view);
		/* The size it was last asked to be, which it may not be yet. */
		view->impl->get_target_size(view, &box.width, &box.height);
		struct theme_box b = frame_border(f);
		unsigned back = 0;
		if (server->grab_max & FRAME_MAX_HORIZONTAL) {
			if (box.x - b.left == area.x && box.x + box.width + b.right ==
					area.x + area.width) {
				back |= FRAME_MAX_HORIZONTAL;
			} else {
				f->restore.x = box.x;
				f->restore.width = box.width;
			}
		}
		if (server->grab_max & FRAME_MAX_VERTICAL) {
			if (box.y - b.top == area.y && box.y + box.height + b.bottom ==
					area.y + area.height) {
				back |= FRAME_MAX_VERTICAL;
			} else {
				f->restore.y = box.y;
				f->restore.height = box.height;
			}
		}
		if (back) {
			f->maximized |= back;
			view->impl->set_maximized(view,
				f->maximized & FRAME_MAX_HORIZONTAL,
				f->maximized & FRAME_MAX_VERTICAL);
			frame_update_buttons(f);
		}
	}
	server->grab_max = 0;
	reset_cursor_mode(server);
}

/* Esc: put the grabbed frame back as it was before the grab. */
static void cancel_grab(struct trinitywm_server *server) {
	struct view *view = server->grabbed_view;
	if (view) {
		struct frame *f = view->frame;
		f->restore = server->grab_orig.restore;
		if (f->maximized != server->grab_orig.maximized) {
			f->maximized = server->grab_orig.maximized;
			view->impl->set_maximized(view,
				f->maximized & FRAME_MAX_HORIZONTAL,
				f->maximized & FRAME_MAX_VERTICAL);
			frame_update_variant(f);
			frame_update_buttons(f);
		}
		frame_set_position(f, server->grab_orig.x, server->grab_orig.y);
		view->impl->set_size(view, server->grab_orig.width,
			server->grab_orig.height);
	}
	server->grab_max = 0;
	reset_cursor_mode(server);
}

static void stop_repeat(struct trinitywm_server *server) {
	server->repeat_keycode = 0;
	server->repeat_keyboard = NULL;
	if (server->repeat_timer) {
		wl_event_source_timer_update(server->repeat_timer, 0);
	}
}

static int repeat_key(void *data) {
	struct trinitywm_server *server = data;
	struct trinitywm_keyboard *keyboard = server->repeat_keyboard;
	if (!keyboard || !server->grab_keys) {
		return 0;
	}
	int32_t rate = keyboard->wlr_keyboard->repeat_info.rate;
	uint32_t keycode = server->repeat_keycode;
	grab_key(keyboard, keycode);
	if (server->repeat_keycode == keycode && rate > 0) {
		wl_event_source_timer_update(server->repeat_timer, 1000 / rate);
	}
	return 0;
}

/* One arrow step of a keyboard move: dx, dy are -1, 0 or 1. Shift jumps
 * to the next edge that way. */
static void key_move(struct trinitywm_server *server, int dx, int dy,
		int step, bool jump) {
	struct view *view = server->grabbed_view;
	int x, y;
	frame_get_position(view->frame, &x, &y);
	if (jump) {
		struct snap_input in;
		snap_input(view, &in);
		struct snap_box box = to_snap_box(frame_place_box(view));
		unsigned edge = dx > 0 ? SNAP_RIGHT : dx < 0 ? SNAP_LEFT :
			dy > 0 ? SNAP_BOTTOM : SNAP_TOP;
		int line = snap_next_line(&in, box, edge);
		free((void *)in.others);
		x += dx > 0 ? line - (box.x + box.width) : dx < 0 ? line - box.x : 0;
		y += dy > 0 ? line - (box.y + box.height) : dy < 0 ? line - box.y : 0;
	} else {
		x += dx * step;
		y += dy * step;
	}
	frame_set_position(view->frame, x, y);
}

/* One arrow step of a keyboard resize. The first arrow each way picks
 * the side that moves; after that, the arrow toward it grows the window
 * and the other shrinks it. Shift jumps to the next edge. */
static void key_resize(struct trinitywm_server *server, int dx, int dy,
		int step, bool jump) {
	struct view *view = server->grabbed_view;
	struct frame *f = view->frame;
	uint32_t *edges = &server->resize_edges;
	uint32_t axis = dx ? WLR_EDGE_LEFT | WLR_EDGE_RIGHT :
		WLR_EDGE_TOP | WLR_EDGE_BOTTOM;
	uint32_t toward = dx > 0 ? WLR_EDGE_RIGHT : dx < 0 ? WLR_EDGE_LEFT :
		dy > 0 ? WLR_EDGE_BOTTOM : WLR_EDGE_TOP;
	if (dy && f->shaded) {
		return;
	}
	if (!(*edges & axis)) {
		*edges |= toward;
		grab_unmaximize(view, toward);
	}
	uint32_t side = *edges & axis;
	struct wlr_box *g = &server->grab_geobox;
	int l = g->x, t = g->y, r = g->x + g->width, b = g->y + g->height;
	int *e = side == WLR_EDGE_LEFT ? &l : side == WLR_EDGE_RIGHT ? &r :
		side == WLR_EDGE_TOP ? &t : &b;
	int d = dx ? dx : dy;
	if (jump) {
		/* Jump that side of the frame's outer box, from where it is. */
		struct theme_box fb = frame_border(f);
		struct snap_input in;
		snap_input(view, &in);
		struct snap_box box = { l - fb.left, t - fb.top,
			r - l + fb.left + fb.right, b - t + fb.top + fb.bottom };
		int out = side == WLR_EDGE_LEFT ? box.x :
			side == WLR_EDGE_RIGHT ? box.x + box.width :
			side == WLR_EDGE_TOP ? box.y : box.y + box.height;
		/* A thin box at that side, looking the arrow's way. */
		struct snap_box at = dx ? (struct snap_box){ out, box.y, 0,
			box.height } : (struct snap_box){ box.x, out, box.width, 0 };
		int line = snap_next_line(&in, at, toward);
		free((void *)in.others);
		*e += line - out;
	} else {
		*e += d * step;
	}

	int min_w, min_h, max_w, max_h;
	view_size_limits(view, &min_w, &min_h, &max_w, &max_h);
	int w = clamp_size(r - l, min_w, max_w);
	int h = clamp_size(b - t, min_h, max_h);
	if (*edges & WLR_EDGE_LEFT) {
		l = r - w;
	} else {
		r = l + w;
	}
	if (*edges & WLR_EDGE_TOP) {
		t = b - h;
	} else {
		b = t + h;
	}
	*g = (struct wlr_box){ l, t, r - l, b - t };
	struct theme_box fb = frame_border(f);
	frame_set_position(f, l - fb.left, t - fb.top);
	view->impl->set_size(view, r - l, b - t);
}

/* A key during a move or resize. Esc cancels it and Enter ends it; in
 * one the keyboard drives, the arrows move or resize (Ctrl for 1 px,
 * Shift to the next edge), and no other key gets through. Returns true
 * if the key was used. */
static bool grab_key(struct trinitywm_keyboard *keyboard, uint32_t keycode) {
	struct trinitywm_server *server = keyboard->server;
	if ((server->cursor_mode != TINYWL_CURSOR_MOVE &&
			server->cursor_mode != TINYWL_CURSOR_RESIZE) ||
			!server->grabbed_view) {
		return false;
	}
	uint32_t mods = wlr_keyboard_get_modifiers(keyboard->wlr_keyboard);
	const xkb_keysym_t *syms;
	int nsyms = xkb_state_key_get_syms(keyboard->wlr_keyboard->xkb_state,
		keycode, &syms);
	for (int i = 0; i < nsyms; i++) {
		int dx = 0, dy = 0;
		switch (syms[i]) {
		case XKB_KEY_Escape:
			cancel_grab(server);
			wlr_cursor_set_xcursor(server->cursor, server->cursor_mgr,
				"default");
			return true;
		case XKB_KEY_Return:
		case XKB_KEY_KP_Enter:
			end_grab(server);
			wlr_cursor_set_xcursor(server->cursor, server->cursor_mgr,
				"default");
			return true;
		case XKB_KEY_Left:  case XKB_KEY_KP_Left:  dx = -1; break;
		case XKB_KEY_Right: case XKB_KEY_KP_Right: dx = 1;  break;
		case XKB_KEY_Up:    case XKB_KEY_KP_Up:    dy = -1; break;
		case XKB_KEY_Down:  case XKB_KEY_KP_Down:  dy = 1;  break;
		default:
			continue;
		}
		if (!server->grab_keys) {
			return false;
		}
		int step = mods & WLR_MODIFIER_CTRL ? 1 : 8;
		bool jump = mods & WLR_MODIFIER_SHIFT;
		if (server->cursor_mode == TINYWL_CURSOR_MOVE) {
			key_move(server, dx, dy, step, jump);
		} else {
			key_resize(server, dx, dy, step, jump);
		}
		if (server->repeat_keycode != keycode && server->repeat_timer &&
				keyboard->wlr_keyboard->repeat_info.rate > 0 &&
				keyboard->wlr_keyboard->repeat_info.delay > 0) {
			server->repeat_keycode = keycode;
			server->repeat_keyboard = keyboard;
			wl_event_source_timer_update(server->repeat_timer,
				keyboard->wlr_keyboard->repeat_info.delay);
		}
		return true;
	}
	/* Other keys: kept from apps during a keyboard grab, so a stray key
	 * isn't typed into the window being moved. Modifiers pass. */
	return server->grab_keys && !is_modifier_key(keyboard, keycode);
}

/* The frame button under the pointer; frame is NULL for none. */
static struct button_ref button_under_cursor(struct trinitywm_server *server) {
	double sx, sy;
	struct wlr_surface *surface;
	struct view *view = view_at(server, server->cursor->x, server->cursor->y,
		NULL, &surface, &sx, &sy);
	if (!view || surface) {
		return (struct button_ref){0};
	}
	struct frame_hit hit = frame_hit_at(view->frame, server->cursor->x,
		server->cursor->y);
	if (hit.part != FRAME_PART_BUTTON) {
		return (struct button_ref){0};
	}
	return (struct button_ref){view->frame, hit.button};
}

static bool same_button(struct button_ref a, struct button_ref b) {
	return a.frame == b.frame && (!a.frame || a.kind == b.kind);
}

static void set_button(struct button_ref ref, bool hover, bool pressed) {
	if (ref.frame) {
		frame_set_button_state(ref.frame, ref.kind, hover, pressed);
	}
}

/* Let go of the pressed button, if any. */
static void release_button(struct trinitywm_server *server) {
	set_button(server->button_pressed, false, false);
	server->button_pressed = (struct button_ref){0};
	server->button_hover = (struct button_ref){0};
}

/* Light the button under the pointer. While one is held down, it shows
 * pressed only while the pointer is still over it. */
static void update_buttons(struct trinitywm_server *server) {
	struct button_ref under = button_under_cursor(server);
	if (server->button_pressed.frame) {
		bool over = same_button(under, server->button_pressed);
		set_button(server->button_pressed, over, over);
		return;
	}
	if (!same_button(under, server->button_hover)) {
		set_button(server->button_hover, false, false);
		set_button(under, true, false);
		server->button_hover = under;
	}
}

/* Forget a frame that is going away or being hidden. */
static void forget_buttons(struct trinitywm_server *server,
		struct frame *frame) {
	if (server->button_hover.frame == frame) {
		server->button_hover = (struct button_ref){0};
	}
	if (server->button_pressed.frame == frame) {
		server->button_pressed = (struct button_ref){0};
	}
}

static uint32_t keyboard_mods(struct trinitywm_server *server) {
	struct wlr_keyboard *keyboard = wlr_seat_get_keyboard(server->seat);
	return keyboard ? wlr_keyboard_get_modifiers(keyboard) &
		SETTINGS_MOD_MASK : 0;
}

/* Run the binding for this event, if there is one. */
static void fire_mouse(struct trinitywm_server *server,
		enum mouse_context context, enum mouse_event event, uint32_t mods,
		uint32_t button, struct view *view) {
	const struct mouse_binding *b = settings_find_mouse(&server->settings,
		context, event, mods, button);
	if (b) {
		run_actions(server, &b->actions, view, context);
	}
}

/* An event of the button held down. */
static void fire_press(struct trinitywm_server *server, enum mouse_event event) {
	fire_mouse(server, server->press.context, event, server->press.mods,
		server->press.button, server->press.view);
}

/* FocusDelay is up: the window's Enter actions run. */
static int enter_timeout(void *data) {
	struct trinitywm_server *server = data;
	struct view *view = server->enter_pending;
	server->enter_pending = NULL;
	if (view && view->mapped) {
		fire_mouse(server, MOUSE_FRAME, MOUSE_ENTER, keyboard_mods(server), 0,
			view);
	}
	return 0;
}

/* Enter and Leave, when the pointer moves onto another window or the
 * desktop. */
static void update_hover(struct trinitywm_server *server, struct view *view) {
	if (server->hover_known && server->hover_view == view) {
		return;
	}
	uint32_t mods = keyboard_mods(server);
	if (server->enter_pending) {
		/* Left before its Enter ran: neither runs. */
		server->enter_pending = NULL;
		wl_event_source_timer_update(server->enter_timer, 0);
	} else if (server->hover_known) {
		struct view *old = server->hover_view;
		fire_mouse(server, old ? MOUSE_FRAME : MOUSE_ROOT, MOUSE_LEAVE, mods,
			0, old);
	}
	server->hover_known = true;
	server->hover_view = view;
	if (view && server->settings.focus_delay > 0) {
		server->enter_pending = view;
		wl_event_source_timer_update(server->enter_timer,
			server->settings.focus_delay);
		return;
	}
	fire_mouse(server, view ? MOUSE_FRAME : MOUSE_ROOT, MOUSE_ENTER, mods, 0,
		view);
}

/* The mouse context under the pointer, and the window there, if any. */
static enum mouse_context context_at(struct trinitywm_server *server,
		struct view **view_out) {
	double sx, sy;
	struct wlr_surface *surface;
	struct view *view = view_at(server, server->cursor->x, server->cursor->y,
		NULL, &surface, &sx, &sy);
	*view_out = view;
	if (!view) {
		return MOUSE_ROOT;
	}
	if (surface) {
		return MOUSE_CLIENT;
	}
	struct frame_hit hit = frame_hit_at(view->frame, server->cursor->x,
		server->cursor->y);
	switch (hit.part) {
	case FRAME_PART_BUTTON: {
		static const enum mouse_context contexts[THEME_BUTTON_KINDS] = {
			MOUSE_CLOSE, MOUSE_MAXIMIZE, MOUSE_ICONIFY, MOUSE_SHADE,
			MOUSE_ICON, MOUSE_ALLDESKTOPS, MOUSE_ABOVE,
		};
		return contexts[hit.button];
	}
	case FRAME_PART_TITLEBAR:
		if (hit.tab) {
			*view_out = hit.tab; /* actions go to the tab clicked */
		}
		return MOUSE_TITLEBAR;
	case FRAME_PART_BORDER:   return MOUSE_BORDER;
	case FRAME_PART_NONE:     return MOUSE_FRAME;
	case FRAME_PART_RESIZE:   break;
	}
	static const struct { uint32_t edges; enum mouse_context context; } map[] = {
		{ WLR_EDGE_TOP, MOUSE_TOP }, { WLR_EDGE_BOTTOM, MOUSE_BOTTOM },
		{ WLR_EDGE_LEFT, MOUSE_LEFT }, { WLR_EDGE_RIGHT, MOUSE_RIGHT },
		{ WLR_EDGE_TOP | WLR_EDGE_LEFT, MOUSE_TLCORNER },
		{ WLR_EDGE_TOP | WLR_EDGE_RIGHT, MOUSE_TRCORNER },
		{ WLR_EDGE_BOTTOM | WLR_EDGE_LEFT, MOUSE_BLCORNER },
		{ WLR_EDGE_BOTTOM | WLR_EDGE_RIGHT, MOUSE_BRCORNER },
	};
	for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); i++) {
		if (map[i].edges == hit.edges) {
			return map[i].context;
		}
	}
	return MOUSE_FRAME;
}

/* Whether TrinityWM keeps this button from the app. Clicks on the frame
 * always stay with TrinityWM. Inside the app they reach it, as in Openbox,
 * unless the button is bound in a context Client falls back to, such as
 * Frame with Mod held. */
static bool mouse_swallows(const struct settings *s,
		enum mouse_context context, uint32_t mods, uint32_t button) {
	if (context != MOUSE_CLIENT) {
		return true;
	}
	for (int c = context; c >= 0; c = settings_mouse_fallback(c)) {
		for (size_t i = 0; i < s->nbuttons; i++) {
			const struct mouse_binding *b = &s->buttons[i];
			if ((int)b->context == c && b->button == button &&
					b->mods == mods && b->event <= MOUSE_DRAG) {
				return c != MOUSE_CLIENT;
			}
		}
	}
	return false;
}

struct surface_search {
	struct wlr_surface *surface;
	bool found;
	int x, y;
};

static void match_surface(struct wlr_scene_buffer *buffer, int sx, int sy,
		void *data) {
	struct surface_search *search = data;
	struct wlr_scene_surface *scene_surface =
		wlr_scene_surface_try_from_buffer(buffer);
	if (scene_surface && scene_surface->surface == search->surface) {
		search->found = true;
		search->x = sx;
		search->y = sy;
	}
}

/* The surface an app's button press went to, while any button it saw pressed
 * is still down, with the pointer's place on it in sx, sy. NULL if there is
 * none, it is gone or hidden, or a grab decides instead: a drag and drop or
 * an open menu, which the pointer must be able to enter. */
static struct wlr_surface *held_surface(struct trinitywm_server *server,
		double *sx, double *sy) {
	struct wlr_seat *seat = server->seat;
	struct surface_search search = {
		.surface = seat->pointer_state.focused_surface,
	};
	if (!search.surface || seat->pointer_state.button_count == 0 ||
			wlr_seat_pointer_has_grab(seat)) {
		return NULL;
	}
	wlr_scene_node_for_each_buffer(&server->scene->tree.node, match_surface,
		&search);
	if (!search.found) {
		return NULL;
	}
	*sx = server->cursor->x - search.x;
	*sy = server->cursor->y - search.y;
	return search.surface;
}

static void process_cursor_motion(struct trinitywm_server *server, uint32_t time) {
	wlr_scene_node_set_position(&server->drag_tree->node, server->cursor->x,
		server->cursor->y);
	/* If the mode is non-passthrough, delegate to those functions. */
	if (server->grab_keys) {
		return;
	} else if (server->cursor_mode == TINYWL_CURSOR_MOVE) {
		process_cursor_move(server, time);
		return;
	} else if (server->cursor_mode == TINYWL_CURSOR_RESIZE) {
		process_cursor_resize(server, time);
		return;
	} else if (server->cursor_mode == TINYWL_CURSOR_GROUP) {
		return;
	}
	if (server->press.active && !server->press.dragged) {
		double dx = server->cursor->x - server->press.x;
		double dy = server->cursor->y - server->press.y;
		double t = server->settings.drag_threshold;
		if ((dx != 0 || dy != 0) && dx * dx + dy * dy >= t * t) {
			server->press.dragged = true;
			if (server->button_pressed.frame) {
				set_button(server->button_pressed, false, false);
				server->button_pressed = (struct button_ref){0};
			}
			fire_press(server, MOUSE_DRAG);
			if (server->cursor_mode != TINYWL_CURSOR_PASSTHROUGH) {
				/* Catch up with the pointer from where it was pressed. */
				server->grab_x -= dx;
				server->grab_y -= dy;
				process_cursor_motion(server, time);
				return;
			}
		}
	}
	double sx, sy;
	if (held_surface(server, &sx, &sy)) {
		/* The app has the button: it sees the pointer wherever it goes, so
		 * a selection or scrollbar works past the window's edge. */
		wlr_seat_pointer_notify_motion(server->seat, time, sx, sy);
		return;
	}
	update_buttons(server);
	if (server->press.active && server->press.swallowed) {
		/* TrinityWM has the button: apps don't see the pointer. */
		return;
	}

	/* Otherwise, find the view under the pointer and send the event along. */
	struct wlr_seat *seat = server->seat;
	struct wlr_surface *surface = NULL;
	struct view *view = view_at(server, server->cursor->x, server->cursor->y,
		NULL, &surface, &sx, &sy);
	if (!server->press.active) {
		update_hover(server, view);
	}
	if (!surface) {
		/* Over the desktop or a frame: show the default cursor image, or
		 * arrows over a frame's resize zone. This is what makes the cursor
		 * image appear when you move it around the screen, not over any
		 * app. */
		const char *image = "default";
		if (view) {
			struct frame_hit hit = frame_hit_at(view->frame,
				server->cursor->x, server->cursor->y);
			if (hit.part == FRAME_PART_RESIZE) {
				image = wlr_xcursor_get_resize_name(hit.edges);
			}
		}
		wlr_cursor_set_xcursor(server->cursor, server->cursor_mgr, image);
	}
	if (surface) {
		/*
		 * Send pointer enter and motion events.
		 *
		 * The enter event gives the surface "pointer focus", which is distinct
		 * from keyboard focus. You get pointer focus by moving the pointer over
		 * a window.
		 *
		 * Note that wlroots will avoid sending duplicate enter/motion events if
		 * the surface has already has pointer focus or if the client is already
		 * aware of the coordinates passed.
		 */
		wlr_seat_pointer_notify_enter(seat, surface, sx, sy);
		wlr_seat_pointer_notify_motion(seat, time, sx, sy);
	} else {
		/* Clear pointer focus so future button events and such are not sent to
		 * the last client to have the cursor over it. */
		wlr_seat_pointer_clear_focus(seat);
	}
}

static void server_cursor_motion(struct wl_listener *listener, void *data) {
	/* This event is forwarded by the cursor when a pointer emits a _relative_
	 * pointer motion event (i.e. a delta) */
	struct trinitywm_server *server =
		wl_container_of(listener, server, cursor_motion);
	struct wlr_pointer_motion_event *event = data;
	/* The cursor doesn't move unless we tell it to. The cursor automatically
	 * handles constraining the motion to the output layout, as well as any
	 * special configuration applied for the specific input device which
	 * generated the event. You can pass NULL for the device if you want to move
	 * the cursor around without any input. */
	wlr_cursor_move(server->cursor, &event->pointer->base,
			event->delta_x, event->delta_y);
	process_cursor_motion(server, event->time_msec);
}

static void server_cursor_motion_absolute(
		struct wl_listener *listener, void *data) {
	/* This event is forwarded by the cursor when a pointer emits an _absolute_
	 * motion event, from 0..1 on each axis. This happens, for example, when
	 * wlroots is running under a Wayland window rather than KMS+DRM, and you
	 * move the mouse over the window. You could enter the window from any edge,
	 * so we have to warp the mouse there. There is also some hardware which
	 * emits these events. */
	struct trinitywm_server *server =
		wl_container_of(listener, server, cursor_motion_absolute);
	struct wlr_pointer_motion_absolute_event *event = data;
	wlr_cursor_warp_absolute(server->cursor, &event->pointer->base, event->x,
		event->y);
	process_cursor_motion(server, event->time_msec);
}

static void update_frame_scales(struct trinitywm_server *server);

static void start_press(struct trinitywm_server *server,
		struct wlr_pointer_button_event *event) {
	struct view *view;
	enum mouse_context context = context_at(server, &view);
	uint32_t mods = keyboard_mods(server);
	bool swallowed = mouse_swallows(&server->settings, context, mods,
		event->button);
	server->press.active = true;
	server->press.dragged = false;
	server->press.swallowed = swallowed;
	server->press.button = event->button;
	server->press.mods = mods;
	server->press.context = context;
	server->press.view = view;
	server->press.x = server->cursor->x;
	server->press.y = server->cursor->y;
	struct button_ref button = button_under_cursor(server);
	if (button.frame) {
		/* Shown pressed while the pointer stays over it. */
		set_button(server->button_hover, false, false);
		server->button_pressed = button;
		update_buttons(server);
	}
	/* Focus first, then the click: an app only learns what a middle click
	 * would paste when it gets the keyboard. But an open menu sees the click
	 * first, because no window can get the keyboard until it closes. */
	bool menu = wlr_seat_pointer_has_grab(server->seat);
	if (!menu) {
		fire_press(server, MOUSE_PRESS);
	}
	if (!swallowed) {
		wlr_seat_pointer_notify_button(server->seat, event->time_msec,
			event->button, event->state);
	}
	if (menu) {
		fire_press(server, MOUSE_PRESS);
	}
}

/* Send a button to the app. After its last button comes up outside the
 * surface, the pointer belongs to whatever is under it again. */
static void forward_button(struct trinitywm_server *server,
		struct wlr_pointer_button_event *event) {
	double sx, sy;
	struct wlr_surface *held = held_surface(server, &sx, &sy), *under;
	wlr_seat_pointer_notify_button(server->seat, event->time_msec,
		event->button, event->state);
	if (held && server->seat->pointer_state.button_count == 0 &&
			server->cursor_mode == TINYWL_CURSOR_PASSTHROUGH) {
		view_at(server, server->cursor->x, server->cursor->y, NULL, &under,
			&sx, &sy);
		if (under != held) {
			process_cursor_motion(server, event->time_msec);
		}
	}
}

/* The held button was let go. A Click is a press and release in the same
 * place without a drag; two within DoubleClickTime make a DoubleClick. */
static void end_press(struct trinitywm_server *server,
		struct wlr_pointer_button_event *event, bool may_click) {
	fire_press(server, MOUSE_RELEASE);
	struct view *view;
	if (may_click && !server->press.dragged &&
			context_at(server, &view) == server->press.context &&
			view == server->press.view) {
		fire_press(server, MOUSE_CLICK);
		struct last_click *last = &server->last_click;
		if (last->button == server->press.button &&
				last->context == server->press.context &&
				last->view == view && event->time_msec - last->time <=
				(uint32_t)server->settings.double_click_time) {
			fire_press(server, MOUSE_DOUBLECLICK);
			last->button = 0;
		} else {
			last->button = server->press.button;
			last->time = event->time_msec;
			last->context = server->press.context;
			last->view = view;
		}
	}
	if (server->button_pressed.frame) {
		release_button(server);
		update_buttons(server);
	}
	server->press.active = false;
	if (!server->press.swallowed) {
		forward_button(server, event);
	}
	if (server->cursor_mode == TINYWL_CURSOR_GROUP) {
		drop_tab(server);
	}
	if (server->cursor_mode != TINYWL_CURSOR_PASSTHROUGH) {
		end_grab(server);
		wlr_cursor_set_xcursor(server->cursor, server->cursor_mgr, "default");
	}
	refresh_pointer(server);
}

static void server_cursor_button(struct wl_listener *listener, void *data) {
	/* This event is forwarded by the cursor when a pointer emits a button
	 * event. */
	struct trinitywm_server *server =
		wl_container_of(listener, server, cursor_button);
	struct wlr_pointer_button_event *event = data;

	/* During a grab a binding started, no button reaches the client;
	 * releasing the grab's button ends it. */
	if (server->grab_button) {
		if (event->state == WLR_BUTTON_RELEASED &&
				event->button == server->grab_button) {
			end_grab(server);
			end_press(server, event, false);
		}
		return;
	}
	if (event->state == WLR_BUTTON_PRESSED && !server->press.active) {
		start_press(server, event);
	} else if (event->state == WLR_BUTTON_RELEASED && server->press.active &&
			event->button == server->press.button) {
		end_press(server, event, true);
	} else if (!server->press.active || !server->press.swallowed) {
		/* Another button while one is held goes where the first went. */
		forward_button(server, event);
	}
}

static void server_cursor_axis(struct wl_listener *listener, void *data) {
	/* This event is forwarded by the cursor when a pointer emits an axis event,
	 * for example when you move the scroll wheel. */
	struct trinitywm_server *server =
		wl_container_of(listener, server, cursor_axis);
	struct wlr_pointer_axis_event *event = data;
	/* A mouse wheel's steps act as the buttons Up and Down. */
	if (event->orientation == WLR_AXIS_ORIENTATION_VERTICAL &&
			event->source == WLR_AXIS_SOURCE_WHEEL && event->delta_discrete &&
			!server->press.active &&
			server->cursor_mode == TINYWL_CURSOR_PASSTHROUGH) {
		if ((server->scroll_acc < 0) != (event->delta_discrete < 0)) {
			server->scroll_acc = 0;
		}
		server->scroll_acc += event->delta_discrete;
		uint32_t button = event->delta_discrete < 0 ?
			SETTINGS_BUTTON_UP : SETTINGS_BUTTON_DOWN;
		struct view *view;
		enum mouse_context context = context_at(server, &view);
		uint32_t mods = keyboard_mods(server);
		bool swallowed = mouse_swallows(&server->settings, context, mods,
			button);
		while (abs(server->scroll_acc) >= 120) {
			server->scroll_acc += server->scroll_acc < 0 ? 120 : -120;
			fire_mouse(server, context, MOUSE_PRESS, mods, button, view);
			fire_mouse(server, context, MOUSE_RELEASE, mods, button, view);
			fire_mouse(server, context, MOUSE_CLICK, mods, button, view);
		}
		if (swallowed) {
			return;
		}
	}
	/* Notify the client with pointer focus of the axis event. */
	wlr_seat_pointer_notify_axis(server->seat,
			event->time_msec, event->orientation, event->delta,
			event->delta_discrete, event->source);
}

static void server_cursor_frame(struct wl_listener *listener, void *data) {
	/* This event is forwarded by the cursor when a pointer emits an frame
	 * event. Frame events are sent after regular pointer events to group
	 * multiple events together. For instance, two axis events may happen at the
	 * same time, in which case a frame event won't be sent in between. */
	struct trinitywm_server *server =
		wl_container_of(listener, server, cursor_frame);
	/* Notify the client with pointer focus of the frame event. */
	wlr_seat_pointer_notify_frame(server->seat);
}

static void output_frame(struct wl_listener *listener, void *data) {
	/* This function is called every time an output is ready to display a frame,
	 * generally at the output's refresh rate (e.g. 60Hz). */
	struct trinitywm_output *output = wl_container_of(listener, output, frame);
	struct wlr_scene *scene = output->server->scene;

	struct wlr_scene_output *scene_output = wlr_scene_get_scene_output(
		scene, output->wlr_output);

	/* Render the scene if needed and commit the output */
	wlr_scene_output_commit(scene_output, NULL);

	struct timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	wlr_scene_output_send_frame_done(scene_output, &now);
}

static void output_request_state(struct wl_listener *listener, void *data) {
	/* This function is called when the backend requests a new state for
	 * the output. For example, Wayland and X11 backends request a new mode
	 * when the output window is resized. */
	struct trinitywm_output *output = wl_container_of(listener, output, request_state);
	const struct wlr_output_event_request_state *event = data;
	wlr_output_commit_state(output->wlr_output, event->state);
}

/* Whether the middle of this frame's top edge, and its own middle, are on
 * some screen. */
static bool on_a_screen(struct wlr_output_layout *layout, struct place_box b) {
	double x = b.x + b.width / 2.0;
	return wlr_output_layout_output_at(layout, x, b.y + b.height / 2.0) &&
		wlr_output_layout_output_at(layout, x, b.y + 1);
}

/* After a monitor goes away, moves or changes size, bring back windows left
 * off every screen, or with their titlebar off it, and refit maximised and
 * fullscreen ones. Iconified windows too, so they come back in reach. */
static void rescue_views(struct trinitywm_server *server) {
	struct wlr_output_layout *layout = server->output_layout;
	if (wl_list_empty(&layout->outputs)) {
		return;
	}
	struct view *view;
	wl_list_for_each(view, &server->views, link) {
		struct frame *f = view->frame;
		if (!view->mapped || f->view != view) {
			continue;
		}
		struct wlr_box a = output_area(view);
		struct place_box area = { a.x, a.y, a.width, a.height };
		if (!f->maximized && !f->fullscreen) {
			struct place_box fb = frame_place_box(view);
			if (!on_a_screen(layout, fb)) {
				fb = place_keep_visible(fb, area, true);
				frame_set_position(f, fb.x, fb.y);
			}
			continue;
		}
		/* The box it goes back to, with the frame it will have then. */
		struct wlr_box *r = &f->restore;
		struct theme_box b = f->decorated ? f->theme->border :
			(struct theme_box){0};
		struct place_box rb = { r->x - b.left, r->y - b.top,
			r->width + b.left + b.right, r->height + b.top + b.bottom };
		if (!on_a_screen(layout, rb)) {
			rb = place_keep_visible(rb, area, true);
			r->x = rb.x + b.left;
			r->y = rb.y + b.top;
		}
		apply_geometry(view);
	}
}

static void layout_change(struct wl_listener *listener, void *data) {
	struct trinitywm_server *server =
		wl_container_of(listener, server, layout_change);
	rescue_views(server);
}

static void output_destroy(struct wl_listener *listener, void *data) {
	struct trinitywm_output *output = wl_container_of(listener, output, destroy);

	wl_list_remove(&output->frame.link);
	wl_list_remove(&output->request_state.link);
	wl_list_remove(&output->destroy.link);
	wl_list_remove(&output->link);
	struct trinitywm_server *server = output->server;
	free(output);
	update_frame_scales(server);
}

static void server_new_output(struct wl_listener *listener, void *data) {
	/* This event is raised by the backend when a new output (aka a display or
	 * monitor) becomes available. */
	struct trinitywm_server *server =
		wl_container_of(listener, server, new_output);
	struct wlr_output *wlr_output = data;

	/* Configures the output created by the backend to use our allocator
	 * and our renderer. Must be done once, before commiting the output */
	wlr_output_init_render(wlr_output, server->allocator, server->renderer);

	/* The output may be disabled, switch it on. */
	struct wlr_output_state state;
	wlr_output_state_init(&state);
	wlr_output_state_set_enabled(&state, true);

	/* Some backends don't have modes. DRM+KMS does, and we need to set a mode
	 * before we can use the output. The mode is a tuple of (width, height,
	 * refresh rate), and each monitor supports only a specific set of modes. We
	 * just pick the monitor's preferred mode, a more sophisticated compositor
	 * would let the user configure it. */
	struct wlr_output_mode *mode = wlr_output_preferred_mode(wlr_output);
	if (mode != NULL) {
		wlr_output_state_set_mode(&state, mode);
	}

	/* Atomically applies the new output state. */
	wlr_output_commit_state(wlr_output, &state);
	wlr_output_state_finish(&state);

	/* Allocates and configures our state for this output */
	struct trinitywm_output *output = calloc(1, sizeof(*output));
	output->wlr_output = wlr_output;
	output->server = server;

	/* Sets up a listener for the frame event. */
	output->frame.notify = output_frame;
	wl_signal_add(&wlr_output->events.frame, &output->frame);

	/* Sets up a listener for the state request event. */
	output->request_state.notify = output_request_state;
	wl_signal_add(&wlr_output->events.request_state, &output->request_state);

	/* Sets up a listener for the destroy event. */
	output->destroy.notify = output_destroy;
	wl_signal_add(&wlr_output->events.destroy, &output->destroy);

	wl_list_insert(&server->outputs, &output->link);

	/* Adds this to the output layout. The add_auto function arranges outputs
	 * from left-to-right in the order they appear. A more sophisticated
	 * compositor would let the user configure the arrangement of outputs in the
	 * layout.
	 *
	 * The output layout utility automatically adds a wl_output global to the
	 * display, which Wayland clients can see to find out information about the
	 * output (such as DPI, scale factor, manufacturer, etc).
	 */
	struct wlr_output_layout_output *l_output = wlr_output_layout_add_auto(server->output_layout,
		wlr_output);
	struct wlr_scene_output *scene_output = wlr_scene_output_create(server->scene, wlr_output);
	wlr_scene_output_layout_add_output(server->scene_layout, l_output, scene_output);
	update_frame_scales(server);
}

static void begin_interactive(struct view *view,
		enum trinitywm_cursor_mode mode, uint32_t edges) {
	/* This function sets up an interactive move or resize operation, where the
	 * compositor stops propegating pointer events to clients and instead
	 * consumes them itself, to move or resize windows. */
	struct trinitywm_server *server = view->server;
	struct wlr_surface *focused_surface =
		server->seat->pointer_state.focused_surface;
	if (focused_surface == NULL || view->impl->surface(view) !=
			wlr_surface_get_root_surface(focused_surface)) {
		/* Deny move/resize requests from unfocused clients. */
		return;
	}
	start_grab(view, mode, edges);
}

/* Dragging a maximised side unmaximises that way only; end_grab
 * maximises it again if it is dragged back. */
static void grab_unmaximize(struct view *view, uint32_t edges) {
	struct frame *f = view->frame;
	unsigned dragged =
		(edges & (WLR_EDGE_LEFT | WLR_EDGE_RIGHT) ?
			FRAME_MAX_HORIZONTAL : 0) |
		(edges & (WLR_EDGE_TOP | WLR_EDGE_BOTTOM) ?
			FRAME_MAX_VERTICAL : 0);
	dragged &= f->maximized;
	if (dragged) {
		view->server->grab_max |= dragged;
		f->maximized &= ~dragged;
		view->impl->set_maximized(view,
			f->maximized & FRAME_MAX_HORIZONTAL,
			f->maximized & FRAME_MAX_VERTICAL);
		frame_update_buttons(f);
	}
}

static void start_grab(struct view *view, enum trinitywm_cursor_mode mode,
		uint32_t edges) {
	struct trinitywm_server *server = view->server;
	struct frame *f = view->frame;
	if (mode == TINYWL_CURSOR_GROUP) {
		/* The tab itself is dragged; it is dropped in end_press. */
		server->grabbed_view = view;
		server->cursor_mode = mode;
		wlr_cursor_set_xcursor(server->cursor, server->cursor_mgr, "grabbing");
		return;
	}
	view = f->view;
	if (f->fullscreen) {
		return;
	}
	server->grab_max = 0;
	frame_get_position(f, &server->grab_orig.x, &server->grab_orig.y);
	view->impl->get_target_size(view, &server->grab_orig.width,
		&server->grab_orig.height);
	server->grab_orig.maximized = f->maximized;
	server->grab_orig.restore = f->restore;
	if (mode == TINYWL_CURSOR_MOVE && f->maximized) {
		/* Moving a maximised window restores it under the pointer: at the
		 * same place across it, and with its top where it was. */
		struct wlr_box cur = view_box(view);
		struct wlr_box *r = &f->restore;
		if (server->grab_keys) {
			/* From the keyboard it goes back to where it was. */
		} else if (f->maximized & FRAME_MAX_HORIZONTAL) {
			double across = cur.width > 0 ?
				(server->cursor->x - cur.x) / cur.width : 0.5;
			r->x = server->cursor->x - across * r->width;
		}
		if ((f->maximized & FRAME_MAX_VERTICAL) && !server->grab_keys) {
			r->y = cur.y;
		}
		view_maximize(view, 0);
	} else if (mode == TINYWL_CURSOR_RESIZE) {
		if (f->shaded) {
			/* A shaded window only gets wider or narrower. */
			edges &= WLR_EDGE_LEFT | WLR_EDGE_RIGHT;
			if (!edges && !server->grab_keys) {
				return;
			}
		}
		grab_unmaximize(view, edges);
	}
	server->grabbed_view = view;
	server->cursor_mode = mode;

	if (mode == TINYWL_CURSOR_MOVE) {
		int x, y;
		frame_get_position(view->frame, &x, &y);
		server->grab_x = server->cursor->x - x;
		server->grab_y = server->cursor->y - y;
	} else {
		struct wlr_box box = view_box(view);
		double border_x = box.x + ((edges & WLR_EDGE_RIGHT) ? box.width : 0);
		double border_y = box.y + ((edges & WLR_EDGE_BOTTOM) ? box.height : 0);
		server->grab_x = server->cursor->x - border_x;
		server->grab_y = server->cursor->y - border_y;
		server->grab_geobox = box;
		server->resize_edges = edges;
	}
}

/* The largest scale of any output, so frames stay sharp on all of them. */
static double frame_scale(struct trinitywm_server *server) {
	double scale = 1;
	struct trinitywm_output *output;
	wl_list_for_each(output, &server->outputs, link) {
		if (output->wlr_output->scale > scale) {
			scale = output->wlr_output->scale;
		}
	}
	return scale;
}

static void update_frame_scales(struct trinitywm_server *server) {
	double scale = frame_scale(server);
	struct view *view;
	wl_list_for_each(view, &server->views, link) {
		frame_set_scale(view->frame, scale);
	}
}

/* ---- xdg-shell windows ------------------------------------------------- */

static struct wlr_surface *xdg_view_surface(struct view *view) {
	struct xdg_view *xv = wl_container_of(view, xv, view);
	return xv->xdg_toplevel->base->surface;
}

static void xdg_view_get_geometry(struct view *view, struct wlr_box *box) {
	struct xdg_view *xv = wl_container_of(view, xv, view);
	wlr_xdg_surface_get_geometry(xv->xdg_toplevel->base, box);
}

static void xdg_view_get_size_limits(struct view *view, int *min_width,
		int *min_height, int *max_width, int *max_height) {
	struct xdg_view *xv = wl_container_of(view, xv, view);
	struct wlr_xdg_toplevel_state *cur = &xv->xdg_toplevel->current;
	*min_width = cur->min_width;
	*min_height = cur->min_height;
	*max_width = cur->max_width;
	*max_height = cur->max_height;
}

static void xdg_view_get_target_size(struct view *view, int *width,
		int *height) {
	struct xdg_view *xv = wl_container_of(view, xv, view);
	struct wlr_xdg_surface *base = xv->xdg_toplevel->base;
	const struct wlr_xdg_toplevel_configure *c = &xv->xdg_toplevel->scheduled;
	bool pending = base->configure_idle || !wl_list_empty(&base->configure_list);
	if (pending && c->width > 0 && c->height > 0) {
		*width = c->width;
		*height = c->height;
	} else {
		struct wlr_box geo;
		wlr_xdg_surface_get_geometry(base, &geo);
		*width = geo.width;
		*height = geo.height;
	}
}

static const char *xdg_view_get_app_id(struct view *view) {
	struct xdg_view *xv = wl_container_of(view, xv, view);
	return xv->xdg_toplevel->app_id;
}

static const char *xdg_view_get_title(struct view *view) {
	struct xdg_view *xv = wl_container_of(view, xv, view);
	return xv->xdg_toplevel->title;
}

static void xdg_view_set_size(struct view *view, int width, int height) {
	struct xdg_view *xv = wl_container_of(view, xv, view);
	wlr_xdg_toplevel_set_size(xv->xdg_toplevel, width, height);
}

static void xdg_view_set_activated(struct view *view, bool activated) {
	struct xdg_view *xv = wl_container_of(view, xv, view);
	wlr_xdg_toplevel_set_activated(xv->xdg_toplevel, activated);
}

/* Maximised one way only, the app is told it is tiled on those two
 * sides, if it is new enough to know about tiling. */
static void xdg_view_set_maximized(struct view *view, bool horizontal,
		bool vertical) {
	struct xdg_view *xv = wl_container_of(view, xv, view);
	wlr_xdg_toplevel_set_maximized(xv->xdg_toplevel, horizontal && vertical);
	if (wl_resource_get_version(xv->xdg_toplevel->resource) >=
			XDG_TOPLEVEL_STATE_TILED_LEFT_SINCE_VERSION) {
		uint32_t edges = 0;
		if (horizontal != vertical) {
			edges = horizontal ? WLR_EDGE_LEFT | WLR_EDGE_RIGHT :
				WLR_EDGE_TOP | WLR_EDGE_BOTTOM;
		}
		wlr_xdg_toplevel_set_tiled(xv->xdg_toplevel, edges);
	}
}

static void xdg_view_set_fullscreen(struct view *view, bool fullscreen) {
	struct xdg_view *xv = wl_container_of(view, xv, view);
	wlr_xdg_toplevel_set_fullscreen(xv->xdg_toplevel, fullscreen);
}

static void xdg_view_close(struct view *view) {
	struct xdg_view *xv = wl_container_of(view, xv, view);
	wlr_xdg_toplevel_send_close(xv->xdg_toplevel);
}

static const struct view_impl xdg_view_impl = {
	.surface = xdg_view_surface,
	.get_geometry = xdg_view_get_geometry,
	.get_size_limits = xdg_view_get_size_limits,
	.get_target_size = xdg_view_get_target_size,
	.get_title = xdg_view_get_title,
	.get_app_id = xdg_view_get_app_id,
	.set_size = xdg_view_set_size,
	.set_activated = xdg_view_set_activated,
	.set_maximized = xdg_view_set_maximized,
	.set_fullscreen = xdg_view_set_fullscreen,
	.close = xdg_view_close,
};

/*
 * Decorations. A Wayland app normally draws its own titlebar ("client-side
 * decorations"). Two protocols let it ask the compositor to draw one
 * instead: xdg-decoration, and KDE's older server-decoration, which some
 * GTK3 and Qt apps still use. TrinityWM prefers to draw the frame, but an app
 * that insists on its own titlebar, or never asks, gets no frame: never two
 * titlebars.
 */
static void xdg_view_update_decoration(struct xdg_view *xv) {
	bool decorated = false;
	int rule = xv->view.rule_decor;
	if (xv->decoration) {
		/* With xdg-decoration the compositor decides. We say server-side
		 * unless the app asked for client-side and no rule says Decor = yes.
		 * A configure may only be sent once the surface has made its first
		 * commit. */
		enum wlr_xdg_toplevel_decoration_v1_mode mode = rule != 1 &&
			xv->decoration->requested_mode ==
				WLR_XDG_TOPLEVEL_DECORATION_V1_MODE_CLIENT_SIDE ?
			WLR_XDG_TOPLEVEL_DECORATION_V1_MODE_CLIENT_SIDE :
			WLR_XDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE;
		if (xv->xdg_toplevel->base->initialized) {
			wlr_xdg_toplevel_decoration_v1_set_mode(xv->decoration, mode);
		}
		decorated = mode == WLR_XDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE;
	} else if (xv->kde_decoration) {
		decorated = xv->kde_decoration->mode ==
			WLR_SERVER_DECORATION_MANAGER_MODE_SERVER;
	}
	if (rule >= 0) {
		decorated = rule; /* Decor = no: server-side, but no frame */
	}
	xv->view.decorated = decorated;
	frame_update_decorated(xv->view.frame);
}

static void xdg_decoration_request_mode(struct wl_listener *listener, void *data) {
	struct xdg_view *xv = wl_container_of(listener, xv, decoration_request_mode);
	xdg_view_update_decoration(xv);
}

static void xdg_decoration_destroy(struct wl_listener *listener, void *data) {
	struct xdg_view *xv = wl_container_of(listener, xv, decoration_destroy);
	wl_list_remove(&xv->decoration_request_mode.link);
	wl_list_remove(&xv->decoration_destroy.link);
	xv->decoration = NULL;
	xdg_view_update_decoration(xv);
}

static void kde_decoration_mode(struct wl_listener *listener, void *data) {
	struct xdg_view *xv = wl_container_of(listener, xv, kde_decoration_mode);
	xdg_view_update_decoration(xv);
}

static void kde_decoration_destroy(struct wl_listener *listener, void *data) {
	struct xdg_view *xv = wl_container_of(listener, xv, kde_decoration_destroy);
	wl_list_remove(&xv->kde_decoration_mode.link);
	wl_list_remove(&xv->kde_decoration_destroy.link);
	xv->kde_decoration = NULL;
	xdg_view_update_decoration(xv);
}

/* The xdg_view of an xdg surface: its data is the view's content tree, which
 * sits directly in the frame's tree. */
static struct xdg_view *xdg_view_from_surface(struct wlr_xdg_surface *surface) {
	if (surface == NULL || surface->role != WLR_XDG_SURFACE_ROLE_TOPLEVEL ||
			surface->data == NULL) {
		return NULL;
	}
	struct wlr_scene_tree *content = surface->data;
	struct frame *frame = content->node.parent->node.data;
	struct view *view;
	wl_list_for_each(view, &frame->views, tab_link) {
		if (view->content == content) {
			struct xdg_view *xv = wl_container_of(view, xv, view);
			return xv;
		}
	}
	return NULL;
}

static void server_new_xdg_decoration(struct wl_listener *listener, void *data) {
	struct wlr_xdg_toplevel_decoration_v1 *decoration = data;
	struct xdg_view *xv = xdg_view_from_surface(decoration->toplevel->base);
	if (xv == NULL || xv->decoration) {
		return;
	}
	xv->decoration = decoration;
	xv->decoration_request_mode.notify = xdg_decoration_request_mode;
	wl_signal_add(&decoration->events.request_mode, &xv->decoration_request_mode);
	xv->decoration_destroy.notify = xdg_decoration_destroy;
	wl_signal_add(&decoration->events.destroy, &xv->decoration_destroy);
	xdg_view_update_decoration(xv);
}

/* Whether to grant an activation request. The token must come from a real
 * input event, from the app that has focus or one in the same family as the
 * window, so an app can't take focus on its own. Refused, the window asks
 * for attention instead. (Openbox's focus-stealing rules, adapted.) */
static bool activation_allowed(struct view *view,
		struct wlr_xdg_activation_token_v1 *token) {
	struct view *focused = focused_view(view->server);
	if (focused == NULL) {
		return true;
	}
	if (token->seat == NULL) {
		return false;
	}
	if (view_root(view) == view_root(focused)) {
		return true;
	}
	if (token->surface == NULL) {
		return false;
	}
	struct wlr_surface *fs = focused->impl->surface(focused);
	return wl_resource_get_client(token->surface->resource) ==
		wl_resource_get_client(fs->resource);
}

static void server_request_activate(struct wl_listener *listener,
		void *data) {
	struct trinitywm_server *server =
		wl_container_of(listener, server, request_activate);
	struct wlr_xdg_activation_v1_request_activate_event *event = data;
	struct xdg_view *xv = xdg_view_from_surface(
		wlr_xdg_surface_try_from_wlr_surface(event->surface));
	if (xv == NULL || !xv->view.mapped) {
		return;
	}
	struct view *view = &xv->view;
	if (view == focused_view(server)) {
		return;
	}
	if (!(view->rule_deny & RULE_DENY_ACTIVATE) &&
			activation_allowed(view, event->token)) {
		focus_raise(view);
	} else {
		frame_set_attention(view->frame, true);
	}
}

static void server_new_kde_decoration(struct wl_listener *listener, void *data) {
	struct wlr_server_decoration *decoration = data;
	struct xdg_view *xv = xdg_view_from_surface(
		wlr_xdg_surface_try_from_wlr_surface(decoration->surface));
	if (xv == NULL || xv->kde_decoration) {
		return;
	}
	xv->kde_decoration = decoration;
	xv->kde_decoration_mode.notify = kde_decoration_mode;
	wl_signal_add(&decoration->events.mode, &xv->kde_decoration_mode);
	xv->kde_decoration_destroy.notify = kde_decoration_destroy;
	wl_signal_add(&decoration->events.destroy, &xv->kde_decoration_destroy);
	xdg_view_update_decoration(xv);
}

/* Whether a new window takes focus: its rule, else FocusNewChild for a
 * dialog of the focused window, else FocusNew. */
static bool new_takes_focus(struct xdg_view *xv, const struct rule_props *rp) {
	if (rp->focus >= 0) {
		return rp->focus;
	}
	struct wlr_xdg_toplevel *parent = xv->xdg_toplevel->parent;
	struct xdg_view *pv = parent ? xdg_view_from_surface(parent->base) : NULL;
	struct view *focused = focused_view(xv->view.server);
	if (pv && focused == &pv->view) {
		return xv->view.server->settings.focus_new_child;
	}
	return xv->view.server->settings.focus_new;
}

static void xdg_toplevel_map(struct wl_listener *listener, void *data) {
	/* Called when the surface is mapped, or ready to display on-screen. */
	struct xdg_view *xv = wl_container_of(listener, xv, map);
	struct view *view = &xv->view;
	struct trinitywm_server *server = view->server;
	cycle_end(server);

	update_shown_title(view);
	struct rule_props rp;
	rules_match(&server->settings.rules, view->impl->get_app_id(view),
		view->impl->get_title(view), RULE_ON_NEW,
		xv->xdg_toplevel->parent != NULL, &rp);
	bool take_focus = new_takes_focus(xv, &rp);
	/* A tagged frame takes new windows as tabs, and so does the frame of
	 * a window in the same Group. */
	struct frame *join = server->tagged != view->frame ? server->tagged : NULL;
	if (join) {
		take_focus = rp.focus != 0;
	}
	if (rp.group) {
		free(view->group);
		view->group = strdup(rp.group);
		struct view *other = group_member(view, rp.group);
		if (!join && other) {
			join = other->frame;
		}
	}
	if (join) {
		view->mapped = true;
		move_to_frame(view, join, NULL);
		/* The frame keeps its own place and state. */
		apply_window_rules(view, &rp);
		if (take_focus) {
			focus_raise(view);
		} else {
			wl_list_remove(&view->link);
			wl_list_insert(server->views.prev, &view->link);
		}
		return;
	}

	view->mapped = true;
	view->frame->iconified = false;
	wlr_scene_node_set_enabled(&view->frame->tree->node, true);
	frame_set_scale(view->frame, frame_scale(server));
	frame_set_dialog(view);
	frame_update(view->frame);
	place_new_view(view, &rp);
	/* States the app asked for before it was shown. */
	if (xv->xdg_toplevel->requested.fullscreen) {
		view_set_fullscreen(view, true);
	}
	if (xv->xdg_toplevel->requested.maximized) {
		view_maximize(view, FRAME_MAX_HORIZONTAL | FRAME_MAX_VERTICAL);
	}
	/* Rules win over what the app asked for. */
	apply_rules(view, &rp);
	struct view *focused = focused_view(server);
	if (!take_focus && focused) {
		/* Behind the focused window in the focus order, and just under
		 * it on screen when they share a layer. */
		wl_list_remove(&view->link);
		wl_list_insert(&focused->link, &view->link);
		struct wlr_scene_node *n = &view->frame->tree->node,
			*on = &focused->frame->tree->node;
		if (n->parent == on->parent) {
			wlr_scene_node_place_below(n, on);
		}
	} else {
		/* focus_view puts it at the front of the list, after unfocusing
		 * the window that was there. */
		focus_raise(view);
	}
	if (rp.iconified == 1) {
		view_iconify(view);
	}
}

static void xdg_toplevel_unmap(struct wl_listener *listener, void *data) {
	/* Called when the surface is unmapped, and should no longer be shown. */
	struct xdg_view *xv = wl_container_of(listener, xv, unmap);
	struct view *view = &xv->view;
	struct trinitywm_server *server = view->server;

	cycle_end(server);
	/* Reset the cursor mode if the grabbed view was unmapped. */
	if (view == server->grabbed_view) {
		reset_cursor_mode(server);
	}

	view->mapped = false;
	forget_buttons(server, view->frame);
	if (server->press.view == view) {
		server->press.view = NULL;
		server->press.dragged = true; /* no Click on what is gone */
	}
	if (server->last_click.view == view) {
		server->last_click.button = 0;
	}
	if (server->hover_view == view) {
		server->hover_known = false;
		server->hover_view = NULL;
	}
	if (server->enter_pending == view) {
		server->enter_pending = NULL;
		wl_event_source_timer_update(server->enter_timer, 0);
	}
	bool was_focused = focused_view(server) == view;
	wl_list_remove(&view->link);
	wl_list_init(&view->link);
	view->marked = false;
	struct frame *f = view->frame;
	if (frame_count_views(f) > 1) {
		/* Out of the tabs, into a hidden frame of its own until it is
		 * shown again. */
		struct frame *own = new_frame(server, FRAME_LAYER_NORMAL, NULL,
			f->base);
		take_tab_out(view);
		frame_add_view(own, view, NULL);
	} else if (server->tagged == f) {
		server->tagged = NULL;
		f->tagged = false;
	}
	/* Its frame, hidden until it is shown again. */
	wlr_scene_node_set_enabled(&view->frame->tree->node, false);

	if (was_focused) {
		focus_fallback(server);
	}
}

static void xdg_toplevel_commit(struct wl_listener *listener, void *data) {
	/* Called every time the app commits a new state, such as a new size. */
	struct xdg_view *xv = wl_container_of(listener, xv, commit);
	if (xv->xdg_toplevel->base->initial_commit && xv->decoration) {
		/* Now that a configure may be sent, answer its decoration request. */
		xdg_view_update_decoration(xv);
	}
	frame_update(xv->view.frame);
}

static void xdg_toplevel_destroy(struct wl_listener *listener, void *data) {
	/* Called when the xdg_toplevel is destroyed. */
	struct xdg_view *xv = wl_container_of(listener, xv, destroy);

	wl_list_remove(&xv->map.link);
	wl_list_remove(&xv->unmap.link);
	wl_list_remove(&xv->commit.link);
	wl_list_remove(&xv->destroy.link);
	wl_list_remove(&xv->request_move.link);
	wl_list_remove(&xv->request_resize.link);
	wl_list_remove(&xv->request_maximize.link);
	wl_list_remove(&xv->request_fullscreen.link);
	wl_list_remove(&xv->request_minimize.link);
	wl_list_remove(&xv->set_title.link);
	/* The decoration objects may outlive the window: stop listening. */
	if (xv->decoration) {
		wl_list_remove(&xv->decoration_request_mode.link);
		wl_list_remove(&xv->decoration_destroy.link);
	}
	if (xv->kde_decoration) {
		wl_list_remove(&xv->kde_decoration_mode.link);
		wl_list_remove(&xv->kde_decoration_destroy.link);
	}
	wl_list_remove(&xv->view.link);

	struct frame *f = xv->view.frame;
	if (frame_count_views(f) > 1) {
		take_tab_out(&xv->view);
	} else {
		destroy_frame(xv->view.server, f);
	}
	free(xv->view.group);
	free(xv->view.shown_title);
	free(xv);
}

static void xdg_toplevel_request_move(
		struct wl_listener *listener, void *data) {
	/* This event is raised when a client would like to begin an interactive
	 * move, typically because the user clicked on their client-side
	 * decorations. Note that a more sophisticated compositor should check the
	 * provided serial against a list of button press serials sent to this
	 * client, to prevent the client from requesting this whenever they want. */
	struct xdg_view *xv = wl_container_of(listener, xv, request_move);
	if (xv->view.rule_deny & RULE_DENY_MOVE) {
		return;
	}
	begin_interactive(&xv->view, TINYWL_CURSOR_MOVE, 0);
}

static void xdg_toplevel_request_resize(
		struct wl_listener *listener, void *data) {
	/* This event is raised when a client would like to begin an interactive
	 * resize, typically because the user clicked on their client-side
	 * decorations. Note that a more sophisticated compositor should check the
	 * provided serial against a list of button press serials sent to this
	 * client, to prevent the client from requesting this whenever they want. */
	struct wlr_xdg_toplevel_resize_event *event = data;
	struct xdg_view *xv = wl_container_of(listener, xv, request_resize);
	if (xv->view.rule_deny & RULE_DENY_RESIZE) {
		return;
	}
	begin_interactive(&xv->view, TINYWL_CURSOR_RESIZE, event->edges);
}

static void xdg_toplevel_request_maximize(
		struct wl_listener *listener, void *data) {
	/* This event is raised when a client would like to maximize itself,
	 * typically because the user clicked on the maximize button on
	 * client-side decorations. TrinityWM doesn't support maximization yet, but
	 * to conform to xdg-shell protocol we still must send a configure.
	 * wlr_xdg_surface_schedule_configure() is used to send an empty reply. */
	struct xdg_view *xv = wl_container_of(listener, xv, request_maximize);
	if (xv->view.mapped && !(xv->view.rule_deny & RULE_DENY_MAXIMIZE)) {
		view_maximize(&xv->view, xv->xdg_toplevel->requested.maximized ?
			FRAME_MAX_HORIZONTAL | FRAME_MAX_VERTICAL : 0);
	}
	/* Before it is shown, the request is kept and applied at map. Either
	 * way the protocol wants an answer. */
	if (xv->xdg_toplevel->base->initialized) {
		wlr_xdg_surface_schedule_configure(xv->xdg_toplevel->base);
	}
}

static void xdg_toplevel_request_fullscreen(
		struct wl_listener *listener, void *data) {
	/* Just as with request_maximize, we must send a configure here. */
	struct xdg_view *xv = wl_container_of(listener, xv, request_fullscreen);
	if (xv->view.mapped && !(xv->view.rule_deny & RULE_DENY_FULLSCREEN)) {
		view_set_fullscreen(&xv->view,
			xv->xdg_toplevel->requested.fullscreen);
	}
	if (xv->xdg_toplevel->base->initialized) {
		wlr_xdg_surface_schedule_configure(xv->xdg_toplevel->base);
	}
}

static void xdg_toplevel_request_minimize(
		struct wl_listener *listener, void *data) {
	struct xdg_view *xv = wl_container_of(listener, xv, request_minimize);
	if (!(xv->view.rule_deny & RULE_DENY_ICONIFY)) {
		view_iconify(&xv->view);
	}
}

static void xdg_toplevel_set_title(struct wl_listener *listener, void *data) {
	/* The app changed its title: redraw the frame with the new one. */
	struct xdg_view *xv = wl_container_of(listener, xv, set_title);
	update_shown_title(&xv->view);
	frame_update(xv->view.frame);
}

/* An app's popup, such as a menu, and its listeners. */
struct xdg_popup {
	struct trinitywm_server *server;
	struct wlr_xdg_popup *wlr_popup;
	struct wl_listener reposition;
	struct wl_listener destroy;
};

/* Keep a popup on the monitor it opens on, flipping, sliding or shrinking
 * it as the app allows. */
static void popup_unconstrain(struct xdg_popup *popup) {
	struct wlr_output_layout *layout = popup->server->output_layout;
	struct wlr_xdg_popup *wp = popup->wlr_popup;
	/* Up through any parent menus to the window. */
	struct wlr_xdg_surface *top = wp->base;
	while (top && top->role == WLR_XDG_SURFACE_ROLE_POPUP) {
		top = top->popup->parent ?
			wlr_xdg_surface_try_from_wlr_surface(top->popup->parent) : NULL;
	}
	struct xdg_view *xv = top && top->role == WLR_XDG_SURFACE_ROLE_TOPLEVEL ?
		xdg_view_from_surface(top) : NULL;
	if (!xv) {
		return;
	}
	/* Where the window's surface starts, in layout coordinates. */
	struct wlr_box box = view_box(&xv->view), geo;
	xv->view.impl->get_geometry(&xv->view, &geo);
	int left = box.x - geo.x, top_edge = box.y - geo.y;
	/* The monitor with what the popup belongs to, such as a menu button. */
	const struct wlr_box *anchor = &wp->scheduled.rules.anchor_rect;
	int ax, ay;
	wlr_xdg_popup_get_toplevel_coords(wp, anchor->x + anchor->width / 2,
		anchor->y + anchor->height / 2, &ax, &ay);
	double x, y;
	wlr_output_layout_closest_point(layout, NULL, left + ax, top_edge + ay,
		&x, &y);
	struct wlr_box area = output_box(popup->server,
		wlr_output_layout_output_at(layout, x, y));
	if (area.width <= 0 || area.height <= 0) {
		return;
	}
	area.x -= left;
	area.y -= top_edge;
	wlr_xdg_popup_unconstrain_from_box(wp, &area);
}

static void popup_reposition(struct wl_listener *listener, void *data) {
	struct xdg_popup *popup = wl_container_of(listener, popup, reposition);
	popup_unconstrain(popup);
}

static void popup_handle_destroy(struct wl_listener *listener, void *data) {
	struct xdg_popup *popup = wl_container_of(listener, popup, destroy);
	wl_list_remove(&popup->reposition.link);
	wl_list_remove(&popup->destroy.link);
	free(popup);
}

static void server_new_xdg_surface(struct wl_listener *listener, void *data) {
	/* This event is raised when wlr_xdg_shell receives a new xdg surface from a
	 * client, either a toplevel (application window) or popup. */
	struct trinitywm_server *server =
		wl_container_of(listener, server, new_xdg_surface);
	struct wlr_xdg_surface *xdg_surface = data;

	/* We must add xdg popups to the scene graph so they get rendered. The
	 * wlroots scene graph provides a helper for this, but to use it we must
	 * provide the proper parent scene node of the xdg popup. To enable this,
	 * we always set the user data field of xdg_surfaces to the corresponding
	 * scene node. A popup's position is relative to its parent, so it opens
	 * in the right place whether or not the window has a frame. */
	if (xdg_surface->role == WLR_XDG_SURFACE_ROLE_POPUP) {
		struct wlr_xdg_surface *parent =
			wlr_xdg_surface_try_from_wlr_surface(xdg_surface->popup->parent);
		assert(parent != NULL);
		struct wlr_scene_tree *parent_tree = parent->data;
		xdg_surface->data = wlr_scene_xdg_surface_create(
			parent_tree, xdg_surface);
		struct xdg_popup *popup = calloc(1, sizeof(*popup));
		popup->server = server;
		popup->wlr_popup = xdg_surface->popup;
		popup->reposition.notify = popup_reposition;
		wl_signal_add(&xdg_surface->popup->events.reposition,
			&popup->reposition);
		popup->destroy.notify = popup_handle_destroy;
		wl_signal_add(&xdg_surface->events.destroy, &popup->destroy);
		popup_unconstrain(popup);
		return;
	}
	assert(xdg_surface->role == WLR_XDG_SURFACE_ROLE_TOPLEVEL);

	/* Allocate an xdg_view for this surface, inside a new frame. The frame
	 * starts undecorated: the app gets a frame only if it asks for one. */
	struct xdg_view *xv = calloc(1, sizeof(*xv));
	struct view *view = &xv->view;
	view->impl = &xdg_view_impl;
	view->rule_decor = -1;
	view->rule_allowed = RULE_ACT_ALL;
	view->opacity_focused = view->opacity_unfocused = 1;
	view->server = server;
	view->id = ++server->last_view_id;
	wl_list_init(&view->link);
	xv->xdg_toplevel = xdg_surface->toplevel;
	struct frame *frame = new_frame(server, FRAME_LAYER_NORMAL, view,
		server->theme);
	view->content = wlr_scene_xdg_surface_create(frame->tree, xdg_surface);
	xdg_surface->data = view->content;

	/* Listen to the various events it can emit */
	xv->map.notify = xdg_toplevel_map;
	wl_signal_add(&xdg_surface->surface->events.map, &xv->map);
	xv->unmap.notify = xdg_toplevel_unmap;
	wl_signal_add(&xdg_surface->surface->events.unmap, &xv->unmap);
	xv->commit.notify = xdg_toplevel_commit;
	wl_signal_add(&xdg_surface->surface->events.commit, &xv->commit);
	xv->destroy.notify = xdg_toplevel_destroy;
	wl_signal_add(&xdg_surface->events.destroy, &xv->destroy);

	/* cotd */
	struct wlr_xdg_toplevel *xdg_toplevel = xdg_surface->toplevel;
	xv->request_move.notify = xdg_toplevel_request_move;
	wl_signal_add(&xdg_toplevel->events.request_move, &xv->request_move);
	xv->request_resize.notify = xdg_toplevel_request_resize;
	wl_signal_add(&xdg_toplevel->events.request_resize, &xv->request_resize);
	xv->request_maximize.notify = xdg_toplevel_request_maximize;
	wl_signal_add(&xdg_toplevel->events.request_maximize,
		&xv->request_maximize);
	xv->request_fullscreen.notify = xdg_toplevel_request_fullscreen;
	wl_signal_add(&xdg_toplevel->events.request_fullscreen,
		&xv->request_fullscreen);
	xv->request_minimize.notify = xdg_toplevel_request_minimize;
	wl_signal_add(&xdg_toplevel->events.request_minimize,
		&xv->request_minimize);
	xv->set_title.notify = xdg_toplevel_set_title;
	wl_signal_add(&xdg_toplevel->events.set_title, &xv->set_title);
}

/* Log a mistake in a settings or theme file. data, if not NULL, is an int
 * that counts them. */
static void log_conf_warning(void *data, const char *name, int line,
		const char *msg) {
	if (data) {
		(*(int *)data)++;
	}
	if (line > 0) {
		wlr_log(WLR_ERROR, "%s:%d: %s", name, line, msg);
	} else {
		wlr_log(WLR_ERROR, "%s: %s", name, msg);
	}
}

/* Load the theme named in the settings: from ~/.config/trinitywm/themes/
 * first, then the themes in this source tree, then the installed ones. */
static struct theme *load_theme(const char *name, int *problems) {
	char user[4096];
	const char *xdg = getenv("XDG_CONFIG_HOME");
	const char *home = getenv("HOME");
	if (xdg && xdg[0]) {
		snprintf(user, sizeof(user), "%s/trinitywm/themes", xdg);
	} else {
		snprintf(user, sizeof(user), "%s/.config/trinitywm/themes",
			home ? home : "");
	}
	const char *dirs[] = {user, TRINITYWM_SOURCE_THEMES,
		TRINITYWM_INSTALLED_THEMES, NULL};
	struct theme *theme = theme_load(name, dirs, log_conf_warning, problems);
	wlr_log(WLR_INFO, "Theme: %s", theme->name);
	return theme;
}

/* Read the system settings, then the user's on top: path, or
 * ~/.config/trinitywm/trinitywm.conf, then the quirks file's rules. The user's file holds only what they
 * change. Missing files mean the built-in defaults. */
static void load_settings(struct settings *settings, const char *path,
		bool nested, int *problems) {
	char buf[4096];
	if (!path) {
		const char *xdg = getenv("XDG_CONFIG_HOME");
		const char *home = getenv("HOME");
		if (xdg && xdg[0]) {
			snprintf(buf, sizeof(buf), "%s/trinitywm/trinitywm.conf", xdg);
		} else {
			snprintf(buf, sizeof(buf), "%s/.config/trinitywm/trinitywm.conf",
				home ? home : "");
		}
		path = buf;
	}
	struct conf conf;
	conf_init(&conf);
	const char *system[] = {TRINITYWM_SOURCE_CONFIG,
		TRINITYWM_INSTALLED_CONFIG};
	for (size_t i = 0; i < 2; i++) {
		if (conf_add_file(&conf, system[i], log_conf_warning, problems)) {
			wlr_log(WLR_INFO, "System settings from %s", system[i]);
			break;
		}
	}
	if (conf_add_file(&conf, path, log_conf_warning, problems)) {
		wlr_log(WLR_INFO, "Settings from %s", path);
	} else {
		wlr_log(WLR_INFO, "No settings at %s", path);
	}
	/* Rules for apps that misbehave, after the user's own. */
	const char *quirks[] = {TRINITYWM_SOURCE_QUIRKS,
		TRINITYWM_INSTALLED_QUIRKS};
	for (size_t i = 0; i < 2; i++) {
		if (conf_add_file(&conf, quirks[i], log_conf_warning, problems)) {
			wlr_log(WLR_INFO, "Quirks from %s", quirks[i]);
			break;
		}
	}
	settings_load(settings, &conf, nested, path, log_conf_warning, problems);
	conf_finish(&conf);

	char mods[32];
	wlr_log(WLR_INFO, "Mod is %s (%s)",
		settings_mods_str(settings->mod, mods, sizeof(mods)),
		nested ? "nested: NestedModifier" : "Modifier");
}

/* Read the settings and theme again. If either file has a mistake, nothing
 * changes: the old settings and theme stay, and the log says why. */
static int reconfigure(struct trinitywm_server *server) {
	wlr_log(WLR_INFO, "Reconfigure");
	int problems = 0;
	struct settings settings;
	load_settings(&settings, server->config_path, server->nested, &problems);
	struct theme *theme = load_theme(settings.theme, &problems);
	if (problems > 0) {
		wlr_log(WLR_ERROR, "Reconfigure: %d mistake%s, see above; keeping "
			"the old settings and theme", problems, problems == 1 ? "" : "s");
		settings_finish(&settings);
		theme_destroy(theme);
		return problems;
	}
	cycle_end(server);
	reset_chains(server, -1);
	settings_finish(&server->settings);
	server->settings = settings;
	struct theme *old = server->theme;
	server->theme = theme;
	struct trinitywm_keyboard *keyboard;
	wl_list_for_each(keyboard, &server->keyboards, link) {
		configure_keyboard(server, keyboard->wlr_keyboard);
	}
	/* Every frame, not just those of mapped windows: a window still opening
	 * or hidden by its app must not keep the old theme. */
	struct frame *f;
	wl_list_for_each(f, &server->frames, link) {
		frame_set_theme(f, theme);
	}
	struct view *view, *tmp;
	wl_list_for_each(view, &server->views, link) {
		if (view->frame->maximized) {
			apply_geometry(view); /* the border may have changed */
		}
	}
	theme_destroy(old);
	/* Rules with ApplyOn = "Reload". A Group may move a window between
	 * frames, but not change the focus order being walked. */
	wl_list_for_each_safe(view, tmp, &server->views, link) {
		if (!view->mapped) {
			continue;
		}
		update_shown_title(view);
		frame_update(view->frame);
		struct rule_props rp;
		rules_match(&server->settings.rules, view->impl->get_app_id(view),
			view->impl->get_title(view), RULE_ON_RELOAD,
			xdg_parent(view), &rp);
		apply_rules(view, &rp);
		if (rp.iconified == 1) {
			view_iconify(view);
		} else if (rp.iconified == 0 && view->frame->iconified) {
			focus_raise(view);
		}
	}
	return 0;
}

static void idle_reconfigure(void *data) {
	struct trinitywm_server *server = data;
	server->reconfigure_pending = false;
	reconfigure(server);
}

/* Strip control characters, so a title can't break the reply's lines. */
static const char *one_line(const char *text, char *buf, size_t size) {
	size_t n = 0;
	for (; text && *text && n + 1 < size; text++) {
		buf[n++] = (unsigned char)*text < 0x20 ? ' ' : *text;
	}
	buf[n] = '\0';
	return buf;
}

/* A request from trinitywm-ctl. */
static void handle_ctl(void *data, const char *request,
		struct ctl_reply *reply) {
	struct trinitywm_server *server = data;
	while (*request == ' ') {
		request++;
	}
	const char *arg = strchr(request, ' ');
	size_t verb_len = arg ? (size_t)(arg - request) : strlen(request);
	arg = arg ? arg + 1 : "";
	if (verb_len == 6 && strncmp(request, "action", 6) == 0) {
		struct action_list list;
		char err[200];
		if (!action_list_parse(&list, arg, ACTION_IN_CTL, err, sizeof(err))) {
			ctl_printf(reply, "error: %s\n", err);
		} else {
			run_actions(server, &list, focused_view(server), -1);
			ctl_printf(reply, "ok\n");
		}
		action_list_finish(&list);
	} else if (verb_len == 6 && strncmp(request, "reload", 6) == 0) {
		int problems = reconfigure(server);
		if (problems) {
			ctl_printf(reply, "error: %d mistake%s in the settings or theme; "
				"nothing changed (see TrinityWM's log)\n", problems,
				problems == 1 ? "" : "s");
		}
	} else if (verb_len == 7 && strncmp(request, "windows", 7) == 0) {
		ctl_printf(reply, "ok\n");
		struct view *focused = focused_view(server);
		struct view *view;
		wl_list_for_each(view, &server->views, link) {
			char app_id[256], title[512], states[192] = "";
			const struct frame *f = view->frame;
			const char *names[] = {
				f->maximized == (FRAME_MAX_HORIZONTAL | FRAME_MAX_VERTICAL) ?
					"maximized" : f->maximized == FRAME_MAX_HORIZONTAL ?
					"maximizedhorizontal" : f->maximized ?
					"maximizedvertical" : NULL,
				f->fullscreen ? "fullscreen" : NULL,
				f->shaded ? "shaded" : NULL,
				f->iconified ? "iconified" : NULL,
				f->sticky ? "omnipresent" : NULL,
				f->layer == FRAME_LAYER_ABOVE ? "above" :
					f->layer == FRAME_LAYER_BELOW ? "below" : NULL,
				frame_count_views(f) > 1 ? "tabbed" : NULL,
				f->view != view ? "hiddentab" : NULL,
				view->marked ? "marked" : NULL,
				f->tagged ? "tagged" : NULL,
			};
			for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
				if (names[i]) {
					size_t n = strlen(states);
					snprintf(states + n, sizeof(states) - n, "%s%s",
						n ? "," : "", names[i]);
				}
			}
			struct wlr_box box = view_box(view);
			ctl_printf(reply, "%u\t%s\t%dx%d+%d+%d\t%s\t%s\t%s\n", view->id,
				view == focused && !f->iconified ? "focused" : "-",
				box.width, box.height, box.x, box.y,
				states[0] ? states : "-",
				one_line(view->impl->get_app_id(view), app_id, sizeof(app_id)),
				one_line(view->impl->get_title(view), title, sizeof(title)));
		}
	} else if (verb_len == 4 && strncmp(request, "help", 4) == 0) {
		ctl_printf(reply, "ok\naction LIST\nwindows\nreload\nhelp\n");
	} else {
		ctl_printf(reply, "error: unknown request \"%.*s\"; try help\n",
			(int)verb_len, request);
	}
}

/* SIGTERM and SIGINT: leave cleanly, as the Exit action does. */
static int handle_exit_signal(int signal, void *data) {
	struct trinitywm_server *server = data;
	wl_display_terminate(server->wl_display);
	return 0;
}

static int handle_sighup(int signal, void *data) {
	reconfigure(data);
	return 0;
}

int main(int argc, char *argv[]) {
	wlr_log_init(getenv("TRINITYWM_DEBUG") ? WLR_DEBUG : WLR_INFO, NULL);
	char *startup_cmd = NULL;
	char *config_path = NULL;
	const char *usage = "Usage: %s [-c settings file] [-s startup command]\n";

	int c;
	while ((c = getopt(argc, argv, "c:s:h")) != -1) {
		switch (c) {
		case 'c':
			config_path = optarg;
			break;
		case 's':
			startup_cmd = optarg;
			break;
		default:
			printf(usage, argv[0]);
			return 0;
		}
	}
	if (optind < argc) {
		printf(usage, argv[0]);
		return 0;
	}

	struct trinitywm_server server = {0};
	server.chain = -1;
	server.config_path = config_path;
	/* Nested in another desktop if wlroots will open a window in it. Only
	 * asked here: WAYLAND_DISPLAY is TrinityWM's own socket later on. */
	server.nested = getenv("WAYLAND_DISPLAY") || getenv("DISPLAY");
	load_settings(&server.settings, config_path, server.nested, NULL);
	if (!server.settings.keymap) {
		wlr_log(WLR_ERROR, "xkb has no keyboard layouts: is xkb-data "
			"installed?");
		return 1;
	}
	server.theme = load_theme(server.settings.theme, NULL);
	/* The Wayland display is managed by libwayland. It handles accepting
	 * clients from the Unix socket, manging Wayland globals, and so on. */
	server.wl_display = wl_display_create();
	/* The backend is a wlroots feature which abstracts the underlying input and
	 * output hardware. The autocreate option will choose the most suitable
	 * backend based on the current environment, such as opening an X11 window
	 * if an X11 server is running. */
	server.backend = wlr_backend_autocreate(server.wl_display,
		&server.session);
	if (server.backend == NULL) {
		wlr_log(WLR_ERROR, "failed to create wlr_backend");
		return 1;
	}

	/* Autocreates a renderer, either Pixman, GLES2 or Vulkan for us. The user
	 * can also specify a renderer using the WLR_RENDERER env var.
	 * The renderer is responsible for defining the various pixel formats it
	 * supports for shared memory, this configures that for clients. */
	server.renderer = wlr_renderer_autocreate(server.backend);
	if (server.renderer == NULL) {
		wlr_log(WLR_ERROR, "failed to create wlr_renderer");
		return 1;
	}

	wlr_renderer_init_wl_display(server.renderer, server.wl_display);

	/* Autocreates an allocator for us.
	 * The allocator is the bridge between the renderer and the backend. It
	 * handles the buffer creation, allowing wlroots to render onto the
	 * screen */
	server.allocator = wlr_allocator_autocreate(server.backend,
		server.renderer);
	if (server.allocator == NULL) {
		wlr_log(WLR_ERROR, "failed to create wlr_allocator");
		return 1;
	}

	/* This creates some hands-off wlroots interfaces. The compositor is
	 * necessary for clients to allocate surfaces, the subcompositor allows to
	 * assign the role of subsurfaces to surfaces and the data device manager
	 * handles the clipboard. Each of these wlroots interfaces has room for you
	 * to dig your fingers in and play with their behavior if you want. Note that
	 * the clients cannot set the selection directly without compositor approval,
	 * see the handling of the request_set_selection event below.*/
	wlr_compositor_create(server.wl_display, 5, server.renderer);
	wlr_subcompositor_create(server.wl_display);
	wlr_data_device_manager_create(server.wl_display);
	wlr_primary_selection_v1_device_manager_create(server.wl_display);

	/* Creates an output layout, which a wlroots utility for working with an
	 * arrangement of screens in a physical layout. */
	server.output_layout = wlr_output_layout_create();
	server.layout_change.notify = layout_change;
	wl_signal_add(&server.output_layout->events.change, &server.layout_change);

	/* Configure a listener to be notified when new outputs are available on the
	 * backend. */
	wl_list_init(&server.outputs);
	server.new_output.notify = server_new_output;
	wl_signal_add(&server.backend->events.new_output, &server.new_output);

	/* Create a scene graph. This is a wlroots abstraction that handles all
	 * rendering and damage tracking. All the compositor author needs to do
	 * is add things that should be rendered to the scene graph at the proper
	 * positions and then call wlr_scene_output_commit() to render a frame if
	 * necessary.
	 */
	server.scene = wlr_scene_create();
	server.scene_layout = wlr_scene_attach_output_layout(server.scene, server.output_layout);
	server.inhibit_mgr =
		wlr_keyboard_shortcuts_inhibit_v1_create(server.wl_display);
	server.new_inhibitor.notify = handle_new_inhibitor;
	wl_signal_add(&server.inhibit_mgr->events.new_inhibitor,
		&server.new_inhibitor);
	server.view_tree = wlr_scene_tree_create(&server.scene->tree);
	for (int i = 0; i < FRAME_LAYERS; i++) {
		server.layers[i] = wlr_scene_tree_create(server.view_tree);
	}
	server.overlay_tree = wlr_scene_tree_create(&server.scene->tree);
	server.chain_popup = popup_create(server.overlay_tree);
	server.drag_tree = wlr_scene_tree_create(&server.scene->tree);

	/* Set up xdg-shell version 3. The xdg-shell is a Wayland protocol which is
	 * used for application windows. For more detail on shells, refer to
	 * https://drewdevault.com/2018/07/29/Wayland-shells.html.
	 */
	wl_list_init(&server.views);
	wl_list_init(&server.frames);
	server.xdg_shell = wlr_xdg_shell_create(server.wl_display, 3);
	server.new_xdg_surface.notify = server_new_xdg_surface;
	wl_signal_add(&server.xdg_shell->events.new_surface,
			&server.new_xdg_surface);

	/* Offer both decoration protocols. KDE's starts every window as
	 * server-side, which GTK3 apps read as an offer to draw their frame. */
	server.xdg_decoration_mgr =
		wlr_xdg_decoration_manager_v1_create(server.wl_display);
	server.new_xdg_decoration.notify = server_new_xdg_decoration;
	wl_signal_add(&server.xdg_decoration_mgr->events.new_toplevel_decoration,
		&server.new_xdg_decoration);
	server.xdg_activation = wlr_xdg_activation_v1_create(server.wl_display);
	server.request_activate.notify = server_request_activate;
	wl_signal_add(&server.xdg_activation->events.request_activate,
		&server.request_activate);
	server.kde_decoration_mgr =
		wlr_server_decoration_manager_create(server.wl_display);
	wlr_server_decoration_manager_set_default_mode(server.kde_decoration_mgr,
		WLR_SERVER_DECORATION_MANAGER_MODE_SERVER);
	server.new_kde_decoration.notify = server_new_kde_decoration;
	wl_signal_add(&server.kde_decoration_mgr->events.new_decoration,
		&server.new_kde_decoration);

	/*
	 * Creates a cursor, which is a wlroots utility for tracking the cursor
	 * image shown on screen.
	 */
	server.cursor = wlr_cursor_create();
	wlr_cursor_attach_output_layout(server.cursor, server.output_layout);

	/* Creates an xcursor manager, another wlroots utility which loads up
	 * Xcursor themes to source cursor images from and makes sure that cursor
	 * images are available at all scale factors on the screen (necessary for
	 * HiDPI support). */
	server.cursor_mgr = wlr_xcursor_manager_create(NULL, 24);

	/*
	 * wlr_cursor *only* displays an image on screen. It does not move around
	 * when the pointer moves. However, we can attach input devices to it, and
	 * it will generate aggregate events for all of them. In these events, we
	 * can choose how we want to process them, forwarding them to clients and
	 * moving the cursor around. More detail on this process is described in
	 * https://drewdevault.com/2018/07/17/Input-handling-in-wlroots.html.
	 *
	 * And more comments are sprinkled throughout the notify functions above.
	 */
	server.cursor_mode = TINYWL_CURSOR_PASSTHROUGH;
	server.cursor_motion.notify = server_cursor_motion;
	wl_signal_add(&server.cursor->events.motion, &server.cursor_motion);
	server.cursor_motion_absolute.notify = server_cursor_motion_absolute;
	wl_signal_add(&server.cursor->events.motion_absolute,
			&server.cursor_motion_absolute);
	server.cursor_button.notify = server_cursor_button;
	wl_signal_add(&server.cursor->events.button, &server.cursor_button);
	server.cursor_axis.notify = server_cursor_axis;
	wl_signal_add(&server.cursor->events.axis, &server.cursor_axis);
	server.cursor_frame.notify = server_cursor_frame;
	wl_signal_add(&server.cursor->events.frame, &server.cursor_frame);

	/*
	 * Configures a seat, which is a single "seat" at which a user sits and
	 * operates the computer. This conceptually includes up to one keyboard,
	 * pointer, touch, and drawing tablet device. We also rig up a listener to
	 * let us know when new input devices are available on the backend.
	 */
	wl_list_init(&server.keyboards);
	server.new_input.notify = server_new_input;
	wl_signal_add(&server.backend->events.new_input, &server.new_input);
	server.seat = wlr_seat_create(server.wl_display, "seat0");
	server.request_cursor.notify = seat_request_cursor;
	wl_signal_add(&server.seat->events.request_set_cursor,
			&server.request_cursor);
	server.request_set_selection.notify = seat_request_set_selection;
	wl_signal_add(&server.seat->events.request_set_selection,
			&server.request_set_selection);
	server.request_set_primary.notify = seat_request_set_primary;
	wl_signal_add(&server.seat->events.request_set_primary_selection,
			&server.request_set_primary);
	server.request_start_drag.notify = seat_request_start_drag;
	wl_signal_add(&server.seat->events.request_start_drag,
			&server.request_start_drag);
	server.start_drag.notify = seat_start_drag;
	wl_signal_add(&server.seat->events.start_drag, &server.start_drag);
	server.drag_destroy.notify = seat_drag_destroy;
	server.pointer_grab_end.notify = seat_pointer_grab_end;
	wl_signal_add(&server.seat->events.pointer_grab_end,
			&server.pointer_grab_end);

	/* Add a Unix socket to the Wayland display. */
	const char *socket = wl_display_add_socket_auto(server.wl_display);
	if (!socket) {
		wlr_backend_destroy(server.backend);
		return 1;
	}

	/* Start the backend. This will enumerate outputs and inputs, become the DRM
	 * master, etc */
	if (!wlr_backend_start(server.backend)) {
		wlr_backend_destroy(server.backend);
		wl_display_destroy(server.wl_display);
		return 1;
	}

	/* Set the WAYLAND_DISPLAY environment variable to our socket and run the
	 * startup command if requested. */
	setenv("WAYLAND_DISPLAY", socket, true);
	server.ctl = ctl_create(wl_display_get_event_loop(server.wl_display),
		socket, handle_ctl, &server);
	if (server.ctl) {
		setenv("TRINITYWM_SOCK", ctl_path(server.ctl), true);
	}
	if (startup_cmd) {
		spawn(startup_cmd);
	}
	/* Run the Wayland event loop. This does not return until you exit the
	 * compositor. Starting the backend rigged up all of the necessary event
	 * loop configuration to listen to libinput events, DRM events, generate
	 * frame events at the refresh rate, and so on. */
	wlr_log(WLR_INFO, "Running Wayland compositor on WAYLAND_DISPLAY=%s",
			socket);
	struct wl_event_loop *loop = wl_display_get_event_loop(server.wl_display);
	struct wl_event_source *signals[] = {
		wl_event_loop_add_signal(loop, SIGHUP, handle_sighup, &server),
		wl_event_loop_add_signal(loop, SIGTERM, handle_exit_signal, &server),
		wl_event_loop_add_signal(loop, SIGINT, handle_exit_signal, &server),
	};
	server.chain_timer = wl_event_loop_add_timer(loop, chain_timeout, &server);
	server.enter_timer = wl_event_loop_add_timer(loop, enter_timeout, &server);
	server.repeat_timer = wl_event_loop_add_timer(loop, repeat_key, &server);
	server.chain_popup_timer = wl_event_loop_add_timer(loop,
		chain_popup_timeout, &server);
	wl_display_run(server.wl_display);
	reset_chains(&server, -1);
	if (server.repeat_timer) {
		wl_event_source_remove(server.repeat_timer);
	}
	if (server.chain_timer) {
		wl_event_source_remove(server.chain_timer);
	}
	if (server.enter_timer) {
		wl_event_source_remove(server.enter_timer);
	}
	if (server.chain_popup_timer) {
		wl_event_source_remove(server.chain_popup_timer);
	}
	for (size_t i = 0; i < sizeof(signals) / sizeof(signals[0]); i++) {
		if (signals[i]) {
			wl_event_source_remove(signals[i]);
		}
	}
	ctl_destroy(server.ctl);
	wl_list_remove(&server.new_inhibitor.link);
	wl_list_remove(&server.pointer_grab_end.link);
	if (server.pointer_idle) {
		wl_event_source_remove(server.pointer_idle);
	}

	/* Once wl_display_run returns, we destroy all clients then shut down the
	 * server. */
	wl_display_destroy_clients(server.wl_display);
	popup_destroy(server.chain_popup);
	wlr_scene_node_destroy(&server.scene->tree.node);
	wlr_xcursor_manager_destroy(server.cursor_mgr);
	wlr_cursor_destroy(server.cursor);
	/* The backend takes its outputs with it, so it goes before the
	 * allocator and renderer they draw with. */
	wlr_backend_destroy(server.backend);
	wlr_allocator_destroy(server.allocator);
	wlr_renderer_destroy(server.renderer);
	wlr_output_layout_destroy(server.output_layout);
	wl_display_destroy(server.wl_display);
	settings_finish(&server.settings);
	theme_destroy(server.theme);
	return 0;
}
