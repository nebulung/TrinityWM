// SPDX-License-Identifier: GPL-2.0-or-later
/* Tests for settings.c. With one argument, also loads that file (the shipped
 * trinitywm.conf) and expects no warnings. */
#define _POSIX_C_SOURCE 200809L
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

static const struct key_binding *find(const struct settings *s, int chain,
		uint32_t mods, xkb_keysym_t sym) {
	int i = settings_find_key(s, chain, mods, sym);
	return i < 0 ? NULL : &s->keys[i];
}

/* The first action of a top-level key. */
static int key(const struct settings *s, uint32_t mods,
		xkb_keysym_t sym) {
	const struct key_binding *b = find(s, -1, mods, sym);
	return b && !b->chain ? (int)b->actions.v[0].type : NONE;
}

/* The last action of a mouse binding, after fallback. */
static int mouse(const struct settings *s, enum mouse_context ctx,
		enum mouse_event ev, uint32_t mods, uint32_t btn) {
	const struct mouse_binding *b = settings_find_mouse(s, ctx, ev, mods, btn);
	return b ? (int)b->actions.v[b->actions.len - 1].type : NONE;
}

/* A Frame binding: Mod+drag and the like. */
#define button(s, ev, mods, btn) mouse(s, MOUSE_FRAME, ev, mods, btn)
#define PRESS MOUSE_PRESS
#define DRAG MOUSE_DRAG

#define SUPER SETTINGS_MOD_SUPER
#define SHIFT SETTINGS_MOD_SHIFT
#define CA (SETTINGS_MOD_CTRL | SETTINGS_MOD_ALT)

