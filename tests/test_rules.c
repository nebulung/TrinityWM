// SPDX-License-Identifier: GPL-2.0-or-later
/* Tests for per-app rules. */
#include "../src/rules.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
static int warnings;

static void count_warn(void *data, const char *name, int line, const char *msg) {
	(void)data;
	warnings++;
	fprintf(stderr, "  (warning) %s:%d: %s\n", name, line, msg);
}

#define CHECK(cond) do { \
	if (!(cond)) { \
		fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
		failures++; \
	} \
} while (0)

static void load(struct rules *r, const char *text) {
	struct conf c;
	warnings = 0;
	conf_parse_string(&c, text, "test", count_warn, NULL);
	rules_load(r, &c, count_warn, NULL);
	conf_finish(&c);
}

static struct rule_props match(const struct rules *r, const char *app_id,
		const char *title, unsigned when, bool transient) {
	struct rule_props p;
	rules_match(r, app_id, title, when, transient, &p);
	return p;
}

static void test_match(void) {
	struct rules r;
	load(&r, "Rules {\n"
		"  \"app_id=/^foot$/i\" { Maximized = \"yes\" }\n"
		"  \"app_id=org.gnome.Files\" { Layer = \"above\" }\n"
		"  \"app_id=firefox title=/Private/\" { Fullscreen = \"yes\" }\n"
		"  \"title=/secret/!\" { Focus = \"no\" }\n"
		"}\n");
	CHECK(warnings == 0);
	CHECK(r.len == 4);
	struct rule_props p = match(&r, "FOOT", "x secret", RULE_ON_NEW, false);
	CHECK(p.maximized == 3);
	CHECK(p.focus == -1);
	p = match(&r, "footclient", "", RULE_ON_NEW, false);
	CHECK(p.maximized == -1 && p.focus == 0);
	p = match(&r, "org.gnome.Files", "", RULE_ON_NEW, false);
	CHECK(p.layer == RULE_LAYER_ABOVE);
	p = match(&r, "org.gnome.Filesx", "", RULE_ON_NEW, false);
	CHECK(p.layer == -1);
	p = match(&r, "firefox", "Private Browsing", RULE_ON_NEW, false);
	CHECK(p.fullscreen == 1);
	p = match(&r, "firefox", "Mozilla", RULE_ON_NEW, false);
	CHECK(p.fullscreen == -1);
	rules_finish(&r);
}

static void test_merge(void) {
	struct rules r;
	load(&r, "Rules {\n"
		"  \"*\" { Decor = \"no\" Geometry = \"800x600\" Shaded = \"yes\" }\n"
		"  \"app_id=foot\" { Decor = \"yes\" Geometry = \"-0+10\" "
		"Shaded = \"default\" }\n"
		"  \"app_id=foot\" { Group = \"terms\" }\n"
		"}\n");
	CHECK(warnings == 0);
	CHECK(r.len == 3); /* two rules with one name stay apart */
	struct rule_props p = match(&r, "foot", "", RULE_ON_NEW, false);
	CHECK(p.decor == 1 && p.shaded == 1);
	CHECK(p.has_geometry && p.geometry.has_size && p.geometry.has_position);
	CHECK(p.geometry.width.value == 800 && p.geometry.x.from_end);
	CHECK(p.geometry.y.value == 10 && !p.geometry.y.from_end);
	CHECK(p.group && strcmp(p.group, "terms") == 0);
	p = match(&r, "other", "", RULE_ON_NEW, false);
	CHECK(p.decor == 0 && !p.group);
	rules_finish(&r);
}

static void test_apply_on(void) {
	struct rules r;
	load(&r, "Rules {\n"
		"  \"app_id=a\" { Shaded = \"yes\" }\n"
		"  \"app_id=a\" { ApplyOn = \"Reload\" Iconified = \"yes\" }\n"
		"  \"app_id=a\" { ApplyOn = \"New Transient\" Focus = \"no\" }\n"
		"}\n");
	CHECK(warnings == 0);
	struct rule_props p = match(&r, "a", "", RULE_ON_NEW, false);
	CHECK(p.shaded == 1 && p.iconified == -1 && p.focus == 0);
	p = match(&r, "a", "", RULE_ON_RELOAD, false);
	CHECK(p.shaded == -1 && p.iconified == 1);
	p = match(&r, "a", "", RULE_ON_NEW, true);
	CHECK(p.shaded == -1 && p.focus == 0);
	rules_finish(&r);
}

