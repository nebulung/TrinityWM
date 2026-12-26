// SPDX-License-Identifier: GPL-2.0-or-later
#define _GNU_SOURCE /* FNM_CASEFOLD */
#include "action.h"

#include <ctype.h>
#include <fnmatch.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum arg_kind {
	ARG_NONE,
	ARG_COMMAND, /* the rest of the action, required */
	ARG_DIR,     /* optional: both (the default), horizontal or vertical */
	ARG_NUMBER,  /* optional whole number, 1 if left out */
	ARG_LAYER,   /* required: top, normal or bottom */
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
	{"RaiseLower",  ACTION_RAISELOWER,  ARG_NONE,    IN_ALL},
	{"Unfocus",     ACTION_UNFOCUS,     ARG_NONE,    IN_ALL},
	{"FocusToBottom", ACTION_FOCUSTOBOTTOM, ARG_NONE, IN_ALL},
	/* Keyboard move and resize come in milestone 5. */
	{"Move",        ACTION_MOVE,        ARG_NONE,    ACTION_IN_MOUSE | ACTION_IN_KEY},
	{"Resize",      ACTION_RESIZE,      ARG_NONE,    ACTION_IN_MOUSE | ACTION_IN_KEY},
	{"Reconfigure", ACTION_RECONFIGURE, ARG_NONE,    IN_ALL},
	{"Exit",        ACTION_EXIT,        ARG_NONE,    IN_ALL},
	{"BreakChroot", ACTION_BREAKCHROOT, ARG_NONE,    IN_ALL},
	{"If",          ACTION_IF,          ARG_NONE,    IN_ALL},
	{"ForEach",     ACTION_FOREACH,     ARG_NONE,    IN_ALL},
	{"Stop",        ACTION_STOP,        ARG_NONE,    IN_ALL},
	{"Iconify",     ACTION_ICONIFY,     ARG_NONE,    IN_ALL},
	{"Maximize",    ACTION_MAXIMIZE,    ARG_DIR,     IN_ALL},
	{"Unmaximize",  ACTION_UNMAXIMIZE,  ARG_DIR,     IN_ALL},
	{"ToggleMaximize", ACTION_TOGGLEMAXIMIZE, ARG_DIR, IN_ALL},
	{"Shade",       ACTION_SHADE,       ARG_NONE,    IN_ALL},
	{"Unshade",     ACTION_UNSHADE,     ARG_NONE,    IN_ALL},
	{"ToggleShade", ACTION_TOGGLESHADE, ARG_NONE,    IN_ALL},
	{"ShadeLower",  ACTION_SHADELOWER,  ARG_NONE,    IN_ALL},
	{"UnshadeRaise", ACTION_UNSHADERAISE, ARG_NONE,  IN_ALL},
	{"ToggleFullscreen", ACTION_TOGGLEFULLSCREEN, ARG_NONE, IN_ALL},
	{"ToggleOmnipresent", ACTION_TOGGLEOMNIPRESENT, ARG_NONE, IN_ALL},
	{"ToggleAlwaysOnTop", ACTION_TOGGLEALWAYSONTOP, ARG_NONE, IN_ALL},
	{"ToggleAlwaysOnBottom", ACTION_TOGGLEALWAYSONBOTTOM, ARG_NONE, IN_ALL},
	{"SendToTopLayer", ACTION_SENDTOTOPLAYER, ARG_NONE, IN_ALL},
	{"SendToNormalLayer", ACTION_SENDTONORMALLAYER, ARG_NONE, IN_ALL},
	{"SendToBottomLayer", ACTION_SENDTOBOTTOMLAYER, ARG_NONE, IN_ALL},
	{"SendToLayer", ACTION_SENDTOLAYER, ARG_LAYER,   IN_ALL},
	/* Tabs, with PekWM's names. */
	{"ActivateClientRel", ACTION_ACTIVATECLIENTREL, ARG_NUMBER, IN_ALL},
	{"ActivateClientNum", ACTION_ACTIVATECLIENTNUM, ARG_NUMBER, IN_ALL},
	{"MoveClientRel", ACTION_MOVECLIENTREL, ARG_NUMBER, IN_ALL},
	{"Detach",      ACTION_DETACH,      ARG_NONE,    IN_ALL},
	{"DetachSplitHorz", ACTION_DETACHSPLITHORZ, ARG_NONE, IN_ALL},
	{"DetachSplitVert", ACTION_DETACHSPLITVERT, ARG_NONE, IN_ALL},
	{"ToggleMarked", ACTION_TOGGLEMARKED, ARG_NONE,  IN_ALL},
	{"AttachMarked", ACTION_ATTACHMARKED, ARG_NONE,  IN_ALL},
	{"ToggleTagged", ACTION_TOGGLETAGGED, ARG_NONE,  IN_ALL},
	{"AttachClientInNextFrame", ACTION_ATTACHCLIENTINNEXTFRAME, ARG_NONE,
		IN_ALL},
	{"AttachClientInPrevFrame", ACTION_ATTACHCLIENTINPREVFRAME, ARG_NONE,
		IN_ALL},
	{"GroupingDrag", ACTION_GROUPINGDRAG, ARG_NONE,  ACTION_IN_MOUSE},
	{"NextWindow",  ACTION_NEXTWINDOW,  ARG_NONE,    IN_ALL},
	{"PreviousWindow", ACTION_PREVIOUSWINDOW, ARG_NONE, IN_ALL},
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
	"ShowMenu", "DirectionalCycleWindows",
	"DirectionalTargetWindow", "GoToDesktop", "SendToDesktop", "AddDesktop",
	"RemoveDesktop", "ToggleShowDesktop", "Debug",
	"Kill", "Decorate",
	"Undecorate", "ToggleDecorations", "MoveResizeTo", "MoveToCenter", "MoveRelative", "ResizeRelative",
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

