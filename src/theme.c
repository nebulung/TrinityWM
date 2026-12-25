// SPDX-License-Identifier: GPL-2.0-or-later
#define _POSIX_C_SOURCE 200809L
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "theme.h"

/* ---- The plain built-in theme ----------------------------------------- */

/* The built-in pictures are drawn at double size, like Smoke's. */
#define BUILTIN_SCALE 2

static cairo_surface_t *new_canvas(int width, int height, cairo_t **cr) {
	cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32,
		width * BUILTIN_SCALE, height * BUILTIN_SCALE);
	*cr = cairo_create(s);
	cairo_scale(*cr, BUILTIN_SCALE, BUILTIN_SCALE);
	return s;
}

/* A plain frame: a titlebar band, thin sides and a dark outline. It is drawn
 * just big enough for its corners and cut with Slice = Border. */
static cairo_surface_t *draw_builtin_frame(const struct theme *t, bool focused) {
	const struct theme_box *b = &t->border;
	int w = b->left + 8 + b->right, h = b->top + 8 + b->bottom;
	cairo_t *cr;
	cairo_surface_t *s = new_canvas(w, h, &cr);
	if (focused) {
		cairo_set_source_rgb(cr, 0.23, 0.29, 0.39);
	} else {
		cairo_set_source_rgb(cr, 0.19, 0.20, 0.22);
	}
	cairo_paint(cr);
	cairo_set_source_rgba(cr, 1, 1, 1, focused ? 0.10 : 0.04);
	cairo_rectangle(cr, 1, 1, w - 2, b->top / 2.0);
	cairo_fill(cr);
	cairo_set_line_width(cr, 1);
	cairo_set_source_rgb(cr, 0.05, 0.05, 0.06);
	cairo_rectangle(cr, 0.5, 0.5, w - 1, h - 1);
	cairo_rectangle(cr, b->left - 0.5, b->top - 0.5, 9, 9);
	cairo_stroke(cr);
	cairo_destroy(cr);
	return s;
}

const char *theme_button_name(enum theme_button_kind kind) {
	static const char *const names[THEME_BUTTON_KINDS] = {
		"Close", "Maximize", "Minimize", "Shade", "Menu", "Sticky", "Above",
	};
	return names[kind];
}

/* A plain drawn button: a sign for what it does, on a disc when the
 * pointer is over it, red for Close. */
static cairo_surface_t *theme_draw_plain_button(enum theme_button_kind kind,
		int width, int height, enum theme_button_state state) {
	cairo_t *cr;
	cairo_surface_t *s = new_canvas(width, height, &cr);
	bool toggled = state >= THEME_BUTTON_TOGGLED;
	int look = state % THEME_BUTTON_TOGGLED;
	bool unfocused = look >= THEME_BUTTON_UNFOCUSED;
	int press = look % THEME_BUTTON_UNFOCUSED; /* 0 normal, 1 hover, 2 pressed */
	double grey = unfocused ? 0.5 : 0.85;
	double w = width, h = height, m = fmin(w, h) * 0.3;
	if (press) {
		double k = press == THEME_BUTTON_PRESSED ? 0.6 : 1.0;
		if (kind == THEME_BUTTON_CLOSE) {
			cairo_set_source_rgb(cr, 0.75 * k, 0.22 * k, 0.17 * k);
		} else {
			cairo_set_source_rgb(cr, 0.45 * k, 0.45 * k, 0.48 * k);
		}
		cairo_arc(cr, w / 2, h / 2, fmin(w, h) / 2, 0, 2 * 3.14159265358979);
		cairo_fill(cr);
		grey = 1;
	}
	cairo_set_source_rgb(cr, grey, grey, grey);
	cairo_set_line_width(cr, 1.6);
	cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
	cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
	switch (kind) {
	case THEME_BUTTON_CLOSE:
		cairo_move_to(cr, m, m);
		cairo_line_to(cr, w - m, h - m);
		cairo_move_to(cr, w - m, m);
		cairo_line_to(cr, m, h - m);
		break;
	case THEME_BUTTON_MAXIMIZE:
		if (toggled) {
			/* Restore: two overlapping boxes. */
			double d = fmin(w, h) * 0.12;
			cairo_rectangle(cr, m + d, m - d, w - 2 * m - d, h - 2 * m - d);
			cairo_rectangle(cr, m - d, m + d, w - 2 * m - d, h - 2 * m - d);
		} else {
			cairo_rectangle(cr, m, m, w - 2 * m, h - 2 * m);
		}
		break;
	case THEME_BUTTON_MINIMIZE:
		cairo_move_to(cr, m, h - m);
		cairo_line_to(cr, w - m, h - m);
		break;
	case THEME_BUTTON_SHADE:
		/* A bar, with a triangle pointing up (or down to unshade). */
		cairo_move_to(cr, m, m);
		cairo_line_to(cr, w - m, m);
		cairo_stroke(cr);
		cairo_move_to(cr, m, toggled ? h / 2 : h - m);
		cairo_line_to(cr, w - m, toggled ? h / 2 : h - m);
		cairo_line_to(cr, w / 2, toggled ? h - m : h / 2);
		cairo_close_path(cr);
		break;
	case THEME_BUTTON_MENU:
		for (int i = 0; i < 3; i++) {
			double y = m + i * (h - 2 * m) / 2;
			cairo_move_to(cr, m, y);
			cairo_line_to(cr, w - m, y);
		}
		break;
	case THEME_BUTTON_STICKY:
		cairo_arc(cr, w / 2, h / 2, fmin(w, h) * 0.2, 0, 2 * 3.14159265358979);
		if (toggled) {
			cairo_fill_preserve(cr);
		}
		break;
	case THEME_BUTTON_ABOVE:
		cairo_move_to(cr, m, h / 2 + m / 2);
		cairo_line_to(cr, w / 2, m);
		cairo_line_to(cr, w - m, h / 2 + m / 2);
		if (toggled) {
			cairo_move_to(cr, m, h - m);
			cairo_line_to(cr, w - m, h - m);
		}
		break;
	case THEME_BUTTON_KINDS:
		break;
	}
	cairo_stroke(cr);
	cairo_destroy(cr);
	return s;
}