static void test_defaults(void) {
	struct settings s;
	load(&s, "", false);
	CHECK(nwarn == 0);
	CHECK(strcmp(s.theme, "smoke") == 0);
	CHECK(strcmp(s.terminal, "foot") == 0);
	CHECK(s.mod == SUPER);
	CHECK(key(&s, SUPER, XKB_KEY_Return) == ACTION_TERMINAL);
	CHECK(key(&s, SUPER, XKB_KEY_q) == ACTION_CLOSE);
	CHECK(key(&s, SUPER, XKB_KEY_Q) == ACTION_CLOSE);
	CHECK(key(&s, SUPER | SHIFT, XKB_KEY_E) == ACTION_EXIT);
	CHECK(key(&s, SUPER | SHIFT, XKB_KEY_e) == ACTION_EXIT);
	CHECK(key(&s, SUPER, XKB_KEY_e) == NONE);
	CHECK(key(&s, 0, XKB_KEY_q) == NONE);
	CHECK(key(&s, SUPER, XKB_KEY_n) == ACTION_NEXTWINDOW);
	CHECK(key(&s, SUPER, XKB_KEY_p) == ACTION_PREVIOUSWINDOW);
	CHECK(key(&s, SETTINGS_MOD_ALT, XKB_KEY_Tab) == ACTION_NEXTWINDOW);
	CHECK(key(&s, SETTINGS_MOD_ALT | SETTINGS_MOD_SHIFT, XKB_KEY_Tab) ==
		ACTION_PREVIOUSWINDOW);
	/* Caps Lock (2) and Num Lock (16) don't get in the way. */
	CHECK(key(&s, SUPER | 2 | 16, XKB_KEY_q) == ACTION_CLOSE);
	CHECK(button(&s, DRAG, SUPER, BTN_LEFT) == ACTION_MOVE);
	CHECK(button(&s, DRAG, SUPER, BTN_RIGHT) == ACTION_RESIZE);
	CHECK(button(&s, PRESS, SUPER, BTN_LEFT) == ACTION_RAISE);
	CHECK(button(&s, DRAG, SUPER, BTN_MIDDLE) == NONE);
	settings_finish(&s);

	load(&s, "", true);
	CHECK(s.mod == CA);
	CHECK(key(&s, CA, XKB_KEY_q) == ACTION_CLOSE);
	CHECK(key(&s, SUPER, XKB_KEY_q) == NONE);
	CHECK(button(&s, DRAG, CA, BTN_LEFT) == ACTION_MOVE);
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
	const struct key_binding *b = find(&s, -1, alt, XKB_KEY_b);
	CHECK(b && b->actions.v[0].type == ACTION_EXECUTE &&
		strcmp(b->actions.v[0].arg, "firefox --new-window") == 0);
	b = find(&s, -1, alt, XKB_KEY_F5);
	CHECK(b && strcmp(b->actions.v[0].arg, "b") == 0);
	CHECK(button(&s, PRESS, alt, BTN_LEFT) == NONE);
	CHECK(button(&s, DRAG, alt, BTN_LEFT) == ACTION_MOVE);
	CHECK(button(&s, PRESS, alt, BTN_MIDDLE) == ACTION_MOVE);
	CHECK(button(&s, DRAG, alt, BTN_RIGHT) == ACTION_RESIZE);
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
		"Keys {\n Mod+Q = \"GroupingDrag\"\n",
		"Keys {\n Mod+Q = \"Exec\"\n",
		"Keys {\n Mod+Q = \"Execfoo\"\n",
		"Mouse {\n Mod+Left = \"Kill\"\n",
		"Mouse {\n Mod+Wheel = \"Move\"\n",
		"Mouse {\n Titlebar { Push { Left = \"Move\" } }\n",
		"Mouse {\n Middle { Press { Left = \"Move\" } }\n",
		"Mouse {\n Titlebar { Left = \"Move\" }\n",
		"Mouse {\n Titlebar { Enter { Any = \"Focus\" } }\n",
		"Mouse {\n Frame { Enter { Left = \"Focus\" } }\n",
		"Keys {\n W-X-a = \"Close\"\n",
		"Keys {\n Chroot = \"yes\"\n",
		"Keys {\n C-x { Chroot = \"maybe\" }\n",
		"Keys {\n C-x { b = \"Exit\" } C-x = \"Close\"\n",
		"General {\n ChainTimeout = \"soon\"\n",
		"General {\n ChainQuitKey = \"C-Nope\"\n",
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
		CHECK(button(&s, DRAG, SUPER, BTN_LEFT) == ACTION_MOVE);
		settings_finish(&s);
	}
}

static void test_key_forms(void) {
	struct settings s;
	load(&s,
		"Keys {\n"
		"  W-S-a = \"Close\"\n"           /* Openbox */
		"  \"Mod4 Shift b\" = \"Close\"\n" /* PekWM */
		"  \"Ctrl   Mod1 c\" = \"Close\"\n"
		"  C-A-Delete = \"Exit\"\n"
		"  Mod-d = \"Close\"\n"
		"  Ctrl+A = \"Close\"\n"           /* A is the key here */
		"  s = \"Close\"\n"
		"  minus = \"Close\"\n"
		"}\n", false);
	CHECK(nwarn == 0);
	CHECK(key(&s, SUPER | SHIFT, XKB_KEY_a) == ACTION_CLOSE);
	CHECK(key(&s, SUPER | SHIFT, XKB_KEY_b) == ACTION_CLOSE);
	CHECK(key(&s, CA, XKB_KEY_c) == ACTION_CLOSE);
	CHECK(key(&s, CA, XKB_KEY_Delete) == ACTION_EXIT);
	CHECK(key(&s, SUPER, XKB_KEY_d) == ACTION_CLOSE);
	CHECK(key(&s, SETTINGS_MOD_CTRL, XKB_KEY_a) == ACTION_CLOSE);
	CHECK(key(&s, 0, XKB_KEY_s) == ACTION_CLOSE);
	CHECK(key(&s, 0, XKB_KEY_minus) == ACTION_CLOSE);
	char buf[64];
	CHECK(strcmp(settings_key_str(CA | SHIFT | SUPER, XKB_KEY_x, buf,
		sizeof(buf)), "C-A-S-W-x") == 0);
	settings_finish(&s);
}

