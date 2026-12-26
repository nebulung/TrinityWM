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

static void test_if(void) {
	enum action_where K = ACTION_IN_KEY;
	RT("ForEach { If app_id=firefox { Focus; Raise; Stop } }; Execute firefox",
		K, "ForEach { If app_id='firefox' { Focus; Raise; Stop } }; "
		"Execute firefox");
	RT("if !focused title='*a b*' {close} else {Lower}", K,
		"If !focused title='*a b*' { Close } Else { Lower }");
	RT("ForEach !decorated { Raise } Else { Lower }; Terminal", K,
		"ForEach !decorated { Raise } Else { Lower }; Terminal");
	RT("If focused { If app_id=x { Close } }", K,
		"If focused { If app_id='x' { Close } }");
	/* Braces in a command are its own, outside and inside a block. */
	RT("If focused { Execute sh -c 'echo }'; Execute echo {a,b} }", K,
		"If focused { Execute sh -c 'echo }'; Execute echo {a,b} }");
	RT("Execute echo }", K, "Execute echo }");
	RT("If focused { }", K, "If focused {  }");
	RT("If { Close }", K, "ERR: If needs a condition before {");
	RT("If focused Close", K,
		"ERR: unknown condition \"Close\"; conditions are such as "
		"focused, maximized, shaded or app_id=");
	RT("If focused { Close", K, "ERR: a { is not closed");
	RT("If urgent { Close }", K,
		"ERR: the condition urgent isn't built yet");
	RT("If app_id { Close }", K,
		"ERR: app_id needs = and a pattern, such as app_id=foot*");
	RT("If focused=yes { Close }", K,
		"ERR: focused takes no =; write !focused for not");
	RT("If focused { Close } Else Lower", K,
		"ERR: Else needs { and actions after it");
	RT("If focused { Close } Lower", K, "ERR: expected ; at \"Lower\"");
	RT("If focused { GroupingDrag }", K, "ERR: GroupingDrag can't be used in a key binding");
	RT("If focused { None }", K, "ERR: None must be alone");
	RT("Maximize", K, "Maximize");
	RT("ToggleMaximize vert", K, "ToggleMaximize vertical");
	RT("Unmaximize Horizontal", K, "Unmaximize horizontal");
	RT("Maximize sideways", K, "ERR: Maximize takes both, horizontal or "
		"vertical, not \"sideways\"");
	RT("Iconify foo", K, "ERR: Iconify takes nothing after it");
	RT("If !shaded maximizedvertical { ToggleShade }", K,
		"If !shaded maximizedvertical { ToggleShade }");
	RT("ActivateClientRel", K, "ActivateClientRel");
	RT("ActivateClientRel -1", K, "ActivateClientRel -1");
	RT("activateclientnum 3", K, "ActivateClientNum 3");
	RT("MoveClientRel x", K, "ERR: MoveClientRel takes a whole number, "
		"not \"x\"");
	RT("MoveClientRel 2x", K, "ERR: MoveClientRel takes a whole number, "
		"not \"2x\"");
	RT("GroupingDrag", K, "ERR: GroupingDrag can't be used in a key binding");
	RT("If tabbed !marked { Detach }", K, "If tabbed !marked { Detach }");
	RT("raiselower", K, "RaiseLower");
	RT("SendToLayer above", K, "SendToLayer top");
	RT("SendToLayer Bottom", K, "SendToLayer bottom");
	RT("SendToLayer middle", K, "SendToLayer normal");
	RT("SendToLayer", K, "ERR: SendToLayer takes top, normal or bottom, "
		"not \"\"");
	RT("SendToLayer sky", K, "ERR: SendToLayer takes top, normal or bottom, "
		"not \"sky\"");

	/* Testing windows. */
	struct action_list list;
	char err[200];
	CHECK(action_list_parse(&list, "If focused app_id=FOO* !title=*x* "
		"{ Close }", K, err, sizeof(err)));
	const struct action *a = &list.v[0];
	struct action_window w = { .focused = true, .decorated = true,
		.app_id = "foot", .title = "top" };
	CHECK(action_test(a, &w));
	w.title = "vix";
	CHECK(!action_test(a, &w));
	w.title = NULL;
	CHECK(action_test(a, &w));
	w.focused = false;
	CHECK(!action_test(a, &w));
	CHECK(!action_test(a, NULL));
	{
		struct action_list l2;
		CHECK(action_list_parse(&l2, "If maximized !iconified { Close }", K,
			err, sizeof(err)));
		struct action_window m = { .maximized_horizontal = true };
		CHECK(!action_test(&l2.v[0], &m));
		m.maximized_vertical = true;
		CHECK(action_test(&l2.v[0], &m));
		m.iconified = true;
		CHECK(!action_test(&l2.v[0], &m));
		action_list_finish(&l2);
	}
	struct action_list copy;
	action_list_copy(&copy, &list);
	action_list_finish(&list);
	w.focused = true;
	CHECK(action_test(&copy.v[0], &w) && copy.v[0].then->len == 1);
	action_list_finish(&copy);

	CHECK(action_list_parse(&list, "If !focused { Close }", K, err,
		sizeof(err)));
	CHECK(action_test(&list.v[0], NULL));
	action_list_finish(&list);
}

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
	RT("Move; Resize", K, "Move; Resize");

	RT("GroupingDrag", K, "ERR: GroupingDrag can't be used in a key binding");
	RT("Execute", K, "ERR: Execute needs a command after it");
	RT("Close now", K, "ERR: Close takes nothing after it");
	RT("Kill", K, "ERR: Kill isn't built yet");
	RT("nextwindow; PreviousWindow", K, "NextWindow; PreviousWindow");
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

	test_if();
	if (failures == 0) {
		printf("action tests passed\n");
	}
	return failures ? 1 : 0;
}
