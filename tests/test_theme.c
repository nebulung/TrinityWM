// SPDX-License-Identifier: GPL-2.0-or-later
/* Tests for the theme loader: the example theme, missing and broken
 * pictures, and broken theme.conf files. Argument: the Smoke folder. */
#define _POSIX_C_SOURCE 200809L
#include "../src/theme.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int failures;
static int warnings;
static char last_warning[512];

static void count_warn(void *data, const char *name, int line, const char *msg) {
	warnings++;
	snprintf(last_warning, sizeof(last_warning), "%d: %s", line, msg);
	if (getenv("VERBOSE")) {
		fprintf(stderr, "  (warning) %s:%d: %s\n", name, line, msg);
	}
}

#define CHECK(cond) do { \
	if (!(cond)) { \
		fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
		failures++; \
	} \
} while (0)

static const char *smoke;
static char tmp[256];

static void copy_file(const char *from, const char *to) {
	FILE *in = fopen(from, "rb"), *out = fopen(to, "wb");
	char buf[8192];
	size_t n;
	while (in && out && (n = fread(buf, 1, sizeof(buf), in)) > 0) {
		fwrite(buf, 1, n, out);
	}
	if (in) {
		fclose(in);
	}
	if (out) {
		fclose(out);
	}
}

static const char *const files[] = {"theme.conf", "frame-focused.png",
	"frame-unfocused.png", "close-normal.png", "close-unfocused.png",
	"close-hover.png", "close-pressed.png", NULL};

/* A fresh copy of Smoke in tmp. */
static void fresh_copy(void) {
	for (int i = 0; files[i]; i++) {
		char from[512], to[512];
		snprintf(from, sizeof(from), "%s/%s", smoke, files[i]);
		snprintf(to, sizeof(to), "%s/%s", tmp, files[i]);
		copy_file(from, to);
	}
}

static struct theme *load(const char *dir) {
	warnings = 0;
	last_warning[0] = 0;
	return theme_load_dir(dir, count_warn, NULL);
}

static void test_smoke(void) {
	struct theme *t = load(smoke);
	CHECK(warnings == 0);
	CHECK(strcmp(t->name, "Smoke") == 0);
	CHECK(t->image_scale == 2);
	CHECK(t->border.left == 20 && t->border.top == 42 &&
		t->border.right == 20 && t->border.bottom == 24);
	CHECK(t->frame.slice.left == 32 && t->frame.slice.bottom == 36);
	CHECK(t->frame.focused && t->frame.unfocused &&
		t->frame.focused != t->frame.unfocused);
	CHECK(t->min_width == 160 && t->min_height == 60);
	CHECK(t->click_through == 45);
	CHECK(t->titlebar.left == 20 && t->titlebar.right == 20 &&
		t->titlebar.top == 14 && t->titlebar.height == 28);
	CHECK(!t->titlebar.fit_title && !t->titlebar.picture.focused);
	CHECK(t->title.left == 48 && t->title.right == 32 &&
		t->title.middle == 28 && t->title.align == THEME_ALIGN_LEFT);
	CHECK(strstr(t->title.font, "Noto Sans") != NULL);
	CHECK(t->title.focused.r > 0.92 && t->title.focused.r < 0.93);
	CHECK(t->buttons[THEME_BUTTON_CLOSE].shown && !t->buttons[THEME_BUTTON_CLOSE].from_right && t->buttons[THEME_BUTTON_CLOSE].x == 24 &&
		t->buttons[THEME_BUTTON_CLOSE].y == 20 && t->buttons[THEME_BUTTON_CLOSE].width == 16 && t->buttons[THEME_BUTTON_CLOSE].height == 16);
	for (int i = 0; i < THEME_BUTTON_STATES; i++) {
		CHECK(t->buttons[THEME_BUTTON_CLOSE].image[i] != NULL);
	}
	CHECK(t->resize.sides.top == 14 && t->resize.inside.bottom == 4 &&
		t->resize.corner == 16);
	theme_destroy(t);
}

/* Deleting any one picture must never crash, and must fall back. */
static void test_missing_pictures(void) {
	for (int i = 1; files[i]; i++) {
		fresh_copy();
		char path[512];
		snprintf(path, sizeof(path), "%s/%s", tmp, files[i]);
		unlink(path);
		struct theme *t = load(tmp);
		/* One for the missing file, and one more when it was the one
		 * picture something can't do without. */
		CHECK(warnings == (i == 1 || i == 3 ? 2 : 1));
		CHECK(t->frame.focused && t->frame.unfocused);
		for (int s = 0; s < THEME_BUTTON_STATES; s++) {
			CHECK(!t->buttons[THEME_BUTTON_CLOSE].shown || t->buttons[THEME_BUTTON_CLOSE].image[s]);
		}
		if (i == 1) {
			/* No focused frame: the plain built-in frame and layout. */
			CHECK(t->border.top == 26 && t->buttons[THEME_BUTTON_CLOSE].shown);
		} else {
			CHECK(t->border.top == 42);
		}
		theme_destroy(t);
	}
}