static void test_chains(void) {
	struct settings s;
	load(&s,
		"General { ChainQuitKey = \"Escape\" ChainTimeout = \"Never\"\n"
		"  ChainPopupDelay = \"0\" }\n"
		"Keys {\n"
		"  C-x {\n"
		"    b = \"Execute firefox\"\n"
		"    r { Chroot = \"yes\"  Left = \"Lower\" }\n"
		"    C-x { C-x { q = \"Exit\" } }\n"
		"  }\n"
		"  Mod+Q { w = \"Close\" }\n" /* a later file may do this */
		"}\n", false);
	CHECK(nwarn == 0);
	CHECK(s.chain_quit_mods == 0 && s.chain_quit_sym == XKB_KEY_Escape);
	CHECK(s.chain_timeout == 0 && s.chain_popup_delay == 0);
	int cx = settings_find_key(&s, -1, SETTINGS_MOD_CTRL, XKB_KEY_x);
	CHECK(cx >= 0 && s.keys[cx].chain && !s.keys[cx].chroot);
	const struct key_binding *b = find(&s, cx, 0, XKB_KEY_b);
	CHECK(b && b->actions.v[0].type == ACTION_EXECUTE);
	CHECK(find(&s, -1, 0, XKB_KEY_b) == NULL);
	int r = settings_find_key(&s, cx, 0, XKB_KEY_r);
	CHECK(r >= 0 && s.keys[r].chain && s.keys[r].chroot);
	CHECK(find(&s, r, 0, XKB_KEY_Left) != NULL);
	int c2 = settings_find_key(&s, cx, SETTINGS_MOD_CTRL, XKB_KEY_x);
	int c3 = c2 < 0 ? -1 : settings_find_key(&s, c2, SETTINGS_MOD_CTRL,
		XKB_KEY_x);
	CHECK(c3 >= 0 && find(&s, c3, 0, XKB_KEY_q) != NULL);
	/* The built-in Mod+Q became a chain. */
	int mq = settings_find_key(&s, -1, SUPER, XKB_KEY_q);
	CHECK(mq >= 0 && s.keys[mq].chain);
	CHECK(find(&s, mq, 0, XKB_KEY_w) != NULL);
	settings_finish(&s);

	/* A chain can't be a key in the same file; the later line is
	 * skipped. */
	load(&s, "Keys {\n C-x = \"Close\"\n C-x { b = \"Exit\" }\n}\n",
		false);
	CHECK(nwarn == 1 && last_line == 3);
	CHECK(key(&s, SETTINGS_MOD_CTRL, XKB_KEY_x) == ACTION_CLOSE);
	settings_finish(&s);
}

