/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Snapping, written for TrinityWM from the ideas in PekWM (attract and
 * resist, for edges and windows) and Openbox (two-tier screen edges). */
#include <stdlib.h>
#include "snap.h"

/* The best snap found so far for one edge of the window. */
struct best {
	int dist;  /* how far the edge moves to the line */
	int line;
	bool found;
};

/* Offer the line t to an edge that was at e0 and would go to e1. */
static void offer(struct best *b, int e0, int e1, int t,
		int attract, int resist) {
	int d = abs(e1 - t);
	bool ok = false;
	if (attract > 0 && d <= attract) {
		ok = true;
	}
	/* Crossing the line, in either direction, and not yet far past it. */
	if (resist > 0 && d < resist &&
			((e0 <= t && e1 > t) || (e0 >= t && e1 < t))) {
		ok = true;
	}
	if (ok && (!b->found || d < b->dist)) {
		b->found = true;
		b->dist = d;
		b->line = t;
	}
}

/* Do two spans [a, a+al) and [b, b+bl) overlap, or nearly (within gap)? */
static bool spans_meet(int a, int al, int b, int bl, int gap) {
	return a < b + bl + gap && b < a + al + gap;
}

/* Snap the low and high edges of one axis. lo0/hi0 are where they are,
 * lo/hi where they would go. pos/len are the other axis, to tell which
 * windows are beside this one. */
static void snap_axis(const struct snap_input *in,
		const struct snap_config *cfg, bool horizontal,
		int lo0, int hi0, int lo, int hi, int pos, int len,
		bool do_lo, bool do_hi, struct best *blo, struct best *bhi) {
	const struct snap_box *tiers[2] = {&in->area, &in->screen};
	for (int i = 0; i < 2; i++) {
		const struct snap_box *s = tiers[i];
		int s_lo = horizontal ? s->x : s->y;
		int s_hi = s_lo + (horizontal ? s->width : s->height);
		if ((horizontal ? s->width : s->height) <= 0) {
			continue;
		}
		if (do_lo) {
			offer(blo, lo0, lo, s_lo, cfg->edge_attract, cfg->edge_resist);
		}
		if (do_hi) {
			offer(bhi, hi0, hi, s_hi, cfg->edge_attract, cfg->edge_resist);
		}
	}
	int gap = cfg->window_attract > cfg->window_resist ?
		cfg->window_attract : cfg->window_resist;
	for (size_t i = 0; i < in->nothers; i++) {
		const struct snap_box *o = &in->others[i];
		int o_lo = horizontal ? o->x : o->y;
		int o_hi = o_lo + (horizontal ? o->width : o->height);
		int o_pos = horizontal ? o->y : o->x;
		int o_len = horizontal ? o->height : o->width;
		if (!spans_meet(pos, len, o_pos, o_len, gap)) {
			continue;
		}
		/* Side by side: this window's low edge against the other's
		 * high edge, and the other way round. */
		if (do_lo) {
			offer(blo, lo0, lo, o_hi,
				cfg->window_attract, cfg->window_resist);
		}
		if (do_hi) {
			offer(bhi, hi0, hi, o_lo,
				cfg->window_attract, cfg->window_resist);
		}
	}
}

void snap_move(const struct snap_input *in, const struct snap_config *cfg,
		struct snap_box prev, struct snap_box *want) {
	for (int h = 1; h >= 0; h--) {
		bool horizontal = h;
		int p0 = horizontal ? prev.x : prev.y;
		int *p = horizontal ? &want->x : &want->y;
		int len = horizontal ? want->width : want->height;
		struct best blo = {0}, bhi = {0};
		snap_axis(in, cfg, horizontal, p0, p0 + len, *p, *p + len,
			horizontal ? want->y : want->x,
			horizontal ? want->height : want->width,
			true, true, &blo, &bhi);
		if (blo.found && (!bhi.found || blo.dist <= bhi.dist)) {
			*p = blo.line;
		} else if (bhi.found) {
			*p = bhi.line - len;
		}
	}
}

void snap_resize(const struct snap_input *in, const struct snap_config *cfg,
		unsigned edges, struct snap_box prev, struct snap_box *want) {
	for (int h = 1; h >= 0; h--) {
		bool horizontal = h;
		bool do_lo = edges & (horizontal ? SNAP_LEFT : SNAP_TOP);
		bool do_hi = edges & (horizontal ? SNAP_RIGHT : SNAP_BOTTOM);
		if (!do_lo && !do_hi) {
			continue;
		}
		int *p = horizontal ? &want->x : &want->y;
		int *len = horizontal ? &want->width : &want->height;
		int lo0 = horizontal ? prev.x : prev.y;
		int hi0 = lo0 + (horizontal ? prev.width : prev.height);
		int lo = *p, hi = *p + *len;
		struct best blo = {0}, bhi = {0};
		snap_axis(in, cfg, horizontal, lo0, hi0, lo, hi,
			horizontal ? want->y : want->x,
			horizontal ? want->height : want->width,
			do_lo, do_hi, &blo, &bhi);
		if (do_lo && blo.found && blo.line < hi) {
			lo = blo.line;
		}
		if (do_hi && bhi.found && bhi.line > lo) {
			hi = bhi.line;
		}
		*p = lo;
		*len = hi - lo;
	}
}

static void nearer(int line, int from, int dir, bool *found, int *best) {
	if ((dir > 0 && line > from) || (dir < 0 && line < from)) {
		if (!*found || (dir > 0 ? line < *best : line > *best)) {
			*best = line;
			*found = true;
		}
	}
}

int snap_next_line(const struct snap_input *in, struct snap_box box,
		unsigned edge) {
	bool horizontal = edge & (SNAP_LEFT | SNAP_RIGHT);
	int dir = edge & (SNAP_RIGHT | SNAP_BOTTOM) ? 1 : -1;
	int lo = horizontal ? box.x : box.y;
	int from = lo + (dir > 0 ? (horizontal ? box.width : box.height) : 0);
	int pos = horizontal ? box.y : box.x;
	int len = horizontal ? box.height : box.width;
	const struct snap_box *screens[] = { &in->area, &in->screen };
	bool found = false;
	int best = from;
	for (int i = 0; i < 2; i++) {
		const struct snap_box *s = screens[i];
		int slo = horizontal ? s->x : s->y;
		nearer(slo, from, dir, &found, &best);
		nearer(slo + (horizontal ? s->width : s->height), from, dir,
			&found, &best);
	}
	for (size_t i = 0; i < in->nothers; i++) {
		const struct snap_box *o = &in->others[i];
		int opos = horizontal ? o->y : o->x;
		int olen = horizontal ? o->height : o->width;
		if (!spans_meet(pos, len, opos, olen, 0)) {
			continue;
		}
		int olo = horizontal ? o->x : o->y;
		nearer(olo, from, dir, &found, &best);
		nearer(olo + (horizontal ? o->width : o->height), from, dir,
			&found, &best);
	}
	return best;
}