/* A file that isn't a PNG is a warning, not a crash. */
static void test_broken_picture(void) {
	fresh_copy();
	char path[512];
	snprintf(path, sizeof(path), "%s/close-hover.png", tmp);
	FILE *f = fopen(path, "w");
	fputs("not a picture", f);
	fclose(f);
	struct theme *t = load(tmp);
	CHECK(warnings == 1);
	CHECK(t->buttons[THEME_BUTTON_CLOSE].image[THEME_BUTTON_HOVER] ==
		t->buttons[THEME_BUTTON_CLOSE].image[THEME_BUTTON_NORMAL]);
	theme_destroy(t);
}

static void write_conf(const char *text) {
	char path[512];
	snprintf(path, sizeof(path), "%s/theme.conf", tmp);
	FILE *f = fopen(path, "w");
	fputs(text, f);
	fclose(f);
}

static void test_broken_conf(void) {
	fresh_copy();
	write_conf(
		"Theme { Name = \"Broken\" }\n"
		"Frame {\n"
		"    Focused = \"frame-focused.png\"\n"
		"    ImageScale = \"2\"\n"
		"    Border = \"1 2 3\"\n"              /* line 5: too few */
		"    Slice = \"999 999 999 999\"\n"     /* line 6: too big */
		"    Wibble = \"1\"\n"                  /* line 7: unknown */
		"}\n"
		"Title { Align = \"Sideways\"\n"        /* line 9 */
		"        Focused = \"red\" }\n"         /* line 10 */
		"Buttons { Close { Size = \"20 20\" Right = \"5\" Top = \"5\" } }\n"
		"Buttons { Maximize { Size = \"20 20\" } }\n"
		"Resize { Inside = \"0 0 0 0\" Corner = \"0\" }\n"
		"Bar { Image = \"bar.png\" }\n");
	struct theme *t = load(tmp);
	/* Border, Slice, Wibble, Align, Focused colour, Maximize, Close's
	 * missing Normal picture. The Bar section is quietly skipped. */
	CHECK(warnings == 7);
	CHECK(strcmp(t->name, "Broken") == 0);
	CHECK(t->title.align == THEME_ALIGN_LEFT);
	CHECK(t->frame.slice.left == 36); /* cut in half: 72 / 2 */
	CHECK(t->buttons[THEME_BUTTON_CLOSE].shown && t->buttons[THEME_BUTTON_CLOSE].from_right && t->buttons[THEME_BUTTON_CLOSE].x == 5);
	CHECK(t->buttons[THEME_BUTTON_CLOSE].image[THEME_BUTTON_HOVER] != NULL);
	CHECK(t->resize.inside.left == THEME_MIN_GRAB);
	CHECK(t->resize.corner == 2 * THEME_MIN_GRAB);
	theme_destroy(t);

	write_conf("this is { not a theme");
	t = load(tmp);
	CHECK(warnings > 0);
	CHECK(t->border.top == 26);
	theme_destroy(t);
}

/* Format 2 frame keys: Fill and Attention, with their fallbacks. */
static void test_fill_attention(void) {
	fresh_copy();
	write_conf(
		"Theme { Format = \"2\" }\n"
		"Frame {\n"
		"    Focused = \"frame-focused.png\"\n"
		"    Attention = \"frame-unfocused.png\"\n"
		"    Fill = \"Stretch Tile stretch TILE\"\n"
		"}\n"
		"Title { Focused = \"#ffffff\" Attention = \"#ff0000\" }\n");
	struct theme *t = load(tmp);
	CHECK(warnings == 0);
	CHECK(t->frame.attention && t->frame.attention != t->frame.focused);
	CHECK(t->frame.fill[0] == THEME_FILL_STRETCH);
	CHECK(t->frame.fill[1] == THEME_FILL_TILE);
	CHECK(t->frame.fill[2] == THEME_FILL_STRETCH);
	CHECK(t->frame.fill[3] == THEME_FILL_TILE);
	CHECK(t->title.attention.r == 1 && t->title.attention.g == 0);
	theme_destroy(t);

	/* Without them: Attention falls back to Focused, Fill to Stretch. One
	 * word sets all four. A bad Fill warns and is skipped. */
	write_conf(
		"Frame { Focused = \"frame-focused.png\" Fill = \"Tile\" }\n"
		"Titlebar { Focused = \"frame-focused.png\" Fill = \"Tile Wobble\" }\n"
		"Title { Focused = \"#00ff00\" }\n");
	t = load(tmp);
	CHECK(warnings == 1);
	CHECK(t->frame.attention == t->frame.focused);
	CHECK(t->titlebar.picture.attention == t->titlebar.picture.focused);
	for (int i = 0; i < 4; i++) {
		CHECK(t->frame.fill[i] == THEME_FILL_TILE);
		CHECK(t->titlebar.picture.fill[i] == THEME_FILL_STRETCH);
	}
	CHECK(t->title.attention.g == 1);
	theme_destroy(t);
}