static void test_mouse(void) {
	struct settings s;
	load(&s,
		"General { DoubleClickTime = \"300\" DragThreshold = \"5\" }\n"
		"Mouse {\n"
		"  Top { DoubleClick { Left = \"Lower\" } }\n"
		"  Titlebar { DoubleClick { Left = \"Close\" } Press { Up = \"Lower\" } }\n"
		"  Close { DoubleClick { Left = \"None\" } }\n"
		"  Frame { Enter { Any = \"Focus\" } Leave { S = \"Lower\" } }\n"
		"  Root { Click { \"Mod4 Right\" = \"Terminal\" } }\n"
		"}\n", false);
	CHECK(nwarn == 0);
	CHECK(s.double_click_time == 300 && s.drag_threshold == 5);
	/* A corner falls back to its edge, a button to Titlebar. */
	CHECK(mouse(&s, MOUSE_TLCORNER, MOUSE_DOUBLECLICK, 0, BTN_LEFT) ==
		ACTION_LOWER);
	CHECK(mouse(&s, MOUSE_ICONIFY, MOUSE_DOUBLECLICK, 0, BTN_LEFT) ==
		ACTION_CLOSE);
	CHECK(mouse(&s, MOUSE_BORDER, MOUSE_DRAG, 0, BTN_LEFT) == ACTION_MOVE);
	/* None stops the fallback. */
	CHECK(mouse(&s, MOUSE_CLOSE, MOUSE_DOUBLECLICK, 0, BTN_LEFT) == NONE);
	CHECK(mouse(&s, MOUSE_TITLEBAR, MOUSE_PRESS, 0, SETTINGS_BUTTON_UP) ==
		ACTION_LOWER);
	/* Everything on a window falls back to Frame. */
	CHECK(mouse(&s, MOUSE_CLIENT, MOUSE_DRAG, SUPER, BTN_LEFT) == ACTION_MOVE);
	CHECK(mouse(&s, MOUSE_CLIENT, MOUSE_PRESS, 0, BTN_LEFT) == ACTION_RAISE);
	CHECK(mouse(&s, MOUSE_CLIENT, MOUSE_DRAG, 0, BTN_LEFT) == NONE);
	CHECK(mouse(&s, MOUSE_FRAME, MOUSE_ENTER, SHIFT | SUPER, 0) ==
		ACTION_FOCUS);
	CHECK(mouse(&s, MOUSE_FRAME, MOUSE_LEAVE, SHIFT, 0) == ACTION_LOWER);
	CHECK(mouse(&s, MOUSE_FRAME, MOUSE_LEAVE, 0, 0) == NONE);
	CHECK(mouse(&s, MOUSE_ROOT, MOUSE_CLICK, SUPER, BTN_RIGHT) ==
		ACTION_TERMINAL);
	/* Root has no fallback. */
	CHECK(mouse(&s, MOUSE_ROOT, MOUSE_DRAG, SUPER, BTN_LEFT) == NONE);
	settings_finish(&s);
}

static void test_mods_str(void) {
	char buf[32];
	CHECK(strcmp(settings_mods_str(CA, buf, sizeof(buf)), "Ctrl+Alt") == 0);
	CHECK(strcmp(settings_mods_str(SUPER | SHIFT, buf, sizeof(buf)),
		"Shift+Super") == 0);
}

static void test_focus(void) {
	struct settings s;
	load(&s, "", false);
	CHECK(s.focus_new && s.focus_new_child);
	CHECK(s.focus_delay == 0);
	CHECK(s.raise_after_close == SETTINGS_RAISE_NEVER);
	settings_finish(&s);
	load(&s, "General { FocusNew = \"no\" FocusNewChild = \"false\"\n"
		"FocusDelay = \"250\" RaiseAfterClose = \"ifcovered\" }", false);
	CHECK(nwarn == 0);
	CHECK(!s.focus_new && !s.focus_new_child);
	CHECK(s.focus_delay == 250);
	CHECK(s.raise_after_close == SETTINGS_RAISE_IF_COVERED);
	settings_finish(&s);
	load(&s, "General {\nFocusNew = \"maybe\"\nRaiseAfterClose = \"Often\"\n"
		"FocusDelay = \"-1\" }", false);
	CHECK(nwarn == 3);
	CHECK(s.focus_new && s.focus_delay == 0);
	CHECK(s.raise_after_close == SETTINGS_RAISE_NEVER);
	settings_finish(&s);
	load(&s, "Keys { A-u = \"Unfocus\" A-b = \"FocusToBottom\" }", false);
	CHECK(nwarn == 0);
	CHECK(key(&s, SETTINGS_MOD_ALT, XKB_KEY_u) == ACTION_UNFOCUS);
	CHECK(key(&s, SETTINGS_MOD_ALT, XKB_KEY_b) == ACTION_FOCUSTOBOTTOM);
	settings_finish(&s);
}

