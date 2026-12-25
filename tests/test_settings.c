// SPDX-License-Identifier: GPL-2.0-or-later
/* Tests for settings.c. With one argument, also loads that file (the shipped
 * trinitywm.conf) and expects no warnings. */
#include <linux/input-event-codes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/settings.h"

static int failures;
static int nwarn;
static int last_line;

#define CHECK(cond) do { if (!(cond)) { \
	fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #cond); \
	failures++; } } while (0)

static void on_warn(void *data, const char *name, int line, const char *msg) {
	nwarn++;
	last_line = line;
	if (data) {
		fprintf(stderr, "  %s:%d: %s\n", name, line, msg);
	}
}

static void load(struct settings *s, const char *text, bool nested) {
	struct conf conf;
	nwarn = 0;
	last_line = 0;
	conf_parse_string(&conf, text, "test", on_warn, NULL);
	settings_load(s, &conf, nested, "test", on_warn, NULL);
	conf_finish(&conf);
}

#define NONE (-1)

static int key(const struct settings *s, uint32_t mods,
		xkb_keysym_t sym) {
	const struct key_binding *b = settings_find_key(s, mods, sym);
	return b ? (int)b->actions.v[0].type : NONE;
}

static int button(const struct settings *s, uint32_t mods,
		uint32_t btn) {
	const struct mouse_binding *b = settings_find_button(s, mods, btn);
	return b ? (int)b->actions.v[0].type : NONE;
}

#define SUPER SETTINGS_MOD_SUPER
#define SHIFT SETTINGS_MOD_SHIFT
#define CA (SETTINGS_MOD_CTRL | SETTINGS_MOD_ALT)

static void test_defaults(void) {
	struct settings s;
	load(&s, "", false);
	CHECK(nwarn == 0);
	CHECK(strcmp(s.theme, "reliquary") == 0);
	CHECK(strcmp(s.terminal, "foot") == 0);
	CHECK(s.mod == SUPER);
	CHECK(key(&s, SUPER, XKB_KEY_Return) == ACTION_TERMINAL);
	CHECK(key(&s, SUPER, XKB_KEY_q) == ACTION_CLOSE);
	CHECK(key(&s, SUPER, XKB_KEY_Q) == ACTION_CLOSE);
	CHECK(key(&s, SUPER | SHIFT, XKB_KEY_E) == ACTION_EXIT);
	CHECK(key(&s, SUPER | SHIFT, XKB_KEY_e) == ACTION_EXIT);
	CHECK(key(&s, SUPER, XKB_KEY_e) == NONE);
	CHECK(key(&s, 0, XKB_KEY_q) == NONE);
	/* Caps Lock (2) and Num Lock (16) don't get in the way. */
	CHECK(key(&s, SUPER | 2 | 16, XKB_KEY_q) == ACTION_CLOSE);
	CHECK(button(&s, SUPER, BTN_LEFT) == ACTION_MOVE);
	CHECK(button(&s, SUPER, BTN_RIGHT) == ACTION_RESIZE);
	CHECK(button(&s, SUPER, BTN_MIDDLE) == NONE);
	settings_finish(&s);

	load(&s, "", true);
	CHECK(s.mod == CA);
	CHECK(key(&s, CA, XKB_KEY_q) == ACTION_CLOSE);
	CHECK(key(&s, SUPER, XKB_KEY_q) == NONE);
	CHECK(button(&s, CA, BTN_LEFT) == ACTION_MOVE);
	settings_finish(&s);
}

