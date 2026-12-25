// SPDX-License-Identifier: GPL-2.0-or-later
/* A popup: a small box of text drawn with the theme's Popup look, such as
 * the keys typed so far in a key chain. It never takes clicks. */
#ifndef TRINITYWM_POPUP_H
#define TRINITYWM_POPUP_H

#include "theme.h"

struct wlr_scene_tree;
struct popup;

struct popup *popup_create(struct wlr_scene_tree *parent);
void popup_destroy(struct popup *popup);

/* Show text with its top left corner at x, y in layout coordinates, drawn
 * at scale pixels per logical pixel. */
void popup_show(struct popup *popup, const struct theme *theme,
	const char *text, double scale, int x, int y);
void popup_hide(struct popup *popup);

#endif