/* Give every state of a button the plain drawn look. */
static void draw_plain_buttons(struct theme_button *b,
		enum theme_button_kind kind) {
	for (int i = 0; i < THEME_BUTTON_STATES; i++) {
		if (!b->image[i]) {
			b->image[i] = theme_draw_plain_button(kind, b->width, b->height,
				i);
		}
	}
}

static void set_builtin_layout(struct theme *t) {
	t->image_scale = BUILTIN_SCALE;
	t->border = (struct theme_box){4, 26, 4, 4};
	t->min_width = 100;
	t->min_height = 40;
	t->click_through = 0;
	t->titlebar.left = 4;
	t->titlebar.right = 4;
	t->titlebar.top = 4;
	t->titlebar.height = 22;
	t->titlebar.fit_title = false;
	t->title.left = 10;
	t->title.right = 70;
	t->title.middle = 15;
	t->title.align = THEME_ALIGN_LEFT;
	t->title.focused = (struct theme_colour){0.93, 0.93, 0.93, 1};
	t->title.unfocused = (struct theme_colour){0.60, 0.60, 0.60, 1};
	/* Close, Maximize and Minimize, from the right. */
	for (int i = 0; i < THEME_BUTTON_KINDS; i++) {
		t->buttons[i] = (struct theme_button){0};
	}
	static const enum theme_button_kind shown[] = {THEME_BUTTON_CLOSE,
		THEME_BUTTON_MAXIMIZE, THEME_BUTTON_MINIMIZE};
	for (int i = 0; i < 3; i++) {
		struct theme_button *b = &t->buttons[shown[i]];
		b->shown = true;
		b->from_right = true;
		b->x = 7 + 20 * i;
		b->y = 7;
		b->width = b->height = 16;
	}
	t->resize.sides = (struct theme_box){0, 0, 0, 0};
	t->resize.outside = (struct theme_box){0, 0, 0, 0};
	t->resize.inside = (struct theme_box){4, 4, 4, 4};
	t->resize.corner = 16;
	t->popup.padding = (struct theme_box){10, 6, 10, 6};
	t->popup.text = (struct theme_colour){0.93, 0.93, 0.93, 1};
	t->popup.background = (struct theme_colour){0.12, 0.12, 0.12, 0.92};
	t->popup.border_colour = (struct theme_colour){0.5, 0.5, 0.5, 1};
	t->popup.border_width = 1;
}

static void clear_picture(struct theme_picture *p) {
	if (p->unfocused && p->unfocused != p->focused) {
		cairo_surface_destroy(p->unfocused);
	}
	if (p->attention && p->attention != p->focused) {
		cairo_surface_destroy(p->attention);
	}
	if (p->focused) {
		cairo_surface_destroy(p->focused);
	}
	*p = (struct theme_picture){0};
}

static void clear_button(struct theme_button *b) {
	for (int i = 0; i < THEME_BUTTON_STATES; i++) {
		if (b->image[i]) {
			cairo_surface_destroy(b->image[i]);
			b->image[i] = NULL;
		}
	}
}

static void clear_buttons(struct theme *t) {
	for (int i = 0; i < THEME_BUTTON_KINDS; i++) {
		clear_button(&t->buttons[i]);
	}
}

/* Use the plain built-in frame, with the built-in layout to match. */
static void use_builtin_frame(struct theme *t) {
	clear_picture(&t->frame);
	clear_picture(&t->titlebar.picture);
	clear_buttons(t);
	set_builtin_layout(t);
	t->frame.focused = draw_builtin_frame(t, true);
	t->frame.unfocused = draw_builtin_frame(t, false);
	t->frame.attention = t->frame.focused;
	t->frame.slice = t->border;
	for (int i = 0; i < THEME_BUTTON_KINDS; i++) {
		if (t->buttons[i].shown) {
			draw_plain_buttons(&t->buttons[i], i);
		}
	}
}

struct theme *theme_builtin(void) {
	struct theme *t = calloc(1, sizeof(*t));
	t->name = strdup("built-in");
	t->title.font = strdup("Sans Bold 10");
	t->popup.font = strdup("Sans 11");
	use_builtin_frame(t);
	return t;
}