static void test_popup(void) {
	fresh_copy();
	/* No frame picture: the built-in frame resets the layout, but the
	 * popup keeps what the theme says. */
	write_conf(
		"Popup {\n"
		"    Font = \"Serif 12\"  Text = \"#ff0000\"\n"
		"    Background = \"#00ff0080\"  BorderColor = \"#0000ff\"\n"
		"    BorderWidth = \"3\"  Padding = \"1 2 3 4\"\n"
		"    Picture = \"frame-focused.png\"  Slice = \"10 10 10 10\"\n"
		"    Fill = \"Tile\"  Wobble = \"1\"\n"
		"}\n");
	struct theme *t = load(tmp);
	CHECK(warnings == 2); /* no Frame picture, and Wobble */
	CHECK(strcmp(t->popup.font, "Serif 12") == 0);
	CHECK(t->popup.text.r == 1 && t->popup.text.g == 0);
	CHECK(t->popup.background.g == 1 && t->popup.background.a < 0.6);
	CHECK(t->popup.border_colour.b == 1 && t->popup.border_width == 3);
	CHECK(t->popup.padding.left == 1 && t->popup.padding.bottom == 4);
	CHECK(t->popup.picture && t->popup.slice.left == 10);
	CHECK(t->popup.fill[0] == THEME_FILL_TILE);
	theme_destroy(t);

	t = theme_builtin();
	CHECK(t->popup.font && !t->popup.picture && t->popup.border_width == 1);
	theme_destroy(t);
}

static void test_search(void) {
	char parent[512];
	snprintf(parent, sizeof(parent), "%s/..", smoke);
	const char *dirs[] = {"/nonexistent", parent, NULL};
	warnings = 0;
	struct theme *t = theme_load("smoke", dirs, count_warn, NULL);
	CHECK(warnings == 0 && strcmp(t->name, "Smoke") == 0);
	theme_destroy(t);
	t = theme_load("no-such-theme", dirs, count_warn, NULL);
	CHECK(warnings == 1 && strcmp(t->name, "built-in") == 0);
	theme_destroy(t);
	t = theme_load("../etc", dirs, count_warn, NULL);
	CHECK(warnings == 2 && strcmp(t->name, "built-in") == 0);
	theme_destroy(t);
}

/* More buttons: strips, the Iconify spelling, and each state's
 * fallback. */
static void test_buttons(void) {
	fresh_copy();
	char path[512];
	snprintf(path, sizeof(path), "%s/strip.png", tmp);
	cairo_surface_t *strip = cairo_image_surface_create(CAIRO_FORMAT_ARGB32,
		6 * 10, 10);
	cairo_surface_write_to_png(strip, path);
	cairo_surface_destroy(strip);
	write_conf(
		"Frame { Focused = \"frame-focused.png\" }\n"
		"Buttons {\n"
		"  Maximize { Right = \"30\" Strip = \"strip.png\"\n"
		"             Toggled = \"close-hover.png\" }\n"
		"  Shade { Normal = \"close-normal.png\" Hover = \"close-hover.png\" }\n"
		"  Iconify { Normal = \"close-normal.png\" }\n"
		"  Wibble { Normal = \"close-normal.png\" }\n"
		"  Above { Normal = \"close-normal.png\" Colour = \"red\" }\n"
		"}\n");
	struct theme *t = load(tmp);
	CHECK(warnings == 2); /* Wibble, Colour */
	const struct theme_button *m = &t->buttons[THEME_BUTTON_MAXIMIZE];
	CHECK(m->shown && m->from_right && m->x == 30);
	CHECK(cairo_image_surface_get_width(m->image[THEME_BUTTON_HOVER]) == 10);
	CHECK(m->image[THEME_BUTTON_HOVER] != m->image[THEME_BUTTON_NORMAL]);
	CHECK(m->image[THEME_BUTTON_TOGGLED] != m->image[THEME_BUTTON_NORMAL]);
	/* Toggled hover and unfocused stay toggled. */
	CHECK(m->image[THEME_BUTTON_TOGGLED + THEME_BUTTON_HOVER] ==
		m->image[THEME_BUTTON_TOGGLED]);
	CHECK(m->image[THEME_BUTTON_TOGGLED + THEME_BUTTON_UNFOCUSED] ==
		m->image[THEME_BUTTON_TOGGLED]);
	const struct theme_button *sh = &t->buttons[THEME_BUTTON_SHADE];
	CHECK(sh->image[THEME_BUTTON_UNFOCUSED] == sh->image[THEME_BUTTON_NORMAL]);
	CHECK(sh->image[THEME_BUTTON_UNFOCUSED_HOVER] ==
		sh->image[THEME_BUTTON_HOVER]);
	CHECK(sh->image[THEME_BUTTON_TOGGLED + THEME_BUTTON_HOVER] ==
		sh->image[THEME_BUTTON_HOVER]);
	CHECK(sh->image[THEME_BUTTON_PRESSED] == sh->image[THEME_BUTTON_NORMAL]);
	CHECK(t->buttons[THEME_BUTTON_MINIMIZE].shown);
	CHECK(!t->buttons[THEME_BUTTON_MENU].shown);
	CHECK(t->buttons[THEME_BUTTON_CLOSE].shown == false);
	CHECK(theme_button_state(false, true, false, true) ==
		THEME_BUTTON_TOGGLED + THEME_BUTTON_UNFOCUSED_HOVER);
	theme_destroy(t);
	unlink(path);
}