static void test_mistakes(void) {
	struct rules r;
	load(&r, "Rules {\n"
		"  Stray = \"x\"\n"                              /* 1 */
		"  \"class=foo\" { Shaded = \"yes\" }\n"          /* 2 */
		"  \"app_id=/(/\" { Shaded = \"yes\" }\n"         /* 3 */
		"  \"app_id=/x\" { Shaded = \"yes\" }\n"          /* 4 */
		"  \"app_id=/x/q\" { Shaded = \"yes\" }\n"        /* 5 */
		"  \"app_id=b\" { Shaded = \"maybe\"\n"           /* 6 */
		"    Geometry = \"10x\"\n"                        /* 7 */
		"    Workspace = \"2\"\n"                         /* 8 */
		"    Bogus = \"1\"\n"                             /* 9 */
		"    ApplyOn = \"New Sometimes\"\n"              /* 10 */
		"    Placement = \"Smart Nowhere\" }\n"          /* 11 */
		"}\n");
	CHECK(warnings == 11);
	CHECK(r.len == 1);
	struct rule_props p = match(&r, "b", "", RULE_ON_NEW, false);
	CHECK(p.shaded == -1 && !p.has_geometry);
	rules_finish(&r);
}

static void test_geometry(void) {
	struct rules r;
	load(&r, "Rules { \"*\" { Geometry = \"50%x100%+25%+0\" } }\n"
		"Rules { \"app_id=x\" { Geometry = \"101%x5\" } }\n");
	CHECK(warnings == 1);
	struct rule_props p = match(&r, "y", "", RULE_ON_NEW, false);
	CHECK(p.geometry.width.percent && p.geometry.width.value == 50);
	CHECK(p.geometry.x.percent && p.geometry.x.value == 25);
	rules_finish(&r);
}

static void test_new_props(void) {
	struct rules r;
	load(&r, "Rules {\n"
		"  \"*\" { Variant = \"Borderless Dialog\" CfgDeny = \"Activate\" }\n"
		"  \"app_id=a\" { DisallowedActions = \"Close Move\" Monitor = \"2\" }\n"
		"  \"app_id=b\" { AllowedActions = \"Move\" Variant = \"none\" }\n"
		"  \"app_id=c\" { Variant = \"Wobbly\" CfgDeny = \"Kill\" }\n"
		"  \"app_id=a\" { Opacity = \"100 80\" }\n"
		"  \"app_id=b\" { Opacity = \"90%\" }\n"
		"  \"app_id=c\" { Opacity = \"150\" }\n"
		"}\n");
	CHECK(warnings == 3);
	struct rule_props p = match(&r, "a", "", RULE_ON_NEW, false);
	CHECK(p.variants == (1 << RULE_VARIANT_BORDERLESS | 1 << RULE_VARIANT_DIALOG));
	CHECK(p.deny == RULE_DENY_ACTIVATE);
	CHECK(p.allowed == (RULE_ACT_ALL & ~(RULE_ACT_CLOSE | RULE_ACT_MOVE)));
	CHECK(p.monitor && strcmp(p.monitor, "2") == 0);
	CHECK(p.opacity == 100 && p.opacity_unfocused == 80);
	p = match(&r, "b", "", RULE_ON_NEW, false);
	CHECK(p.variants == 0 && p.allowed == RULE_ACT_MOVE && !p.monitor);
	CHECK(p.opacity == 90 && p.opacity_unfocused == 90);
	p = match(&r, "c", "", RULE_ON_NEW, false);
	CHECK(p.variants != -1 && p.deny == RULE_DENY_ACTIVATE); /* kept */
	CHECK(p.opacity == -1);
	rules_finish(&r);
}

static void check_title(const struct rules *r, const char *app_id,
		const char *title, const char *want) {
	char *got = rules_title(r, app_id, title, false);
	if (want ? !got || strcmp(got, want) != 0 : got != NULL) {
		fprintf(stderr, "FAIL title \"%s\": got \"%s\", want \"%s\"\n",
			title, got ? got : "(null)", want ? want : "(null)");
		failures++;
	}
	free(got);
}

static void test_title(void) {
	struct rules r;
	load(&r, "Rules {\n"
		"  \"app_id=firefox\" { Title = \"/ - Mozilla Firefox$/\" }\n"
		"  \"app_id=swap\" { Title = \"/^(.*) - (.*)$/ \\\\2: \\\\1\" }\n"
		"  \"app_id=all\" { Title = \"/o/gi 0\" }\n"
		"  \"app_id=bad\" { Title = \"no slashes\" }\n"
		"}\n");
	CHECK(warnings == 1);
	check_title(&r, "firefox", "News - Mozilla Firefox", "News");
	check_title(&r, "firefox", "Plain", "Plain");
	check_title(&r, "swap", "file.c - Editor", "Editor: file.c");
	check_title(&r, "all", "fOo bOo", "f00 b00");
	check_title(&r, "other", "x", NULL);
	check_title(&r, "bad", "x", NULL);
	rules_finish(&r);
}

int main(void) {
	test_match();
	test_merge();
	test_apply_on();
	test_mistakes();
	test_geometry();
	test_new_props();
	test_title();
	if (failures) {
		fprintf(stderr, "%d failure%s\n", failures, failures == 1 ? "" : "s");
		return 1;
	}
	printf("rules: all passed\n");
	return 0;
}