void theme_destroy(struct theme *t) {
	if (!t) {
		return;
	}
	for (int v = 0; v < THEME_VARIANTS; v++) {
		theme_destroy(t->variants[v]);
	}
	clear_picture(&t->frame);
	clear_picture(&t->titlebar.picture);
	clear_buttons(t);
	if (t->popup.picture) {
		cairo_surface_destroy(t->popup.picture);
	}
	free(t->name);
	free(t->title.font);
	free(t->popup.font);
	free(t);
}

static const char *const variant_names[THEME_VARIANTS] = {
	"Urgent", "Shaded", "Maximized", "Borderless", "Dialog",
};

const char *theme_variant_name(enum theme_variant variant) {
	return variant < THEME_VARIANTS ? variant_names[variant] : "?";
}

const struct theme *theme_pick(const struct theme *theme, unsigned kinds) {
	for (int v = 0; v < THEME_VARIANTS; v++) {
		if ((kinds & (1u << v)) && theme->variants[v]) {
			return theme->variants[v];
		}
	}
	return theme;
}

/* ---- Loading theme.conf ------------------------------------------------- */

struct loader {
	struct theme *theme;
	const struct conf *conf;
	const char *dir;
	const char *path;      /* theme.conf, for warnings */
	conf_warn_fn warn;
	void *data;
	/* Loading a variant: entries before this index are the main theme's,
	 * already warned about, as is anything not tied to an entry. */
	size_t quiet_below;
};

static void warnf(struct loader *ld, const struct conf_entry *at,
	const char *fmt, ...)
	__attribute__((format(printf, 3, 4)));

static void warnf(struct loader *ld, const struct conf_entry *at,
	const char *fmt, ...) {
	char msg[512];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(msg, sizeof(msg), fmt, ap);
	va_end(ap);
	if (ld->quiet_below &&
			(!at || (size_t)(at - ld->conf->entries) < ld->quiet_below)) {
		return;
	}
	if (ld->warn) {
		ld->warn(ld->data, at ? at->file : ld->path, at ? at->line : 0, msg);
	}
}

/* The last entry for section and key, or NULL. */
static const struct conf_entry *find(struct loader *ld, const char *section,
		const char *key) {
	const struct conf_entry *found = NULL;
	for (size_t i = 0; i < ld->conf->len; i++) {
		const struct conf_entry *e = &ld->conf->entries[i];
		if (strcasecmp(e->section, section) == 0 &&
				strcasecmp(e->key, key) == 0) {
			found = e;
		}
	}
	return found;
}

/* Read up to max whole numbers from text. Returns how many, or -1 if the
 * text has anything else in it. */
static int parse_ints(const char *text, int *out, int max) {
	int n = 0;
	const char *p = text;
	while (*p) {
		while (*p == ' ' || *p == '\t') {
			p++;
		}
		if (!*p) {
			break;
		}
		char *end;
		long v = strtol(p, &end, 10);
		if (end == p || n == max || v < -100000 || v > 100000) {
			return -1;
		}
		out[n++] = (int)v;
		p = end;
	}
	return n;
}

/* Read count numbers of at least min into out; warn and leave out alone if
 * the value is bad. Returns true if the key was there and good. */
static bool get_ints(struct loader *ld, const char *section, const char *key,
		int *out, int count, int min) {
	const struct conf_entry *e = find(ld, section, key);
	if (!e) {
		return false;
	}
	int v[4];
	int n = parse_ints(e->value, v, 4);
	bool ok = n == count;
	for (int i = 0; ok && i < n; i++) {
		ok = v[i] >= min;
	}
	if (!ok) {
		warnf(ld, e, "%s %s: expected %d whole number%s of at least %d, "
			"got \"%s\"; skipped", section, key, count, count > 1 ? "s" : "",
			min, e->value);
		return false;
	}
	memcpy(out, v, count * sizeof(int));
	return true;
}

static bool get_box(struct loader *ld, const char *section, const char *key,
		struct theme_box *box) {
	int v[4];
	if (!get_ints(ld, section, key, v, 4, 0)) {
		return false;
	}
	*box = (struct theme_box){v[0], v[1], v[2], v[3]};
	return true;
}

static void get_colour(struct loader *ld, const char *section, const char *key,
		struct theme_colour *colour) {
	const struct conf_entry *e = find(ld, section, key);
	if (!e) {
		return;
	}
	const char *v = e->value;
	size_t len = strlen(v);
	unsigned int c[4] = {0, 0, 0, 255};
	bool ok = v[0] == '#' && (len == 7 || len == 9) &&
		strspn(v + 1, "0123456789abcdefABCDEF") == len - 1;
	for (size_t i = 0; ok && i < (len - 1) / 2; i++) {
		char hex[3] = {v[1 + 2 * i], v[2 + 2 * i], 0};
		c[i] = strtoul(hex, NULL, 16);
	}
	if (!ok) {
		warnf(ld, e, "%s %s: expected a colour like \"#rrggbb\" or "
			"\"#rrggbbaa\", got \"%s\"; skipped", section, key, v);
		return;
	}
	*colour = (struct theme_colour){c[0] / 255.0, c[1] / 255.0,
		c[2] / 255.0, c[3] / 255.0};
}