/* What the key that types q on a us keyboard types in s's keymap. */
static xkb_keysym_t q_key(const struct settings *s, xkb_layout_index_t group) {
	const xkb_keysym_t *syms;
	return s->keymap && xkb_keymap_key_get_syms_by_level(s->keymap, 24, group,
		0, &syms) == 1 ? syms[0] : 0;
}

static void test_keyboard(void) {
	struct settings s;
	unsetenv("XKB_DEFAULT_LAYOUT");
	unsetenv("XKB_DEFAULT_VARIANT");
	unsetenv("XKB_DEFAULT_OPTIONS");
	load(&s, "", false);
	CHECK(nwarn == 0);
	CHECK(q_key(&s, 0) == XKB_KEY_q);
	CHECK(s.repeat_rate == 25 && s.repeat_delay == 600);
	settings_finish(&s);
	load(&s, "Keyboard { Layout = \"us\" Variant = \"\" Options = \"\"\n"
		"RepeatRate = \"0\" RepeatDelay = \"200\" }", false);
	CHECK(nwarn == 0);
	CHECK(q_key(&s, 0) == XKB_KEY_q);
	CHECK(s.repeat_rate == 0 && s.repeat_delay == 200);
	settings_finish(&s);
	load(&s, "keyboard { layout = \"us,fr\" }", false);
	CHECK(nwarn == 0);
	CHECK(q_key(&s, 0) == XKB_KEY_q && q_key(&s, 1) == XKB_KEY_a);
	settings_finish(&s);
	/* A variant alone goes with the usual layout. */
	load(&s, "Keyboard { Variant = \"dvorak\" }", false);
	CHECK(nwarn == 0);
	CHECK(q_key(&s, 0) == XKB_KEY_apostrophe);
	settings_finish(&s);

	/* Each key left out uses its variable. */
	setenv("XKB_DEFAULT_LAYOUT", "fr", 1);
	load(&s, "", false);
	CHECK(q_key(&s, 0) == XKB_KEY_a);
	settings_finish(&s);
	load(&s, "Keyboard { Options = \"caps:escape\" }", false);
	CHECK(q_key(&s, 0) == XKB_KEY_a);
	settings_finish(&s);
	setenv("XKB_DEFAULT_LAYOUT", "us", 1);
	setenv("XKB_DEFAULT_VARIANT", "dvorak", 1);
	load(&s, "Keyboard { Layout = \"us\" }", false);
	CHECK(q_key(&s, 0) == XKB_KEY_apostrophe);
	settings_finish(&s);
	load(&s, "Keyboard { Variant = \"\" }", false);
	CHECK(q_key(&s, 0) == XKB_KEY_q);
	settings_finish(&s);

	/* Mistakes: one warning, and the variables' layout instead. */
	load(&s, "Keyboard {\nLayout = \"nowhere\" }", false);
	CHECK(nwarn == 1 && last_line == 2);
	CHECK(q_key(&s, 0) == XKB_KEY_apostrophe);
	settings_finish(&s);
	setenv("XKB_DEFAULT_LAYOUT", "nowhere", 1);
	load(&s, "Keyboard { Variant = \"nothing\" }", false);
	CHECK(nwarn == 1);
	CHECK(q_key(&s, 0) == XKB_KEY_q);
	settings_finish(&s);
	load(&s, "", false);
	CHECK(nwarn == 0);
	CHECK(q_key(&s, 0) == XKB_KEY_q);
	settings_finish(&s);
	unsetenv("XKB_DEFAULT_LAYOUT");
	unsetenv("XKB_DEFAULT_VARIANT");
	load(&s, "Keyboard {\nRepeatRate = \"fast\"\nRepeatDelay = \"0\"\n"
		"Model = \"pc104\" }", false);
	CHECK(nwarn == 3);
	CHECK(s.repeat_rate == 25 && s.repeat_delay == 600);
	settings_finish(&s);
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
	test_key_forms();
	test_chains();
	test_mouse();
	test_mods_str();
	test_focus();
	test_keyboard();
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