static void test_variants(void) {
	fresh_copy();
	write_conf(
		"Frame { Focused = \"frame-focused.png\" Border = \"4 30 4 4\" }\n"
		"Title { Focused = \"#ffffff\" }\n"
		"Buttons { Close { Normal = \"close-normal.png\" }\n"
		"          Maximize { Normal = \"close-normal.png\" } }\n"
		"Variant Dialog { Buttons { Maximize { } } }\n"
		"Variant Maximized { Frame { Border = \"0 30 0 0\" } }\n"
		"Variant Urgent { Title { Focused = \"#ff0000\" Wibble = \"1\" } }\n"
		"Variant Sideways { Frame { Border = \"1\" } }\n"
		"Variant Shaded { Nope = \"1\" }\n");
	struct theme *t = load(tmp);
	CHECK(warnings == 3); /* Wibble, Sideways, Nope */
	const struct theme *d = t->variants[THEME_VARIANT_DIALOG];
	const struct theme *m = t->variants[THEME_VARIANT_MAXIMIZED];
	const struct theme *u = t->variants[THEME_VARIANT_URGENT];
	CHECK(d && m && u);
	CHECK(t->variants[THEME_VARIANT_SHADED] != NULL); /* only a bad key */
	CHECK(!t->variants[THEME_VARIANT_BORDERLESS]);
	if (d && m && u) {
		CHECK(t->buttons[THEME_BUTTON_MAXIMIZE].shown);
		CHECK(!d->buttons[THEME_BUTTON_MAXIMIZE].shown);
		CHECK(d->buttons[THEME_BUTTON_CLOSE].shown);
		CHECK(t->border.left == 4 && m->border.left == 0 &&
			m->border.top == 30);
		CHECK(m->buttons[THEME_BUTTON_MAXIMIZE].shown);
		CHECK(u->title.focused.r > 0.9 && u->title.focused.g < 0.1);
		CHECK(t->title.focused.g > 0.9);
		unsigned both = 1u << THEME_VARIANT_URGENT |
			1u << THEME_VARIANT_DIALOG;
		CHECK(theme_pick(t, both) == u);
		CHECK(theme_pick(t, 1u << THEME_VARIANT_DIALOG) == d);
		CHECK(theme_pick(t, 1u << THEME_VARIANT_BORDERLESS) == t);
		CHECK(theme_pick(t, 0) == t);
	}
	theme_destroy(t);
}

int main(int argc, char *argv[]) {
	if (argc < 2) {
		fprintf(stderr, "usage: test_theme SMOKE_DIR\n");
		return 2;
	}
	smoke = argv[1];
	snprintf(tmp, sizeof(tmp), "%s/trinitywm-theme-XXXXXX",
		getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp");
	if (!mkdtemp(tmp)) {
		perror("mkdtemp");
		return 2;
	}
	test_smoke();
	test_missing_pictures();
	test_broken_picture();
	test_broken_conf();
	test_fill_attention();
	test_popup();
	test_search();
	test_buttons();
	test_variants();
	for (int i = 0; files[i]; i++) {
		char path[512];
		snprintf(path, sizeof(path), "%s/%s", tmp, files[i]);
		unlink(path);
	}
	rmdir(tmp);
	if (failures == 0) {
		printf("theme: all tests passed\n");
	}
	return failures == 0 ? 0 : 1;
}