/* A PNG from the theme's folder, as ARGB32, or NULL with a warning. */
static cairo_surface_t *get_image(struct loader *ld, const char *section,
		const char *key) {
	const struct conf_entry *e = find(ld, section, key);
	if (!e) {
		return NULL;
	}
	if (e->value[0] == '/' || strstr(e->value, "..")) {
		warnf(ld, e, "%s %s: \"%s\" must be a file in the theme's "
			"folder; skipped", section, key, e->value);
		return NULL;
	}
	char path[4096];
	snprintf(path, sizeof(path), "%s/%s", ld->dir, e->value);
	cairo_surface_t *png = cairo_image_surface_create_from_png(path);
	if (cairo_surface_status(png) != CAIRO_STATUS_SUCCESS) {
		/* Cairo reports a file that isn't a PNG as "out of memory". */
		warnf(ld, e, "%s %s: can't load \"%s\": %s; skipped", section,
			key, e->value,
			cairo_surface_status(png) == CAIRO_STATUS_FILE_NOT_FOUND ?
				"file not found" : "not a PNG file it can read");
		cairo_surface_destroy(png);
		return NULL;
	}
	if (cairo_image_surface_get_format(png) == CAIRO_FORMAT_ARGB32) {
		return png;
	}
	/* Draw anything else, such as a PNG without alpha, into ARGB32. */
	int w = cairo_image_surface_get_width(png);
	int h = cairo_image_surface_get_height(png);
	cairo_surface_t *argb = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
	cairo_t *cr = cairo_create(argb);
	cairo_set_source_surface(cr, png, 0, 0);
	cairo_paint(cr);
	cairo_destroy(cr);
	cairo_surface_destroy(png);
	return argb;
}

/* Keep the slice inside the picture: each pair may use at most all of it. */
static void fit_slice(struct loader *ld, const char *section,
		struct theme_box *slice, cairo_surface_t *image, double scale) {
	double w = cairo_image_surface_get_width(image) / scale;
	double h = cairo_image_surface_get_height(image) / scale;
	if (slice->left + slice->right > w || slice->top + slice->bottom > h) {
		const struct conf_entry *e = find(ld, section, "Slice");
		warnf(ld, e, "%s Slice is bigger than the picture "
			"(%gx%g); cut in half instead", section, w, h);
		*slice = (struct theme_box){w / 2, h / 2, w / 2, h / 2};
	}
}

/* Each known section and its keys; anything else gets a warning. */
static const char *const known_keys[][12] = {
	{"Theme", "Name", "Format"},
	{"Frame", "Focused", "Unfocused", "ImageScale", "Border", "Slice",
		"MinimumSize", "ClickThrough", "Fill", "Attention"},
	{"Titlebar", "Left", "Right", "Top", "Height", "Width", "Focused",
		"Unfocused", "Slice", "Fill", "Attention"},
	{"Title", "Left", "Right", "Middle", "Align", "Font", "Focused",
		"Unfocused", "Attention"},
	{"Resize", "Sides", "Outside", "Inside", "Corner"},
	{"Popup", "Picture", "Slice", "Fill", "Padding", "Font", "Text",
		"Background", "BorderColour", "BorderColor", "BorderWidth"},
};

/* A button's keys. The pictures come first, in enum theme_button_state
 * order. */
static const char *const button_keys[] = {
	"Normal", "Hover", "Pressed",
	"Unfocused", "UnfocusedHover", "UnfocusedPressed",
	"Toggled", "ToggledHover", "ToggledPressed",
	"Left", "Right", "Top", "Size", "Strip", "ToggledStrip",
};

/* The button a section is for, from the name after "Buttons.", or -1. */
static int button_kind(const char *name) {
	if (strcasecmp(name, "Iconify") == 0) {
		return THEME_BUTTON_MINIMIZE;
	}
	for (int i = 0; i < THEME_BUTTON_KINDS; i++) {
		if (strcasecmp(name, theme_button_name(i)) == 0) {
			return i;
		}
	}
	return -1;
}

/* Whether section is prefix or inside it. Names ignore case. */
static bool in_section(const char *section, const char *prefix) {
	size_t n = strlen(prefix);
	return strncasecmp(section, prefix, n) == 0 &&
		(section[n] == '\0' || section[n] == '.');
}

static int variant_kind(const char *name, size_t len) {
	for (int v = 0; v < THEME_VARIANTS; v++) {
		if (strlen(variant_names[v]) == len &&
				strncasecmp(name, variant_names[v], len) == 0) {
			return v;
		}
	}
	return -1;
}

/* Warn about an entry no section or key of the theme matches. section is
 * e's section, or the part after "Variant.Name." in a variant. */
static void check_entry(struct loader *ld, const struct conf_entry *e,
		const char *section) {
	/* The bar program will read these; the window manager skips them. */
	if (in_section(section, "Bar")) {
		return;
	}
	if (strncasecmp(section, "Buttons.", 8) == 0) {
		if (button_kind(section + 8) < 0) {
			warnf(ld, e, "unknown button \"%s\"; use Close, Maximize, "
				"Minimize, Shade, Menu, Sticky or Above; skipped",
				section + 8);
			return;
		}
		bool known = false;
		for (size_t k = 0; k < sizeof(button_keys) /
				sizeof(button_keys[0]); k++) {
			known = known || strcasecmp(e->key, button_keys[k]) == 0;
		}
		if (!known) {
			warnf(ld, e, "unknown key \"%s\" in %s; skipped", e->key,
				e->section);
		}
		return;
	}
	bool known_section = false, known = false;
	for (size_t s = 0; s < sizeof(known_keys) / sizeof(known_keys[0]); s++) {
		if (strcasecmp(section, known_keys[s][0]) != 0) {
			continue;
		}
		known_section = true;
		for (int k = 1; k < 12 && known_keys[s][k]; k++) {
			known = known || strcasecmp(e->key, known_keys[s][k]) == 0;
		}
	}
	if (!known_section) {
		warnf(ld, e, "unknown section \"%s\"; skipped", e->section);
	} else if (!known) {
		warnf(ld, e, "unknown key \"%s\" in %s; skipped", e->key,
			e->section);
	}
}