static enum arg_kind arg_kind(enum action_type type) {
	for (size_t i = 0; i < sizeof(actions) / sizeof(actions[0]); i++) {
		if (actions[i].type == type) {
			return actions[i].arg;
		}
	}
	return ARG_NONE;
}

const char *action_name(enum action_type type) {
	for (size_t i = 0; i < sizeof(actions) / sizeof(actions[0]); i++) {
		if (actions[i].type == type) {
			return actions[i].name;
		}
	}
	return "?";
}

static void action_finish(struct action *a) {
	free(a->arg);
	for (size_t i = 0; i < a->nqueries; i++) {
		free(a->queries[i].pattern);
	}
	free(a->queries);
	if (a->then) {
		action_list_finish(a->then);
		free(a->then);
	}
	if (a->otherwise) {
		action_list_finish(a->otherwise);
		free(a->otherwise);
	}
}

void action_list_finish(struct action_list *list) {
	for (size_t i = 0; i < list->len; i++) {
		action_finish(&list->v[i]);
	}
	free(list->v);
	list->v = NULL;
	list->len = 0;
}

static void *xcalloc(size_t n, size_t size) {
	void *p = calloc(n ? n : 1, size);
	if (p == NULL) {
		abort();
	}
	return p;
}

static char *xstrndup(const char *s, size_t len) {
	char *copy = strndup(s, len);
	if (copy == NULL) {
		abort();
	}
	return copy;
}

/* Add a to the list, which then owns what a points to. */
static void push(struct action_list *list, struct action a) {
	struct action *v = realloc(list->v, (list->len + 1) * sizeof(*v));
	if (v == NULL) {
		abort();
	}
	list->v = v;
	v[list->len++] = a;
}

static void copy_action(struct action *dst, const struct action *src) {
	*dst = (struct action){ .type = src->type, .value = src->value };
	if (src->arg) {
		dst->arg = xstrndup(src->arg, strlen(src->arg));
	}
	if (src->then) {
		dst->nqueries = src->nqueries;
		dst->queries = xcalloc(src->nqueries, sizeof(*dst->queries));
		for (size_t i = 0; i < src->nqueries; i++) {
			dst->queries[i] = src->queries[i];
			if (src->queries[i].pattern) {
				dst->queries[i].pattern = xstrndup(src->queries[i].pattern,
					strlen(src->queries[i].pattern));
			}
		}
		dst->then = xcalloc(1, sizeof(*dst->then));
		dst->otherwise = xcalloc(1, sizeof(*dst->otherwise));
		action_list_copy(dst->then, src->then);
		action_list_copy(dst->otherwise, src->otherwise);
	}
}

