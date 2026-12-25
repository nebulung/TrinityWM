// SPDX-License-Identifier: GPL-2.0-or-later
#define _POSIX_C_SOURCE 200809L
#include "action.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum arg_kind {
	ARG_NONE,
	ARG_COMMAND, /* the rest of the action, required */
};

#define IN_ALL (ACTION_IN_KEY | ACTION_IN_MOUSE | ACTION_IN_MENU | ACTION_IN_CTL)

static const struct {
	const char *name;
	enum action_type type;
	enum arg_kind arg;
	unsigned where;
} actions[] = {
	{"Execute",     ACTION_EXECUTE,     ARG_COMMAND, IN_ALL},
	{"Terminal",    ACTION_TERMINAL,    ARG_NONE,    IN_ALL},
	{"Close",       ACTION_CLOSE,       ARG_NONE,    IN_ALL},
	{"Focus",       ACTION_FOCUS,       ARG_NONE,    IN_ALL},
	{"Raise",       ACTION_RAISE,       ARG_NONE,    IN_ALL},
	{"Lower",       ACTION_LOWER,       ARG_NONE,    IN_ALL},
	/* Keyboard move and resize come in milestone 5. */
	{"Move",        ACTION_MOVE,        ARG_NONE,    ACTION_IN_MOUSE},
	{"Resize",      ACTION_RESIZE,      ARG_NONE,    ACTION_IN_MOUSE},
	{"Reconfigure", ACTION_RECONFIGURE, ARG_NONE,    IN_ALL},
	{"Exit",        ACTION_EXIT,        ARG_NONE,    IN_ALL},
	{"BreakChroot", ACTION_BREAKCHROOT, ARG_NONE,    IN_ALL},
};

/* Other spellings: PekWM's, and the names TrinityWM used before. */
static const struct {
	const char *alias, *name;
} aliases[] = {
	{"Exec", "Execute"},
	{"Quit", "Exit"},
	{"Reload", "Reconfigure"},
};

/* In the feature plan but not built yet. */
static const char *const planned[] = {
	/* Openbox */
	"ShowMenu", "NextWindow", "PreviousWindow", "DirectionalCycleWindows",
	"DirectionalTargetWindow", "GoToDesktop", "SendToDesktop", "AddDesktop",
	"RemoveDesktop", "ToggleShowDesktop", "Debug", "If", "ForEach", "Stop",
	"Unfocus", "FocusToBottom", "RaiseLower", "ShadeLower", "UnshadeRaise",
	"Kill", "Iconify", "Shade", "Unshade", "ToggleShade", "Decorate",
	"Undecorate", "ToggleDecorations", "ToggleFullscreen",
	"ToggleOmnipresent", "ToggleAlwaysOnTop", "ToggleAlwaysOnBottom",
	"SendToLayer", "SendToTopLayer", "SendToBottomLayer",
	"SendToNormalLayer", "Maximize", "Unmaximize", "ToggleMaximize",
	"MoveResizeTo", "MoveToCenter", "MoveRelative", "ResizeRelative",
	"MoveToEdge", "GrowToEdge", "GrowToFill", "ShrinkToEdge",
	"SessionLogout",
	/* PekWM */
	"FillEdge", "MaxFill", "GrowDirection", "SetGeometry", "FindClient",
	"ShowSearchDialog", "ShowCmdDialog", "SetOpacity", "WmSet", "Setenv",
	"SendKey",
};

static const char *where_name(enum action_where where) {
	switch (where) {
	case ACTION_IN_KEY:   return "a key binding";
	case ACTION_IN_MOUSE: return "a mouse binding";
	case ACTION_IN_MENU:  return "a menu";
	case ACTION_IN_CTL:   return "trinitywm-ctl";
	}
	return "here";
}

const char *action_name(enum action_type type) {
	for (size_t i = 0; i < sizeof(actions) / sizeof(actions[0]); i++) {
		if (actions[i].type == type) {
			return actions[i].name;
		}
	}
	return "?";
}

void action_list_finish(struct action_list *list) {
	for (size_t i = 0; i < list->len; i++) {
		free(list->v[i].arg);
	}
	free(list->v);
	list->v = NULL;
	list->len = 0;
}