static void warn_unknown(struct loader *ld) {
	for (size_t i = 0; i < ld->conf->len; i++) {
		const struct conf_entry *e = &ld->conf->entries[i];
		if (!in_section(e->section, "Variant")) {
			check_entry(ld, e, e->section);
			continue;
		}
		const char *name = e->section + 7;
		name += *name == '.';
		const char *dot = strchr(name, '.');
		size_t len = dot ? (size_t)(dot - name) : strlen(name);
		if (variant_kind(name, len) < 0) {
			warnf(ld, e, "unknown variant \"%.*s\"; use Urgent, Shaded, "
				"Maximized, Borderless or Dialog; skipped", (int)len, name);
		} else if (!dot) {
			warnf(ld, e, "\"%s\" needs a section, such as Frame, around "
				"it; skipped", e->key);
		} else {
			check_entry(ld, e, dot + 1);
		}
	}
}

/* Fill = "Stretch Tile Stretch Tile": one word per strip, left top right
 * bottom. One word sets all four. */
static void get_fill(struct loader *ld, const char *section,
		enum theme_fill out[4]) {
	const struct conf_entry *e = find(ld, section, "Fill");
	if (!e) {
		return;
	}
	enum theme_fill fill[4];
	int n = 0;
	const char *s = e->value;
	while (*s) {
		while (*s == ' ' || *s == '\t') {
			s++;
		}
		if (!*s) {
			break;
		}
		const char *w = s;
		while (*s && *s != ' ' && *s != '\t') {
			s++;
		}
		size_t len = s - w;
		if (n == 4) {
			n = -1;
			break;
		}
		if (len == 7 && strncasecmp(w, "Stretch", 7) == 0) {
			fill[n++] = THEME_FILL_STRETCH;
		} else if (len == 4 && strncasecmp(w, "Tile", 4) == 0) {
			fill[n++] = THEME_FILL_TILE;
		} else {
			n = -1;
			break;
		}
	}
	if (n != 1 && n != 4) {
		warnf(ld, e, "%s Fill: expected Stretch or Tile, once or four times "
			"(left top right bottom), got \"%s\"; skipped", section,
			e->value);
		return;
	}
	for (int i = 0; i < 4; i++) {
		out[i] = fill[n == 1 ? 0 : i];
	}
}

/* Cut a strip of six equal pictures, side by side, into out[0..5]. */
static void cut_strip(struct loader *ld, const char *section,
		const char *key, cairo_surface_t *out[6]) {
	cairo_surface_t *strip = get_image(ld, section, key);
	if (!strip) {
		return;
	}
	int w = cairo_image_surface_get_width(strip) / 6;
	int h = cairo_image_surface_get_height(strip);
	if (w <= 0) {
		warnf(ld, find(ld, section, key), "%s %s: a strip needs six "
			"pictures side by side; skipped", section, key);
		cairo_surface_destroy(strip);
		return;
	}
	for (int i = 0; i < 6; i++) {
		cairo_t *cr;
		out[i] = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
		cr = cairo_create(out[i]);
		cairo_set_source_surface(cr, strip, -i * w, 0);
		cairo_paint(cr);
		cairo_destroy(cr);
	}
	cairo_surface_destroy(strip);
}

/* The state a missing picture borrows: unfocused hover and pressed take
 * the focused ones, plain unfocused takes normal, and each toggled state
 * takes the untoggled one, except that unfocused toggled ones take the
 * focused toggled picture first, so a toggled look isn't lost. */
static int fallback_state(int state, const bool given[]) {
	if (state >= THEME_BUTTON_TOGGLED) {
		int look = state - THEME_BUTTON_TOGGLED;
		if (look >= THEME_BUTTON_UNFOCUSED) {
			int focused = THEME_BUTTON_TOGGLED + look - THEME_BUTTON_UNFOCUSED;
			if (given[focused] || given[THEME_BUTTON_TOGGLED]) {
				return focused;
			}
		} else if (look != THEME_BUTTON_NORMAL &&
				given[THEME_BUTTON_TOGGLED]) {
			/* Toggled hover without its own picture: plain hover would
			 * hide the toggle, so stay toggled. */
			return look == THEME_BUTTON_PRESSED && given[state - 1] ?
				state - 1 : THEME_BUTTON_TOGGLED;
		}
		return look;
	}
	if (state == THEME_BUTTON_UNFOCUSED) {
		return THEME_BUTTON_NORMAL;
	}
	if (state > THEME_BUTTON_UNFOCUSED) {
		return state - THEME_BUTTON_UNFOCUSED;
	}
	return THEME_BUTTON_NORMAL;
}

/* A button, shown only if its block is there: a position and size, and
 * pictures from strips, separate files, or both (files win). */