void action_list_copy(struct action_list *dst, const struct action_list *src) {
	*dst = (struct action_list){0};
	for (size_t i = 0; i < src->len; i++) {
		struct action a;
		copy_action(&a, &src->v[i]);
		push(dst, a);
	}
}

/* ---- Parsing ---------------------------------------------------------- */

struct parse {
	const char *s;       /* where reading has got to */
	enum action_where where;
	char *err;
	size_t err_size;
	int depth;           /* braces open */
};

#define MAX_NESTING 16

__attribute__((format(printf, 2, 3)))
static bool fail(struct parse *p, const char *fmt, ...) {
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(p->err, p->err_size, fmt, ap);
	va_end(ap);
	return false;
}

static void skip_space(struct parse *p) {
	while (isspace((unsigned char)*p->s)) {
		p->s++;
	}
}

/* The end of a plain action: a ; outside quotes, or inside braces the }
 * that closes them. Braces the action opens itself, such as in a shell
 * command, must close again first. NULL if a quote isn't closed. */
static const char *action_end(const struct parse *p) {
	const char *end = p->s;
	char quote = 0;
	int braces = 0;
	for (; *end; end++) {
		if (quote) {
			if (*end == '\\' && end[1]) {
				end++;
			} else if (*end == quote) {
				quote = 0;
			}
		} else if (*end == '"' || *end == '\'') {
			quote = *end;
		} else if (*end == ';') {
			break;
		} else if (*end == '{') {
			braces++;
		} else if (*end == '}' && p->depth > 0 && braces-- == 0) {
			break;
		}
	}
	return quote ? NULL : end;
}

/* One plain action, from p->s to end, both already trimmed. */
static bool parse_plain(struct parse *p, struct action_list *out,
		const char *s, const char *end) {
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
		if (!(actions[i].where & p->where)) {
			return fail(p, "%s can't be used in %s", actions[i].name,
				where_name(p->where));
		}
		if (actions[i].arg == ARG_NONE) {
			if (arg < end) {
				return fail(p, "%s takes nothing after it", actions[i].name);
			}
			push(out, (struct action){ .type = actions[i].type });
			return true;
		}
		if (actions[i].arg == ARG_DIR) {
			int value = ACTION_DIR_BOTH;
			char dir[16];
			snprintf(dir, sizeof(dir), "%.*s", (int)(end - arg), arg);
			if (arg == end || strcasecmp(dir, "both") == 0) {
				value = ACTION_DIR_BOTH;
			} else if (strcasecmp(dir, "horizontal") == 0 ||
					strcasecmp(dir, "horz") == 0) {
				value = ACTION_DIR_HORIZONTAL;
			} else if (strcasecmp(dir, "vertical") == 0 ||
					strcasecmp(dir, "vert") == 0) {
				value = ACTION_DIR_VERTICAL;
			} else {
				return fail(p, "%s takes both, horizontal or vertical, "
					"not \"%.*s\"", actions[i].name, (int)(end - arg), arg);
			}
			push(out, (struct action){ .type = actions[i].type,
				.value = value });
			return true;
		}
		if (actions[i].arg == ARG_LAYER) {
			/* Openbox's names, and its aliases. */
			static const char *const names[][2] = {
				{"bottom", "below"}, {"normal", "middle"}, {"top", "above"},
			};
			char word[16];
			snprintf(word, sizeof(word), "%.*s", (int)(end - arg), arg);
			for (int l = 0; l < 3 && end - arg < (long)sizeof(word); l++) {
				if (strcasecmp(word, names[l][0]) == 0 ||
						strcasecmp(word, names[l][1]) == 0) {
					push(out, (struct action){ .type = actions[i].type,
						.value = l });
					return true;
				}
			}
			return fail(p, "%s takes top, normal or bottom, not \"%.*s\"",
				actions[i].name, (int)(end - arg), arg);
		}
		if (actions[i].arg == ARG_NUMBER) {
			char num[16], *stop;
			snprintf(num, sizeof(num), "%.*s", (int)(end - arg), arg);
			long value = arg == end ? 1 : strtol(num, &stop, 10);
			if (arg != end && (*stop || end - arg >= (long)sizeof(num) ||
					value < -1000 || value > 1000)) {
				return fail(p, "%s takes a whole number, not \"%.*s\"",
					actions[i].name, (int)(end - arg), arg);
			}
			push(out, (struct action){ .type = actions[i].type,
				.value = (int)value });
			return true;
		}
		if (arg == end) {
			return fail(p, "%s needs a command after it", actions[i].name);
		}
		push(out, (struct action){ .type = actions[i].type,
			.arg = xstrndup(arg, end - arg) });
		return true;
	}
	for (size_t i = 0; i < sizeof(planned) / sizeof(planned[0]); i++) {
		if (strcasecmp(name, planned[i]) == 0) {
			return fail(p, "%s isn't built yet", planned[i]);
		}
	}
	return fail(p, "unknown action \"%s\"", given);
}