static bool push(struct action_list *list, enum action_type type,
		const char *arg, size_t arg_len) {
	struct action *v = realloc(list->v, (list->len + 1) * sizeof(*v));
	if (v == NULL) {
		return false;
	}
	list->v = v;
	char *copy = NULL;
	if (arg != NULL) {
		copy = strndup(arg, arg_len);
		if (copy == NULL) {
			return false;
		}
	}
	v[list->len++] = (struct action){type, copy};
	return true;
}

void action_list_copy(struct action_list *dst, const struct action_list *src) {
	*dst = (struct action_list){0};
	for (size_t i = 0; i < src->len; i++) {
		const char *arg = src->v[i].arg;
		push(dst, src->v[i].type, arg, arg ? strlen(arg) : 0);
	}
}

/* Parse one action, from s to end, both already trimmed. */
static bool parse_one(struct action_list *out, const char *s, const char *end,
		enum action_where where, char *err, size_t err_size) {
	const char *name_end = s;
	while (name_end < end && !isspace((unsigned char)*name_end)) {
		name_end++;
	}
	int name_len = name_end - s;
	const char *arg = name_end;
	while (arg < end && isspace((unsigned char)*arg)) {
		arg++;
	}

	const char *name = NULL;
	char given[64];
	snprintf(given, sizeof(given), "%.*s", name_len, s);
	for (size_t i = 0; i < sizeof(aliases) / sizeof(aliases[0]); i++) {
		if (strcasecmp(given, aliases[i].alias) == 0) {
			name = aliases[i].name;
		}
	}
	if (name == NULL) {
		name = given;
	}
	for (size_t i = 0; i < sizeof(actions) / sizeof(actions[0]); i++) {
		if (strcasecmp(name, actions[i].name) != 0) {
			continue;
		}
		if (!(actions[i].where & where)) {
			snprintf(err, err_size, "%s can't be used in %s",
				actions[i].name, where_name(where));
			return false;
		}
		if (actions[i].arg == ARG_NONE) {
			if (arg < end) {
				snprintf(err, err_size, "%s takes nothing after it",
					actions[i].name);
				return false;
			}
			return push(out, actions[i].type, NULL, 0);
		}
		if (arg == end) {
			snprintf(err, err_size, "%s needs a command after it",
				actions[i].name);
			return false;
		}
		return push(out, actions[i].type, arg, end - arg);
	}
	for (size_t i = 0; i < sizeof(planned) / sizeof(planned[0]); i++) {
		if (strcasecmp(name, planned[i]) == 0) {
			snprintf(err, err_size, "%s isn't built yet", planned[i]);
			return false;
		}
	}
	snprintf(err, err_size, "unknown action \"%s\"", given);
	return false;
}

bool action_list_parse(struct action_list *out, const char *text,
		enum action_where where, char *err, size_t err_size) {
	*out = (struct action_list){0};
	const char *s = text;
	for (;;) {
		while (isspace((unsigned char)*s)) {
			s++;
		}
		/* Find the ; that ends this action, outside quotes. */
		const char *end = s;
		char quote = 0;
		while (*end && (quote || *end != ';')) {
			if (quote && *end == '\\' && end[1]) {
				end++;
			} else if (*end == quote) {
				quote = 0;
			} else if (!quote && (*end == '"' || *end == '\'')) {
				quote = *end;
			}
			end++;
		}
		if (quote) {
			snprintf(err, err_size, "a quote is not closed");
			action_list_finish(out);
			return false;
		}
		const char *trim = end;
		while (trim > s && isspace((unsigned char)trim[-1])) {
			trim--;
		}
		bool none = trim - s == 4 && strncasecmp(s, "None", 4) == 0;
		if (trim > s && !none &&
				!parse_one(out, s, trim, where, err, err_size)) {
			action_list_finish(out);
			return false;
		}
		if (none && (out->len > 0 || *end == ';')) {
			snprintf(err, err_size, "None must be alone");
			action_list_finish(out);
			return false;
		}
		if (*end != ';') {
			return true;
		}
		s = end + 1;
	}
}

const char *action_list_str(const struct action_list *list, char *buf,
		size_t size) {
	size_t n = 0;
	buf[0] = '\0';
	if (list->len == 0) {
		snprintf(buf, size, "None");
		return buf;
	}
	for (size_t i = 0; i < list->len && n < size; i++) {
		const struct action *a = &list->v[i];
		n += snprintf(buf + n, size - n, "%s%s%s%s", i ? "; " : "",
			action_name(a->type), a->arg ? " " : "", a->arg ? a->arg : "");
	}
	return buf;
}