static void load_button(struct loader *ld, enum theme_button_kind kind) {
	struct theme_button *b = &ld->theme->buttons[kind];
	clear_button(b);
	*b = (struct theme_button){0};
	char section[64];
	const char *name = NULL;
	const char *names[] = {theme_button_name(kind),
		kind == THEME_BUTTON_MINIMIZE ? "Iconify" : NULL};
	for (int n = 0; n < 2 && !name && names[n]; n++) {
		snprintf(section, sizeof(section), "Buttons.%s", names[n]);
		for (size_t i = 0; i < ld->conf->len; i++) {
			if (strcasecmp(ld->conf->entries[i].section, section) == 0) {
				name = names[n];
				break;
			}
		}
	}
	if (!name) {
		return;
	}
	b->shown = true;
	b->width = b->height = 16;
	if (get_ints(ld, section, "Right", &b->x, 1, 0)) {
		b->from_right = true;
	}
	if (find(ld, section, "Left")) {
		if (b->from_right) {
			warnf(ld, find(ld, section, "Left"),
				"%s has both Left and Right; using Left", section);
		}
		if (get_ints(ld, section, "Left", &b->x, 1, 0)) {
			b->from_right = false;
		}
	}
	get_ints(ld, section, "Top", &b->y, 1, 0);
	int size[2];
	if (get_ints(ld, section, "Size", size, 2, 1)) {
		b->width = size[0];
		b->height = size[1];
	}
	cut_strip(ld, section, "Strip", b->image);
	cut_strip(ld, section, "ToggledStrip", b->image + THEME_BUTTON_TOGGLED);
	/* Separate files; the toggled ones have no unfocused keys. */
	for (int i = 0; i < THEME_BUTTON_STATES; i++) {
		if (i >= THEME_BUTTON_TOGGLED + THEME_BUTTON_UNFOCUSED) {
			continue;
		}
		cairo_surface_t *image = get_image(ld, section, button_keys[i]);
		if (image) {
			if (b->image[i]) {
				cairo_surface_destroy(b->image[i]);
			}
			b->image[i] = image;
		}
	}
	if (!b->image[THEME_BUTTON_NORMAL]) {
		const struct conf_entry *e = find(ld, section, "Normal");
		if (!e) {
			e = find(ld, section, "Strip");
		}
		warnf(ld, e, "no usable %s Normal picture; drawing a plain one",
			section);
		for (int i = 0; i < THEME_BUTTON_STATES; i++) {
			if (b->image[i]) {
				cairo_surface_destroy(b->image[i]);
				b->image[i] = NULL;
			}
		}
		draw_plain_buttons(b, kind);
		return;
	}
	/* In order: a state always borrows from a lower one, already
	 * filled. */
	bool given[THEME_BUTTON_STATES];
	for (int i = 0; i < THEME_BUTTON_STATES; i++) {
		given[i] = b->image[i] != NULL;
	}
	for (int i = 1; i < THEME_BUTTON_STATES; i++) {
		if (!b->image[i]) {
			b->image[i] = cairo_surface_reference(
				b->image[fallback_state(i, given)]);
		}
	}
}

