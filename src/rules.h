// SPDX-License-Identifier: GPL-2.0-or-later
/* Per-app rules, read from the Rules section:
 *
 *   Rules {
 *     "app_id=/^foot$/i" { Maximized = "yes" }
 *     "app_id=firefox title=/Private/" {
 *       Layer = "above"
 *       ApplyOn = "New Reload"
 *     }
 *   }
 *
 * The section name says which windows a rule is for: field=value terms, all
 * of which must match. A field is app_id or title. A value is plain text,
 * matched whole, or /regex/ with flags i (any case) and ! (must not match).
 * "*" matches every window.
 *
 * Title rewrites the shown title, and is looked up by rules_title each time
 * the title changes, whatever ApplyOn says.
 *
 * Every matching rule applies, in file order. A later rule overrides only
 * the properties it sets, and "default" means leave alone.
 *
 * Knows nothing about wlroots, so it can be tested alone.
 */
#ifndef TRINITYWM_RULES_H
#define TRINITYWM_RULES_H

#include <stdbool.h>
#include "conf.h"
#include "place.h"

/* When a rule applies (ApplyOn). */
enum {
	RULE_ON_NEW = 1 << 0,       /* a window opening */
	RULE_ON_TRANSIENT = 1 << 1, /* also dialogs, which are skipped otherwise */
	RULE_ON_RELOAD = 1 << 2,    /* every open window, at reload */
};

enum rule_layer { RULE_LAYER_BELOW, RULE_LAYER_NORMAL, RULE_LAYER_ABOVE };

/* Theme variants a rule can turn on (Variant), as bits. The same order as
 * enum theme_variant, which trinitywm.c checks. */
enum {
	RULE_VARIANT_URGENT, RULE_VARIANT_SHADED, RULE_VARIANT_MAXIMIZED,
	RULE_VARIANT_BORDERLESS, RULE_VARIANT_DIALOG, RULE_VARIANTS,
};

/* Requests from the app that a rule can refuse (CfgDeny), as bits. */
enum {
	RULE_DENY_MAXIMIZE = 1 << 0,
	RULE_DENY_FULLSCREEN = 1 << 1,
	RULE_DENY_ICONIFY = 1 << 2,
	RULE_DENY_ACTIVATE = 1 << 3,  /* asking for focus */
	RULE_DENY_MOVE = 1 << 4,      /* starting a move from its own titlebar */
	RULE_DENY_RESIZE = 1 << 5,
};

/* Kinds of action a rule can allow or forbid on a window (AllowedActions,
 * DisallowedActions), as bits. */
enum {
	RULE_ACT_MOVE = 1 << 0,
	RULE_ACT_RESIZE = 1 << 1,
	RULE_ACT_ICONIFY = 1 << 2,
	RULE_ACT_SHADE = 1 << 3,
	RULE_ACT_MAXIMIZE = 1 << 4,
	RULE_ACT_FULLSCREEN = 1 << 5,
	RULE_ACT_CLOSE = 1 << 6,
	RULE_ACT_LAYER = 1 << 7,
	RULE_ACT_OMNIPRESENT = 1 << 8,
	RULE_ACT_ALL = (1 << 9) - 1,
};

/* One number of a Geometry. */
struct rule_length {
	int value;
	bool percent;   /* of the usable area of the monitor */
	bool from_end;  /* a position from the right or bottom edge */
};

struct rule_geometry {
	bool has_size, has_position;
	struct rule_length width, height, x, y;
};

/* What the matching rules set. A value of -1, or NULL, means leave alone. */
struct rule_props {
	int maximized;      /* 0, or FRAME_MAX_* bits: 1 across, 2 down */
	int fullscreen;
	int iconified;
	int shaded;
	int decor;
	int focus;          /* take focus when it opens */
	int layer;          /* enum rule_layer */
	bool has_geometry;
	struct rule_geometry geometry;
	const char *group;  /* windows in one group share a frame as tabs */
	int variants;       /* RULE_VARIANT_* bits, from 1 << kind */
	int deny;           /* RULE_DENY_* bits */
	int allowed;        /* RULE_ACT_* bits */
	const char *monitor; /* a number from 1, or an output's name */
	int opacity;        /* percent when focused; -1 to leave alone */
	int opacity_unfocused; /* percent otherwise */
	struct place_list placement; /* len 0: the usual list */
};

struct rule;

struct rules {
	struct rule *rules;
	size_t len;
};

/* Read the Rules section of conf into r. Mistakes go to warn, and the
 * entry is skipped. Release r with rules_finish. */
void rules_load(struct rules *r, const struct conf *conf,
	conf_warn_fn warn, void *data);

/* Merge every rule that matches this window and applies on when (one
 * RULE_ON_* bit). transient: the window is a dialog. out stays valid until
 * rules_finish. */
void rules_match(const struct rules *r, const char *app_id, const char *title,
	unsigned when, bool transient, struct rule_props *out);

/* The title to show for a window: the last matching rule's Title applied
 * to title. Title rules ignore ApplyOn, and run whenever the title changes.
 * NULL if no rule changes it; else free the result. */
char *rules_title(const struct rules *r, const char *app_id,
	const char *title, bool transient);

void rules_finish(struct rules *r);

#endif
