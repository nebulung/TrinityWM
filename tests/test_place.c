// SPDX-License-Identifier: GPL-2.0-or-later
/* Tests for placement methods. */
#include "../src/place.h"

#include <stdio.h>

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { \
		fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
		failures++; \
	} \
} while (0)

static struct place_list list(const char *text) {
	struct place_list l = {0};
	CHECK(place_parse(text, &l, NULL, 0));
	return l;
}

static void test_parse(void) {
	struct place_list l = list("CenteredOnParent, smart  UnderMouse");
	CHECK(l.len == 3 && l.method[0] == PLACE_CENTERED_ON_PARENT &&
		l.method[1] == PLACE_SMART && l.method[2] == PLACE_UNDER_MOUSE);
	char bad[16];
	CHECK(!place_parse("Smart Cascade", &l, bad, sizeof(bad)));
	CHECK(l.len == 3); /* untouched */
	CHECK(bad[0] == 'C' && bad[7] == '\0');
	CHECK(!place_parse("  ", &l, NULL, 0));
	CHECK(!place_parse("Smart Smart Smart Smart Smart Smart Smart Smart "
		"Smart", &l, NULL, 0));
}

static void test_smart(void) {
	struct place_box others[] = { { 0, 0, 500, 400 } };
	struct place_input in = { .area = { 0, 0, 1000, 800 },
		.width = 400, .height = 300, .others = others, .nothers = 1 };
	struct place_list smart = list("Smart");
	struct place_box r = place_window(&in, &smart);
	/* Right of the window there, at the top. */
	CHECK(r.x == 500 && r.y == 0 && r.width == 400 && r.height == 300);

	/* Nothing free: the least covered spot. */
	struct place_box full[] = { { 0, 0, 1000, 700 } };
	in.others = full;
	r = place_window(&in, &smart);
	CHECK(r.y == 500 && r.x == 0);

	/* Smart fails over to the next method when nothing is free. */
	struct place_list two = list("Smart Centered");
	r = place_window(&in, &two);
	CHECK(r.x == 300 && r.y == 250);

	/* An empty screen: the top left. */
	in.nothers = 0;
	r = place_window(&in, &smart);
	CHECK(r.x == 0 && r.y == 0);
}

static void test_others(void) {
	struct place_input in = { .area = { 100, 50, 1000, 800 },
		.width = 200, .height = 100, .cursor_x = 1090, .cursor_y = 60 };
	struct place_box r;
	struct place_list l = list("CenteredOnParent UnderMouse");
	r = place_window(&in, &l); /* no parent: under the pointer, kept on */
	CHECK(r.x == 900 && r.y == 50);
	in.has_parent = true;
	in.parent = (struct place_box){ 300, 300, 400, 300 };
	r = place_window(&in, &l);
	CHECK(r.x == 400 && r.y == 400);
	l = list("MouseNotUnder");
	r = place_window(&in, &l); /* pointer top right: bottom left */
	CHECK(r.x == 100 && r.y == 750);
	/* Too big: shrunk to the screen. */
	in.width = 5000;
	in.height = 10;
	l = list("Centered");
	r = place_window(&in, &l);
	CHECK(r.x == 100 && r.width == 1000 && r.y == 445);
}

static void test_keep_visible(void) {
	struct place_box a = {0, 0, 1000, 800}, r;
	r = place_keep_visible((struct place_box){-950, 100, 400, 300}, a, true);
	CHECK(r.x == -360 && r.y == 100); /* 40 px (a tenth) left on screen */
	r = place_keep_visible((struct place_box){995, 795, 50, 50}, a, true);
	CHECK(r.x == 992 && r.y == 792); /* small: 8 px */
	r = place_keep_visible((struct place_box){10, -50, 400, 300}, a, true);
	CHECK(r.y == 0); /* titlebar not above the top */
	r = place_keep_visible((struct place_box){10, -50, 400, 300}, a, false);
	CHECK(r.y == -50);
	r = place_keep_visible((struct place_box){100, 100, 400, 300}, a, true);
	CHECK(r.x == 100 && r.y == 100); /* already fine: untouched */
}

int main(void) {
	test_parse();
	test_smart();
	test_others();
	test_keep_visible();
	if (failures) {
		return 1;
	}
	printf("place: all passed\n");
	return 0;
}