static const struct {
	const char *name;
	enum action_query_type type;
	bool pattern;
} queries[] = {
	{"focused", QUERY_FOCUSED, false},
	{"decorated", QUERY_DECORATED, false},
	{"app_id", QUERY_APP_ID, true},
	{"title", QUERY_TITLE, true},
	{"maximized", QUERY_MAXIMIZED, false},
	{"maximizedhorizontal", QUERY_MAXIMIZEDHORIZONTAL, false},
	{"maximizedvertical", QUERY_MAXIMIZEDVERTICAL, false},
	{"iconified", QUERY_ICONIFIED, false},
	{"shaded", QUERY_SHADED, false},
	{"omnipresent", QUERY_OMNIPRESENT, false},
	{"fullscreen", QUERY_FULLSCREEN, false},
	{"marked", QUERY_MARKED, false},
	{"tagged", QUERY_TAGGED, false},
	{"tabbed", QUERY_TABBED, false},
};

static const char *const planned_queries[] = {
	"urgent", "desktop", "activedesktop",
	"monitor", "type", "role", "class", "name",
};

/* One condition, such as !focused or title='a b*'. */
static bool parse_query(struct parse *p, struct action_query *q) {
	*q = (struct action_query){0};
	if (*p->s == '!') {
		q->negate = true;
		p->s++;
	}
	const char *name = p->s;
	while (isalnum((unsigned char)*p->s) || *p->s == '_') {
		p->s++;
	}
	size_t len = p->s - name;
	for (size_t i = 0; i < sizeof(queries) / sizeof(queries[0]); i++) {
		if (len != strlen(queries[i].name) ||
				strncasecmp(name, queries[i].name, len) != 0) {
			continue;
		}
		q->type = queries[i].type;
		if (!queries[i].pattern) {
			if (*p->s == '=') {
				return fail(p, "%s takes no =; write !%s for not",
					queries[i].name, queries[i].name);
			}
			return true;
		}
		if (*p->s != '=') {
			return fail(p, "%s needs = and a pattern, such as %s=foot*",
				queries[i].name, queries[i].name);
		}
		p->s++;
		const char *start = p->s, *end;
		if (*p->s == '"' || *p->s == '\'') {
			char quote = *p->s++;
			start = p->s;
			while (*p->s && *p->s != quote) {
				p->s++;
			}
			if (!*p->s) {
				return fail(p, "a quote is not closed");
			}
			end = p->s++;
		} else {
			while (*p->s && !isspace((unsigned char)*p->s) && *p->s != '{') {
				p->s++;
			}
			end = p->s;
		}
		q->pattern = xstrndup(start, end - start);
		return true;
	}
	char given[64];
	snprintf(given, sizeof(given), "%.*s", (int)len, name);
	for (size_t i = 0; i < sizeof(planned_queries) / sizeof(planned_queries[0]);
			i++) {
		if (strcasecmp(given, planned_queries[i]) == 0) {
			return fail(p, "the condition %s isn't built yet", given);
		}
	}
	if (len == 0) {
		return fail(p, "expected a condition or { at \"%.20s\"", p->s);
	}
	return fail(p, "unknown condition \"%s\"; conditions are such as "
		"focused, maximized, shaded or app_id=", given);
}

