// SPDX-License-Identifier: GPL-2.0-or-later
/* Tests for snapping. */
#include "../src/snap.h"

#include <stdio.h>

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { \
		fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
		failures++; \
	} \
} while (0)

static const struct snap_config cfg = {10, 20, 8, 0};

static struct snap_input screen_only(void) {
	return (struct snap_input){
		.area = {0, 30, 1000, 770}, .screen = {0, 0, 1000, 800}};
}

static void test_edges(void) {
	struct snap_input in = screen_only();
	struct snap_box prev = {100, 100, 200, 100}, w = prev;
	/* Near the left edge: pulled onto it. */
	w.x = 7;
	snap_move(&in, &cfg, prev, &w);
	CHECK(w.x == 0 && w.y == 100);
	/* Far from everything: left alone. */
	w = (struct snap_box){400, 400, 200, 100};
	snap_move(&in, &cfg, prev, &w);
	CHECK(w.x == 400 && w.y == 400);
	/* Pushed 15 px off the left edge: held by resist (20). */
	prev.x = 0;
	w = prev;
	w.x = -15;
	snap_move(&in, &cfg, prev, &w);
	CHECK(w.x == 0);
	/* Pushed 25 px off: let go. */
	w.x = -25;
	snap_move(&in, &cfg, prev, &w);
	CHECK(w.x == -25);
	/* Two tiers: near the panel's edge (30) it snaps there, and near
	 * the top of the screen there. */
	w = (struct snap_box){100, 35, 200, 100};
	snap_move(&in, &cfg, (struct snap_box){100, 100, 200, 100}, &w);
	CHECK(w.y == 30);
	w.y = 4;
	snap_move(&in, &cfg, (struct snap_box){100, 30, 200, 100}, &w);
	CHECK(w.y == 0);
	/* The right edge snaps too. */
	w = (struct snap_box){795, 300, 200, 100};
	snap_move(&in, &cfg, (struct snap_box){700, 300, 200, 100}, &w);
	CHECK(w.x == 800);
}

static void test_windows(void) {
	struct snap_box other = {500, 300, 200, 200};
	struct snap_input in = screen_only();
	in.others = &other;
	in.nothers = 1;
	/* Beside it, 5 px from its left side: pulled against it. */
	struct snap_box w = {295, 350, 200, 100};
	snap_move(&in, &cfg, (struct snap_box){200, 350, 200, 100}, &w);
	CHECK(w.x == 300);
	/* Well above it, its side doesn't count. */
	w = (struct snap_box){295, 100, 100, 100};
	snap_move(&in, &cfg, (struct snap_box){200, 100, 100, 100}, &w);
	CHECK(w.x == 295);
	/* Window resist is 0: no hold when pushed across. */
	w = (struct snap_box){310, 350, 200, 100};
	snap_move(&in, &cfg, (struct snap_box){300, 350, 200, 100}, &w);
	CHECK(w.x == 310);
}

static void test_resize(void) {
	struct snap_input in = screen_only();
	/* The right edge, dragged to 994: pulled to 1000; left stays. */
	struct snap_box prev = {100, 100, 500, 300}, w = {100, 100, 894, 300};
	snap_resize(&in, &cfg, SNAP_RIGHT, prev, &w);
	CHECK(w.x == 100 && w.width == 900);
	/* The top edge, dragged to 34: pulled to the panel at 30. */
	w = (struct snap_box){100, 34, 500, 366};
	snap_resize(&in, &cfg, SNAP_TOP, prev, &w);
	CHECK(w.y == 30 && w.y + w.height == 400);
	/* An edge not dragged is never moved. */
	w = (struct snap_box){5, 100, 500, 300};
	snap_resize(&in, &cfg, SNAP_RIGHT, (struct snap_box){5, 100, 500, 300}, &w);
	CHECK(w.x == 5);
}

static void test_next_line(void) {
	struct snap_box other = {500, 200, 100, 100};
	struct snap_input in = screen_only();
	in.others = &other;
	in.nothers = 1;
	struct snap_box b = {100, 220, 200, 50};
	/* Right: to the window beside it, then past its far side. */
	CHECK(snap_next_line(&in, b, SNAP_RIGHT) == 500);
	b.x = 300;
	CHECK(snap_next_line(&in, b, SNAP_RIGHT) == 600);
	b.x = 400;
	CHECK(snap_next_line(&in, b, SNAP_RIGHT) == 1000);
	/* Left: the screen edge. */
	CHECK(snap_next_line(&in, b, SNAP_LEFT) == 0);
	/* Up: the window's top, the panel's edge, then the screen's. */
	CHECK(snap_next_line(&in, b, SNAP_TOP) == 200);
	b.x = 0;
	CHECK(snap_next_line(&in, b, SNAP_TOP) == 30);
	b.y = 30;
	CHECK(snap_next_line(&in, b, SNAP_TOP) == 0);
	/* A window not beside it is passed by. */
	b = (struct snap_box){100, 400, 200, 50};
	CHECK(snap_next_line(&in, b, SNAP_RIGHT) == 1000);
	/* Nothing further: stays. */
	b.x = 800;
	CHECK(snap_next_line(&in, b, SNAP_RIGHT) == 1000);
	b.x = 0;
	b.y = 0;
	CHECK(snap_next_line(&in, b, SNAP_TOP) == 0);
}

int main(void) {
	test_edges();
	test_windows();
	test_resize();
	test_next_line();
	if (failures) {
		fprintf(stderr, "%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
