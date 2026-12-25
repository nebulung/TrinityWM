// SPDX-License-Identifier: GPL-2.0-or-later
/* Tests for the action parser. */
#include "../src/action.h"

#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { \
		fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
		failures++; \
	} \
} while (0)

/* Parse text and return it written back, or "ERR: message". */
static const char *round_trip(const char *text, enum action_where where) {
	static char out[512];
	struct action_list list;
	char err[200];
	if (!action_list_parse(&list, text, where, err, sizeof(err))) {
		CHECK(list.len == 0);
		snprintf(out, sizeof(out), "ERR: %s", err);
	} else {
		action_list_str(&list, out, sizeof(out));
	}
	action_list_finish(&list);
	return out;
}

#define RT(text, where, want) do { \
	const char *got = round_trip(text, where); \
	if (strcmp(got, want) != 0) { \
		fprintf(stderr, "FAIL %s:%d: \"%s\" gave \"%s\", want \"%s\"\n", \
			__FILE__, __LINE__, text, got, want); \
		failures++; \
	} \
} while (0)

int main(void) {
	const enum action_where K = ACTION_IN_KEY, M = ACTION_IN_MOUSE;
	RT("Close", K, "Close");
	RT("close", K, "Close");
	RT("  Raise ;Focus;  Close  ", K, "Raise; Focus; Close");
	RT("Execute foot -e top", K, "Execute foot -e top");
	RT("Exec foot", K, "Execute foot");                 /* PekWM spelling */
	RT("Quit", K, "Exit");                              /* old name */
	RT("Execute sh -c 'a; b'; Raise", K, "Execute sh -c 'a; b'; Raise");
	RT("Execute sh -c \"a; b\"", K, "Execute sh -c \"a; b\"");
	RT("Execute echo \"x\\\"; y\"", K, "Execute echo \"x\\\"; y\"");
	RT("None", K, "None");
	RT("", K, "None");
	RT("Focus; Raise; Move", M, "Focus; Raise; Move");
	RT("Resize", M, "Resize");

	RT("Move", K, "ERR: Move can't be used in a key binding");
	RT("Execute", K, "ERR: Execute needs a command after it");
	RT("Close now", K, "ERR: Close takes nothing after it");
	RT("Iconify", K, "ERR: Iconify isn't built yet");
	RT("Frobnicate", K, "ERR: unknown action \"Frobnicate\"");
	RT("Raise; Bogus", K, "ERR: unknown action \"Bogus\"");
	RT("None; Close", K, "ERR: None must be alone");
	RT("Close; None", K, "ERR: None must be alone");
	RT("Execute sh -c 'oops", K, "ERR: a quote is not closed");

	struct action_list a, b;
	char err[100];
	CHECK(action_list_parse(&a, "Execute x; Close", K, err, sizeof(err)));
	action_list_copy(&b, &a);
	action_list_finish(&a);
	CHECK(b.len == 2 && strcmp(b.v[0].arg, "x") == 0 && b.v[1].arg == NULL);
	action_list_finish(&b);

	if (failures == 0) {
		printf("action tests passed\n");
	}
	return failures ? 1 : 0;
}