static void load_frame(struct loader *ld) {
	struct theme *t = ld->theme;
	const struct conf_entry *e;

	if ((e = find(ld, "Frame", "ImageScale"))) {
		char *end;
		double v = strtod(e->value, &end);
		if (*e->value && !*end && v >= 0.25 && v <= 8) {
			t->image_scale = v;
		} else {
			warnf(ld, e, "Frame ImageScale: expected a number from "
				"0.25 to 8, got \"%s\"; skipped", e->value);
		}
	}
	t->frame.focused = get_image(ld, "Frame", "Focused");
	if (!t->frame.focused) {
		e = find(ld, "Frame", "Focused");
		warnf(ld, e, "no usable Frame Focused picture; using "
			"the plain built-in frame");
		use_builtin_frame(t);
		return;
	}
	t->frame.unfocused = get_image(ld, "Frame", "Unfocused");
	if (!t->frame.unfocused) {
		t->frame.unfocused = t->frame.focused;
	}
	t->frame.attention = get_image(ld, "Frame", "Attention");
	if (!t->frame.attention) {
		t->frame.attention = t->frame.focused;
	}
	get_fill(ld, "Frame", t->frame.fill);

	get_box(ld, "Frame", "Border", &t->border);
	t->frame.slice = t->border;
	get_box(ld, "Frame", "Slice", &t->frame.slice);
	fit_slice(ld, "Frame", &t->frame.slice, t->frame.focused, t->image_scale);
	int v[2];
	if (get_ints(ld, "Frame", "MinimumSize", v, 2, 1)) {
		t->min_width = v[0];
		t->min_height = v[1];
	}
	if (get_ints(ld, "Frame", "ClickThrough", v, 1, 0)) {
		t->click_through = v[0] > 100 ? 100 : v[0];
	}

	/* Titlebar: by default the whole top border. */
	t->titlebar.left = t->border.left;
	t->titlebar.right = t->border.right;
	t->titlebar.top = 0;
	t->titlebar.height = t->border.top;
	get_ints(ld, "Titlebar", "Left", &t->titlebar.left, 1, 0);
	get_ints(ld, "Titlebar", "Right", &t->titlebar.right, 1, 0);
	get_ints(ld, "Titlebar", "Top", &t->titlebar.top, 1, 0);
	get_ints(ld, "Titlebar", "Height", &t->titlebar.height, 1, 0);
	if ((e = find(ld, "Titlebar", "Width"))) {
		if (strcasecmp(e->value, "Title") == 0) {
			t->titlebar.fit_title = true;
		} else if (strcasecmp(e->value, "Full") != 0) {
			warnf(ld, e, "Titlebar Width: expected \"Full\" or "
				"\"Title\", got \"%s\"; skipped", e->value);
		}
	}
	struct theme_picture *tp = &t->titlebar.picture;
	tp->focused = get_image(ld, "Titlebar", "Focused");
	if (tp->focused) {
		tp->unfocused = get_image(ld, "Titlebar", "Unfocused");
		if (!tp->unfocused) {
			tp->unfocused = tp->focused;
		}
		tp->attention = get_image(ld, "Titlebar", "Attention");
		if (!tp->attention) {
			tp->attention = tp->focused;
		}
		get_fill(ld, "Titlebar", tp->fill);
		get_box(ld, "Titlebar", "Slice", &tp->slice);
		fit_slice(ld, "Titlebar", &tp->slice, tp->focused, t->image_scale);
	}

	/* Title text: by default inside the titlebar. */
	t->title.left = t->titlebar.left + 6;
	t->title.right = t->titlebar.right + 6;
	t->title.middle = t->titlebar.top + t->titlebar.height / 2;
	get_ints(ld, "Title", "Left", &t->title.left, 1, 0);
	get_ints(ld, "Title", "Right", &t->title.right, 1, 0);
	get_ints(ld, "Title", "Middle", &t->title.middle, 1, 0);
	if ((e = find(ld, "Title", "Align"))) {
		if (strcasecmp(e->value, "Left") == 0) {
			t->title.align = THEME_ALIGN_LEFT;
		} else if (strcasecmp(e->value, "Center") == 0 ||
				strcasecmp(e->value, "Centre") == 0) {
			t->title.align = THEME_ALIGN_CENTER;
		} else if (strcasecmp(e->value, "Right") == 0) {
			t->title.align = THEME_ALIGN_RIGHT;
		} else {
			warnf(ld, e, "Title Align: expected Left, Center or Right, "
				"got \"%s\"; skipped", e->value);
		}
	}

	for (int i = 0; i < THEME_BUTTON_KINDS; i++) {
		load_button(ld, i);
	}

	/* Resize zones: by default just inside the outer edge. */
	t->resize.sides = (struct theme_box){0, 0, 0, 0};
	t->resize.outside = (struct theme_box){0, 0, 0, 0};
	t->resize.inside = (struct theme_box){4, 4, 4, 4};
	get_box(ld, "Resize", "Sides", &t->resize.sides);
	get_box(ld, "Resize", "Outside", &t->resize.outside);
	get_box(ld, "Resize", "Inside", &t->resize.inside);
	get_ints(ld, "Resize", "Corner", &t->resize.corner, 1, 0);
}

/* Very thin resize zones are widened so a window can always be resized. */
static void widen_resize_zones(struct theme *t) {
	int *side = &t->resize.sides.left, *out = &t->resize.outside.left,
		*in = &t->resize.inside.left;
	for (int i = 0; i < 4; i++) {
		int room = side[i] < THEME_MIN_GRAB ? side[i] : THEME_MIN_GRAB;
		if (out[i] < room) {
			out[i] = room;
		}
		if (in[i] < THEME_MIN_GRAB) {
			in[i] = THEME_MIN_GRAB;
		}
	}
	if (t->resize.corner < 2 * THEME_MIN_GRAB) {
		t->resize.corner = 2 * THEME_MIN_GRAB;
	}
}

/* A theme from the entries in ld->conf. */
static struct theme *load_theme(struct loader *ld_) {
	struct loader ld = *ld_;
	struct theme *t = calloc(1, sizeof(*t));
	ld.theme = t;
	set_builtin_layout(t);
	t->image_scale = 1;
	const struct conf_entry *e = find(&ld, "Theme", "Name");
	t->name = strdup(e ? e->value : ld.dir);
	if ((e = find(&ld, "Theme", "Format")) && strcmp(e->value, "1") != 0 &&
			strcmp(e->value, "2") != 0) {
		warnf(&ld, e, "Theme Format \"%s\" is newer than this "
			"TrinityWM understands (2); loading what it can", e->value);
	}
	e = find(&ld, "Title", "Font");
	t->title.font = strdup(e ? e->value : "Sans Bold 10");
	get_colour(&ld, "Title", "Focused", &t->title.focused);
	get_colour(&ld, "Title", "Unfocused", &t->title.unfocused);
	t->title.attention = t->title.focused;
	get_colour(&ld, "Title", "Attention", &t->title.attention);

	e = find(&ld, "Popup", "Font");
	t->popup.font = strdup(e ? e->value : "Sans 11");

