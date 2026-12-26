// SPDX-License-Identifier: GPL-2.0-or-later
/* Preloaded by vt.sh: TrinityWM gets a session although it runs nested, and
 * VT switches are logged instead of made. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <wlr/backend.h>
#include <wlr/backend/session.h>

static struct wlr_session fake;

struct wlr_backend *wlr_backend_autocreate(struct wl_display *display,
		struct wlr_session **session_ptr) {
	struct wlr_backend *(*real)(struct wl_display *, struct wlr_session **) =
		(struct wlr_backend *(*)(struct wl_display *, struct wlr_session **))
		dlsym(RTLD_NEXT, "wlr_backend_autocreate");
	struct wlr_backend *backend = real(display, NULL);
	if (session_ptr) {
		*session_ptr = &fake;
	}
	return backend;
}

bool wlr_session_change_vt(struct wlr_session *session, unsigned vt) {
	fprintf(stderr, "VT-SHIM: %s session, VT %u\n",
		session == &fake ? "right" : "WRONG", vt);
	return vt != 12; /* 12 fails, to see the error path */
}
