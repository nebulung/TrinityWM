// SPDX-License-Identifier: GPL-2.0-or-later
/* Tests for the shared parser, including broken files. */
#include "../src/conf.h"

#include <stdio.h>
#include <string.h>

static int failures;
static int warnings;
static int last_warn_line;

static void count_warn(void *data, const char *name, int line, const char *msg) {
	warnings++;
	last_warn_line = line;
	if (data != NULL) {
		fprintf(stderr, "  (warning) %s:%d: %s\n", name, line, msg);
	}
}

#define CHECK(cond) do { \
	if (!(cond)) { \
		fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
		failures++; \
	} \
} while (0)

static void parse(struct conf *c, const char *text) {
	warnings = 0;
	last_warn_line = 0;
	conf_parse_string(c, text, "test", count_warn, NULL);
}

static bool eq(const char *a, const char *b) {
	return a != NULL && strcmp(a, b) == 0;
}

static void test_basic(void) {
	struct conf c;
	parse(&c,
		"# comment\n"
		"General {\n"
		"    Theme = \"reliquary\"   # trailing comment\n"
		"    Terminal = \"foot # not a comment\"\n"
		"}\n"
		"Keys { Mod+Shift+E = \"Quit\" Mod+Q = \"Close\" }\n");
	CHECK(warnings == 0);
	CHECK(c.len == 4);
	CHECK(eq(conf_get(&c, "General", "Theme"), "reliquary"));
	CHECK(eq(conf_get(&c, "general", "TERMINAL"), "foot # not a comment"));
	CHECK(eq(conf_get(&c, "Keys", "Mod+Shift+E"), "Quit"));
	CHECK(eq(conf_get(&c, "Keys", "Mod+Q"), "Close"));
	CHECK(c.entries[0].line == 3);
	CHECK(conf_get(&c, "General", "Missing") == NULL);
	conf_finish(&c);
}

static void test_nested_and_escapes(void) {
	struct conf c;
	parse(&c,
		"Buttons {\n"
		"  Close {\n"
		"    Size = \"20 20\"\n"
		"  }\n"
		"  Top = \"1\"\n"
		"}\n"
		"Title { Text = \"say \\\"hi\\\" \\\\ ok\" Empty = \"\" }\n");
	CHECK(warnings == 0);
	CHECK(eq(conf_get(&c, "Buttons.Close", "Size"), "20 20"));
	CHECK(eq(conf_get(&c, "Buttons", "Top"), "1"));
	CHECK(eq(conf_get(&c, "Title", "Text"), "say \"hi\" \\ ok"));
	CHECK(eq(conf_get(&c, "Title", "Empty"), ""));
	conf_finish(&c);
}

static void test_last_wins(void) {
	struct conf c;
	parse(&c, "A {\n x = \"1\"\n}\nA {\n x = \"2\"\n}\n");
	CHECK(warnings == 0);
	CHECK(eq(conf_get(&c, "A", "x"), "2"));
	conf_finish(&c);
}

/* Each broken line warns once, with its number, and the rest still loads. */
static void test_broken(void) {
	static const struct { const char *text; int line; } cases[] = {
		{ "A {\n x = 1\n y = \"ok\"\n}\n", 2 },          /* no quotes */
		{ "A {\n x = \"open\n y = \"ok\"\n}\n", 2 },     /* unclosed quote */
		{ "A {\n x \"v\"\n y = \"ok\"\n}\n", 2 },        /* no = */
		{ "A {\n = \"v\"\n y = \"ok\"\n}\n", 2 },        /* no name */
		{ "A {\n x =\n y = \"ok\"\n}\n", 2 },            /* no value */
		{ "A {\n { \n y = \"ok\"\n}\n", 2 },             /* stray { */
		{ "x = \"v\"\nA {\n y = \"ok\"\n}\n", 1 },       /* outside section */
		{ "}\nA {\n y = \"ok\"\n}\n", 1 },               /* stray } */
	};
	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
		struct conf c;
		parse(&c, cases[i].text);
		if (warnings != 1 || last_warn_line != cases[i].line ||
				!eq(conf_get(&c, "A", "y"), "ok")) {
			fprintf(stderr, "FAIL broken case %zu: %d warnings, line %d\n",
				i, warnings, last_warn_line);
			failures++;
		}
		conf_finish(&c);
	}
}

static void test_unclosed_and_odd(void) {
	struct conf c;
	parse(&c, "A {\n y = \"ok\"\n");
	CHECK(warnings == 1);
	CHECK(eq(conf_get(&c, "A", "y"), "ok"));
	conf_finish(&c);

	parse(&c, "");
	CHECK(warnings == 0 && c.len == 0);
	conf_finish(&c);

	parse(&c, "A {\r\n y = \"ok\"\r\n}\r\n"); /* Windows line ends */
	CHECK(warnings == 0);
	CHECK(eq(conf_get(&c, "A", "y"), "ok"));
	conf_finish(&c);

	parse(&c, "A{y=\"ok\"}"); /* no spaces, no final newline */
	CHECK(warnings == 0);
	CHECK(eq(conf_get(&c, "A", "y"), "ok"));
	conf_finish(&c);

	parse(&c, "\x01\xff garbage {{{ \"\n");
	CHECK(warnings >= 1);
	conf_finish(&c);

	CHECK(!conf_parse_file(&c, "/nonexistent/trinitywm.conf", NULL, NULL));
	CHECK(c.len == 0);
}

/* The two real files must parse with no warnings. */
static void test_real_file(const char *path, const char *section,
		const char *key, const char *want) {
	struct conf c;
	warnings = 0;
	CHECK(conf_parse_file(&c, path, count_warn, (void *)1));
	CHECK(warnings == 0);
	if (!eq(conf_get(&c, section, key), want)) {
		fprintf(stderr, "FAIL %s: %s/%s\n", path, section, key);
		failures++;
	}
	conf_finish(&c);
}

int main(int argc, char **argv) {
	test_basic();
	test_nested_and_escapes();
	test_last_wins();
	test_broken();
	test_unclosed_and_odd();
	if (argc == 3) {
		test_real_file(argv[1], "General", "NestedModifier", "Ctrl+Alt");
		test_real_file(argv[2], "Buttons.Close", "Size", "20 20");
	}
	if (failures == 0) {
		printf("conf tests passed\n");
	}
	return failures ? 1 : 0;
}