	load_frame(&ld);
	/* After the frame, which sets ImageScale and may reset the layout. */
	get_box(&ld, "Popup", "Padding", &t->popup.padding);
	get_colour(&ld, "Popup", "Text", &t->popup.text);
	get_colour(&ld, "Popup", "Background", &t->popup.background);
	get_colour(&ld, "Popup", "BorderColor", &t->popup.border_colour);
	get_colour(&ld, "Popup", "BorderColour", &t->popup.border_colour);
	get_ints(&ld, "Popup", "BorderWidth", &t->popup.border_width, 1, 0);
	t->popup.picture = get_image(&ld, "Popup", "Picture");
	if (t->popup.picture) {
		get_fill(&ld, "Popup", t->popup.fill);
		get_box(&ld, "Popup", "Slice", &t->popup.slice);
		fit_slice(&ld, "Popup", &t->popup.slice, t->popup.picture,
			t->image_scale);
	}
	widen_resize_zones(t);
	return t;
}

/* Whether a Variant block empties section: it has the section's block,
 * or one around it, with nothing in it at all. "Buttons { Maximize { } }" in a
 * variant takes the Maximize button away. */
static bool emptied(const struct conf *c, const char *prefix,
		const char *section) {
	size_t n = strlen(prefix);
	for (size_t i = 0; i < c->nsections; i++) {
		const char *path = c->sections[i];
		if (strncasecmp(path, prefix, n) != 0 || path[n] != '.' ||
				!in_section(section, path + n + 1)) {
			continue;
		}
		/* Empty: no entries and no blocks inside it. */
		bool empty = true;
		for (size_t k = 0; k < c->len && empty; k++) {
			empty = !in_section(c->entries[k].section, path);
		}
		for (size_t k = 0; k < c->nsections && empty; k++) {
			empty = strcasecmp(c->sections[k], path) == 0 ||
				!in_section(c->sections[k], path);
		}
		if (empty) {
			return true;
		}
	}
	return false;
}

static bool copy_entry(struct conf *to, const struct conf_entry *e,
		const char *section) {
	struct conf_entry *grown = realloc(to->entries,
		(to->len + 1) * sizeof(*grown));
	if (grown == NULL) {
		return false;
	}
	to->entries = grown;
	struct conf_entry *c = &grown[to->len];
	*c = *e; /* file stays owned by the main conf */
	c->section = strdup(section);
	c->key = strdup(e->key);
	c->value = strdup(e->value);
	if (!c->section || !c->key || !c->value) {
		free(c->section);
		free(c->key);
		free(c->value);
		return false;
	}
	to->len++;
	return true;
}

/* The main theme's entries, less any the variant empties, then the
 * variant's own with "Variant.Name." taken off, so they win. Returns the
 * count of main entries in *nmain. */
static void variant_conf(const struct conf *c, const char *prefix,
		struct conf *out, size_t *nmain) {
	conf_init(out);
	for (size_t i = 0; i < c->len; i++) {
		const struct conf_entry *e = &c->entries[i];
		if (!in_section(e->section, "Variant") &&
				!emptied(c, prefix, e->section)) {
			copy_entry(out, e, e->section);
		}
	}
	*nmain = out->len;
	size_t n = strlen(prefix);
	for (size_t i = 0; i < c->len; i++) {
		const struct conf_entry *e = &c->entries[i];
		if (strncasecmp(e->section, prefix, n) == 0 && e->section[n] == '.') {
			copy_entry(out, e, e->section + n + 1);
		}
	}
}

struct theme *theme_load_dir(const char *dir, conf_warn_fn warn, void *data) {
	char path[4096];
	snprintf(path, sizeof(path), "%s/theme.conf", dir);
	struct conf conf;
	struct loader ld = {.conf = &conf, .dir = dir, .path = path,
		.warn = warn, .data = data};
	if (!conf_parse_file(&conf, path, warn, data)) {
		warnf(&ld, NULL, "can't read the theme; using the built-in theme");
		return theme_builtin();
	}
	warn_unknown(&ld);
	struct theme *t = load_theme(&ld);
	for (int v = 0; v < THEME_VARIANTS; v++) {
		char prefix[64];
		snprintf(prefix, sizeof(prefix), "Variant.%s", variant_names[v]);
		if (!conf_has_section(&conf, prefix)) {
			continue;
		}
		struct conf vc;
		size_t nmain;
		variant_conf(&conf, prefix, &vc, &nmain);
		struct loader vl = ld;
		vl.conf = &vc;
		vl.quiet_below = nmain; /* 0: warn about everything */
		t->variants[v] = load_theme(&vl);
		conf_finish(&vc);
	}
	conf_finish(&conf);
	return t;
}

struct theme *theme_load(const char *name, const char *const *dirs,
		conf_warn_fn warn, void *data) {
	if (!name || !name[0] || strchr(name, '/') || strcmp(name, "..") == 0) {
		if (warn) {
			warn(data, "theme", 0, "bad theme name; using the built-in theme");
		}
		return theme_builtin();
	}
	for (int i = 0; dirs && dirs[i]; i++) {
		char dir[4096], path[4200];
		snprintf(dir, sizeof(dir), "%s/%s", dirs[i], name);
		snprintf(path, sizeof(path), "%s/theme.conf", dir);
		FILE *f = fopen(path, "r");
		if (f) {
			fclose(f);
			return theme_load_dir(dir, warn, data);
		}
	}
	if (warn) {
		char msg[300];
		snprintf(msg, sizeof(msg), "theme \"%s\" not found; using the "
			"built-in theme", name);
		warn(data, "theme", 0, msg);
	}
	return theme_builtin();
}