static void test_user(void) {
	struct settings s;
	/* Keys comes before General: Mod must still mean Alt. */
	load(&s,
		"Keys {\n"
		"  Mod+Q = \"None\"\n"
		"  Mod+W = \"Close\"\n"
		"  mod+shift+e = \"none\"\n"
		"  Ctrl+Alt+Delete = \"Quit\"\n"
		"  Mod+B = \"Exec   firefox --new-window\"\n"
		"  Mod+F5 = \"Exec a\"\n"
		"  Mod+F5 = \"Exec b\"\n"
		"}\n"
		"Mouse { Mod+Left = \"None\"  Mod+Middle = \"Move\" }\n"
		"General { Modifier = \"Alt\"  Terminal = \"xterm -e top\"\n"
		"  Theme = \"other\" }\n",
		false);
	CHECK(nwarn == 0);
	CHECK(s.mod == SETTINGS_MOD_ALT);
	CHECK(strcmp(s.terminal, "xterm -e top") == 0);
	CHECK(strcmp(s.theme, "other") == 0);
	uint32_t alt = SETTINGS_MOD_ALT;
	CHECK(key(&s, alt, XKB_KEY_q) == NONE);
	CHECK(key(&s, alt, XKB_KEY_w) == ACTION_CLOSE);
	CHECK(key(&s, alt | SHIFT, XKB_KEY_e) == NONE);
	CHECK(key(&s, alt, XKB_KEY_Return) == ACTION_TERMINAL);
	CHECK(key(&s, CA, XKB_KEY_Delete) == ACTION_EXIT);
	const struct key_binding *b = settings_find_key(&s, alt, XKB_KEY_b);
	CHECK(b && b->actions.v[0].type == ACTION_EXECUTE &&
		strcmp(b->actions.v[0].arg, "firefox --new-window") == 0);
	b = settings_find_key(&s, alt, XKB_KEY_F5);
	CHECK(b && strcmp(b->actions.v[0].arg, "b") == 0);
	CHECK(button(&s, alt, BTN_LEFT) == NONE);
	CHECK(button(&s, alt, BTN_MIDDLE) == ACTION_MOVE);
	CHECK(button(&s, alt, BTN_RIGHT) == ACTION_RESIZE);
	settings_finish(&s);

	/* Only the Modifier for the current mode is used. */
	load(&s, "General { Modifier = \"Alt\" NestedModifier = \"Super+Shift\" }",
		true);
	CHECK(nwarn == 0);
	CHECK(s.mod == (SUPER | SHIFT));
	settings_finish(&s);
}

/* Each case has one mistake on line 2; the good shortcut after it loads. */
static void test_mistakes(void) {
	static const char *cases[] = {
		"Keys {\n Mod+Q+W = \"Close\"\n",
		"Keys {\n Mod+Shift = \"Close\"\n",
		"Keys {\n Mod+Nope = \"Close\"\n",
		"Keys {\n Mod++Q = \"Close\"\n",
		"Keys {\n Mod+Q = \"Destroy\"\n",
		"Keys {\n Mod+Q = \"Move\"\n",
		"Keys {\n Mod+Q = \"Exec\"\n",
		"Keys {\n Mod+Q = \"Execfoo\"\n",
		"Mouse {\n Mod+Left = \"Iconify\"\n",
		"Mouse {\n Mod+Back = \"Move\"\n",
		"Mouse {\n Mod+Left+Right = \"Move\"\n",
		"General {\n Modifier = \"Hyper\"\n",
		"General {\n Modifier = \"Mod\"\n",
		"General {\n Modifier = \"\"\n",
		"General {\n Terminal = \"\"\n",
		"General {\n Colour = \"red\"\n",
		"Windows {\n A = \"b\"\n B = \"c\"\n",
	};
	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
		char text[256];
		snprintf(text, sizeof(text), "%s}\n"
			"Keys { Mod+W = \"Quit\" }\n", cases[i]);
		struct settings s;
		load(&s, text, false);
		if (nwarn != 1 || last_line != 2) {
			fprintf(stderr, "case %zu: %d warnings, last on line %d\n",
				i, nwarn, last_line);
			failures++;
		}
		CHECK(s.mod == SUPER);
		CHECK(strcmp(s.terminal, "foot") == 0);
		CHECK(key(&s, SUPER, XKB_KEY_q) == ACTION_CLOSE);
		CHECK(key(&s, SUPER, XKB_KEY_w) == ACTION_EXIT);
		CHECK(button(&s, SUPER, BTN_LEFT) == ACTION_MOVE);
		settings_finish(&s);
	}
}

static void test_mods_str(void) {
	char buf[32];
	CHECK(strcmp(settings_mods_str(CA, buf, sizeof(buf)), "Ctrl+Alt") == 0);
	CHECK(strcmp(settings_mods_str(SUPER | SHIFT, buf, sizeof(buf)),
		"Shift+Super") == 0);
}

static void test_file(const char *path) {
	struct conf conf;
	struct settings s;
	nwarn = 0;
	CHECK(conf_parse_file(&conf, path, on_warn, "print"));
	settings_load(&s, &conf, true, path, on_warn, "print");
	CHECK(nwarn == 0);
	CHECK(s.mod == CA);
	CHECK(key(&s, CA | SHIFT, XKB_KEY_e) == ACTION_EXIT);
	settings_finish(&s);
	settings_load(&s, &conf, false, path, on_warn, "print");
	CHECK(s.mod == SUPER);
	settings_finish(&s);
	conf_finish(&conf);
}

int main(int argc, char *argv[]) {
	test_defaults();
	test_user();
	test_mistakes();
	test_mods_str();
	if (argc > 1) {
		test_file(argv[1]);
	}
	if (failures) {
		fprintf(stderr, "%d failures\n", failures);
		return 1;
	}
	printf("settings tests passed\n");
	return 0;
}