static bool parse_list(struct parse *p, struct action_list *out);

/* A { ... } block, with p->s on the {. */
static bool parse_block(struct parse *p, struct action_list *out) {
	if (p->depth >= MAX_NESTING) {
		return fail(p, "braces nested too deeply");
	}
	p->s++;
	p->depth++;
	if (!parse_list(p, out)) {
		return false;
	}
	p->depth--;
	return true;
}

/* If or ForEach, with p->s just after the word. */
static bool parse_if(struct parse *p, struct action_list *out,
		enum action_type type) {
	struct action a = {
		.type = type,
		.then = xcalloc(1, sizeof(struct action_list)),
		.otherwise = xcalloc(1, sizeof(struct action_list)),
	};
	push(out, a);
	struct action *at = &out->v[out->len - 1];
	const char *word = type == ACTION_IF ? "If" : "ForEach";
	for (;;) {
		skip_space(p);
		if (*p->s == '{') {
			break;
		}
		if (!*p->s || *p->s == ';' || *p->s == '}') {
			return fail(p, "%s needs { and actions after its conditions",
				word);
		}
		at->queries = realloc(at->queries,
			(at->nqueries + 1) * sizeof(*at->queries));
		if (!at->queries) {
			abort();
		}
		if (!parse_query(p, &at->queries[at->nqueries])) {
			return false;
		}
		at->nqueries++;
	}
	if (type == ACTION_IF && at->nqueries == 0) {
		return fail(p, "If needs a condition before {");
	}
	if (!parse_block(p, at->then)) {
		return false;
	}
	const char *before = p->s;
	skip_space(p);
	if (strncasecmp(p->s, "Else", 4) == 0 &&
			!isalnum((unsigned char)p->s[4])) {
		p->s += 4;
		skip_space(p);
		if (*p->s != '{') {
			return fail(p, "Else needs { and actions after it");
		}
		return parse_block(p, at->otherwise);
	}
	p->s = before;
	return true;
}

/* Actions up to the end, or inside braces up to the }. */
static bool parse_list(struct parse *p, struct action_list *out) {
	for (;;) {
		skip_space(p);
		if (!*p->s) {
			return p->depth == 0 || fail(p, "a { is not closed");
		}
		if (*p->s == '}' && p->depth > 0) {
			p->s++;
			return true;
		}
		const char *word = p->s;
		while (isalnum((unsigned char)*p->s)) {
			p->s++;
		}
		size_t len = p->s - word;
		bool sep = !*p->s || isspace((unsigned char)*p->s) || *p->s == '{';
		if (sep && len == 2 && strncasecmp(word, "If", 2) == 0) {
			if (!parse_if(p, out, ACTION_IF)) {
				return false;
			}
		} else if (sep && len == 7 && strncasecmp(word, "ForEach", 7) == 0) {
			if (!parse_if(p, out, ACTION_FOREACH)) {
				return false;
			}
		} else {
			p->s = word;
			const char *end = action_end(p);
			if (!end) {
				return fail(p, "a quote is not closed");
			}
			const char *trim = end;
			while (trim > word && isspace((unsigned char)trim[-1])) {
				trim--;
			}
			if (trim - word == 4 && strncasecmp(word, "None", 4) == 0) {
				return fail(p, "None must be alone");
			}
			if (trim > word && !parse_plain(p, out, word, trim)) {
				return false;
			}
			p->s = end;
		}
		skip_space(p);
		if (*p->s == ';') {
			p->s++;
		} else if (*p->s && !(*p->s == '}' && p->depth > 0)) {
			return fail(p, "expected ; at \"%.20s\"", p->s);
		}
	}
}

bool action_list_parse(struct action_list *out, const char *text,
		enum action_where where, char *err, size_t err_size) {
	*out = (struct action_list){0};
	const char *t = text;
	while (isspace((unsigned char)*t)) {
		t++;
	}
	size_t len = strlen(t);
	while (len > 0 && isspace((unsigned char)t[len - 1])) {
		len--;
	}
	if (len == 0 || (len == 4 && strncasecmp(t, "None", 4) == 0)) {
		return true;
	}
	struct parse p = { text, where, err, err_size, 0 };
	if (!parse_list(&p, out)) {
		action_list_finish(out);
		return false;
	}
	return true;
}

/* ---- Running ---------------------------------------------------------- */

static bool test_one(const struct action_query *q,
		const struct action_window *w) {
	switch (q->type) {
	case QUERY_FOCUSED:
		return w->focused;
	case QUERY_DECORATED:
		return w->decorated;
	case QUERY_APP_ID:
		return fnmatch(q->pattern, w->app_id ? w->app_id : "",
			FNM_CASEFOLD) == 0;
	case QUERY_TITLE:
		return fnmatch(q->pattern, w->title ? w->title : "",
			FNM_CASEFOLD) == 0;
	case QUERY_MAXIMIZED:
		return w->maximized_horizontal && w->maximized_vertical;
	case QUERY_MAXIMIZEDHORIZONTAL:
		return w->maximized_horizontal;
	case QUERY_MAXIMIZEDVERTICAL:
		return w->maximized_vertical;
	case QUERY_ICONIFIED:
		return w->iconified;
	case QUERY_SHADED:
		return w->shaded;
	case QUERY_OMNIPRESENT:
		return w->omnipresent;
	case QUERY_FULLSCREEN:
		return w->fullscreen;
	case QUERY_MARKED:
		return w->marked;
	case QUERY_TAGGED:
		return w->tagged;
	case QUERY_TABBED:
		return w->tabbed;
	}
	return false;
}

bool action_test(const struct action *action, const struct action_window *w) {
	for (size_t i = 0; i < action->nqueries; i++) {
		const struct action_query *q = &action->queries[i];
		bool yes = w ? test_one(q, w) : false;
		if (yes == q->negate) {
			return false;
		}
	}
	return true;
}

/* ---- Writing back --------------------------------------------------- */

struct out {
	char *buf;
	size_t size, n;
};

__attribute__((format(printf, 2, 3)))
static void put(struct out *o, const char *fmt, ...) {
	if (o->n >= o->size) {
		return;
	}
	va_list ap;
	va_start(ap, fmt);
	int k = vsnprintf(o->buf + o->n, o->size - o->n, fmt, ap);
	va_end(ap);
	o->n += k > 0 ? (size_t)k : 0;
}

static void put_list(struct out *o, const struct action_list *list) {
	for (size_t i = 0; i < list->len; i++) {
		const struct action *a = &list->v[i];
		put(o, "%s%s", i ? "; " : "", action_name(a->type));
		if (a->arg) {
			put(o, " %s", a->arg);
		}
		enum arg_kind kind = arg_kind(a->type);
		if (kind == ARG_NUMBER && a->value != 1) {
			put(o, " %d", a->value);
		} else if (kind == ARG_DIR && a->value == ACTION_DIR_HORIZONTAL) {
			put(o, " horizontal");
		} else if (kind == ARG_DIR && a->value == ACTION_DIR_VERTICAL) {
			put(o, " vertical");
		} else if (kind == ARG_LAYER) {
			put(o, " %s", a->value == 0 ? "bottom" :
				a->value == 2 ? "top" : "normal");
		}
		if (!a->then) {
			continue;
		}
		for (size_t j = 0; j < a->nqueries; j++) {
			const struct action_query *q = &a->queries[j];
			put(o, " %s%s", q->negate ? "!" : "", queries[q->type].name);
			if (q->pattern) {
				put(o, "='%s'", q->pattern);
			}
		}
		put(o, " { ");
		put_list(o, a->then);
		put(o, " }");
		if (a->otherwise->len) {
			put(o, " Else { ");
			put_list(o, a->otherwise);
			put(o, " }");
		}
	}
}

const char *action_list_str(const struct action_list *list, char *buf,
		size_t size) {
	buf[0] = '\0';
	if (list->len == 0) {
		snprintf(buf, size, "None");
		return buf;
	}
	struct out o = { buf, size, 0 };
	put_list(&o, list);
	return buf;
}
