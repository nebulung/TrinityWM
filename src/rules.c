// SPDX-License-Identifier: GPL-2.0-or-later
/* Per-app rules: see rules.h. */
#define _GNU_SOURCE
#include "rules.h"

#include <ctype.h>
#include <regex.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum rule_field { FIELD_APP_ID, FIELD_TITLE };

struct rule_term {
	enum rule_field field;
	bool is_regex, invert;
	regex_t re;
	char *text; /* the plain text, when not a regex */
};

struct rule {
	struct rule_term *terms;
	size_t nterms;     /* 0: every window */
	unsigned apply_on;
	struct rule_props props;
	char *group;
	char *monitor;
	bool has_title;     /* Title: replace what title_re matches */
	bool title_global;  /* every match, not just the first */
	regex_t title_re;
	char *title_repl;
};

struct loader {
	conf_warn_fn warn;
	void *data;
	const struct conf_entry *at;
};

__attribute__((format(printf, 2, 3)))
static void warnf(struct loader *l, const char *fmt, ...) {
	if (!l->warn) {
		return;
	}
	char msg[512];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(msg, sizeof(msg), fmt, ap);
	va_end(ap);
	l->warn(l->data, l->at->file, l->at->line, msg);
}

static void props_init(struct rule_props *p) {
	*p = (struct rule_props){
		.maximized = -1, .fullscreen = -1, .iconified = -1, .shaded = -1,
		.decor = -1, .focus = -1, .layer = -1, .variants = -1,
		.deny = -1, .allowed = -1, .opacity = -1, .opacity_unfocused = -1,
	};
}

static void free_terms(struct rule_term *terms, size_t n) {
	for (size_t i = 0; i < n; i++) {
		if (terms[i].is_regex) {
			regfree(&terms[i].re);
		}
		free(terms[i].text);
	}
	free(terms);
}

/* Parse a rule's name into terms. False, with a warning, on a mistake. */
static bool parse_match(struct loader *l, const char *s, struct rule *r) {
	s += strspn(s, " \t");
	if (strcmp(s, "*") == 0) {
		return true;
	}
	while (*s) {
		const char *eq = strchr(s, '=');
		size_t flen = eq ? (size_t)(eq - s) : 0;
		struct rule_term t = {0};
		if (eq && flen == 6 && strncasecmp(s, "app_id", 6) == 0) {
			t.field = FIELD_APP_ID;
		} else if (eq && flen == 5 && strncasecmp(s, "title", 5) == 0) {
			t.field = FIELD_TITLE;
		} else {
			warnf(l, "rule \"%s\": each part must be app_id=... or "
				"title=...; rule skipped", l->at->section + 6);
			return false;
		}
		s = eq + 1;
		if (*s == '/') {
			/* Up to the next / not after a backslash. */
			const char *end = s + 1;
			while (*end && *end != '/') {
				end += end[0] == '\\' && end[1] ? 2 : 1;
			}
			if (*end != '/') {
				warnf(l, "rule \"%s\": a regex needs a closing /; rule "
					"skipped", l->at->section + 6);
				return false;
			}
			char *re = strndup(s + 1, end - s - 1);
			int flags = REG_EXTENDED | REG_NOSUB;
			for (s = end + 1; *s && *s != ' ' && *s != '\t'; s++) {
				if (*s == 'i') {
					flags |= REG_ICASE;
				} else if (*s == '!') {
					t.invert = true;
				} else {
					warnf(l, "rule \"%s\": unknown regex flag '%c'; use i "
						"or !; rule skipped", l->at->section + 6, *s);
					free(re);
					return false;
				}
			}
			int err = re ? regcomp(&t.re, re, flags) : REG_ESPACE;
			if (err) {
				char msg[128] = "out of memory";
				if (re) {
					regerror(err, &t.re, msg, sizeof(msg));
				}
				warnf(l, "rule \"%s\": bad regex /%s/: %s; rule skipped",
					l->at->section + 6, re ? re : "", msg);
				free(re);
				return false;
			}
			free(re);
			t.is_regex = true;
		} else {
			size_t len = strcspn(s, " \t");
			t.text = strndup(s, len);
			s += len;
		}
		struct rule_term *grown = realloc(r->terms,
			(r->nterms + 1) * sizeof(*grown));
		if (!grown) {
			if (t.is_regex) {
				regfree(&t.re);
			}
			free(t.text);
			return false;
		}
		r->terms = grown;
		r->terms[r->nterms++] = t;
		s += strspn(s, " \t");
	}
	if (r->nterms == 0) {
		warnf(l, "rule with no match; write \"*\" for every window");
		return false;
	}
	return true;
}

static bool parse_yes_no(const char *v, int *out) {
	if (strcasecmp(v, "yes") == 0 || strcasecmp(v, "true") == 0) {
		*out = 1;
	} else if (strcasecmp(v, "no") == 0 || strcasecmp(v, "false") == 0) {
		*out = 0;
	} else {
		return false;
	}
	return true;
}

/* One number of a Geometry, such as 50%, at *s. */
static bool parse_length(const char **s, struct rule_length *len) {
	char *end;
	long v = strtol(*s, &end, 10);
	if (end == *s || v < 0 || v > 100000) {
		return false;
	}
	len->value = (int)v;
	len->percent = *end == '%';
	*s = end + len->percent;
	return !len->percent || v <= 100;
}

/* [W[%]xH[%]][{+-}X[%]{+-}Y[%]], the X11 way. */
static bool parse_geometry(const char *s, struct rule_geometry *g) {
	*g = (struct rule_geometry){0};
	if (isdigit((unsigned char)*s)) {
		if (!parse_length(&s, &g->width) || (*s != 'x' && *s != 'X')) {
			return false;
		}
		s++;
		if (!parse_length(&s, &g->height) || g->width.value == 0 ||
				g->height.value == 0) {
			return false;
		}
		g->has_size = true;
	}
	if (*s == '+' || *s == '-') {
		g->x.from_end = *s++ == '-';
		if (!parse_length(&s, &g->x) || (*s != '+' && *s != '-')) {
			return false;
		}
		g->y.from_end = *s++ == '-';
		if (!parse_length(&s, &g->y)) {
			return false;
		}
		g->has_position = true;
	}
	return *s == '\0' && (g->has_size || g->has_position);
}

static unsigned parse_apply_on(struct loader *l, const char *v) {
	unsigned on = 0;
	char word[32];
	while (*v) {
		v += strspn(v, " ,\t");
		size_t len = strcspn(v, " ,\t");
		if (len == 0) {
			break;
		}
		snprintf(word, sizeof(word), "%.*s", (int)len, v);
		v += len;
		if (strcasecmp(word, "New") == 0) {
			on |= RULE_ON_NEW;
		} else if (strcasecmp(word, "Transient") == 0) {
			on |= RULE_ON_TRANSIENT;
		} else if (strcasecmp(word, "Reload") == 0) {
			on |= RULE_ON_RELOAD;
		} else if (strcasecmp(word, "Workspace") == 0) {
			warnf(l, "ApplyOn \"Workspace\" is planned but not built yet; "
				"ignored");
		} else {
			warnf(l, "unknown ApplyOn \"%s\"; use New, Transient or Reload",
				word);
		}
	}
	return on;
}

struct word { const char *name; int bit; };

/* A list of words from table, as bits; -1, with a warning, on a word it
 * doesn't know. "none" is no bits. */
static int parse_words(struct loader *l, const char *v,
		const struct word *table, size_t n) {
	int bits = 0;
	char word[32];
	while (*v) {
		v += strspn(v, " ,\t");
		size_t len = strcspn(v, " ,\t");
		if (len == 0) {
			break;
		}
		snprintf(word, sizeof(word), "%.*s", (int)len, v);
		v += len;
		if (strcasecmp(word, "none") == 0) {
			continue;
		}
		size_t i = 0;
		while (i < n && strcasecmp(word, table[i].name) != 0) {
			i++;
		}
		if (i == n) {
			char all[256] = "";
			for (i = 0; i < n; i++) {
				snprintf(all + strlen(all), sizeof(all) - strlen(all),
					"%s%s", i ? ", " : "", table[i].name);
			}
			warnf(l, "%s: unknown \"%s\"; use %s or none", l->at->key,
				word, all);
			return -1;
		}
		bits |= table[i].bit;
	}
	return bits;
}

#define WORDS(t) t, sizeof(t) / sizeof(t[0])

static const struct word variant_words[] = {
	{ "Urgent", 1 << RULE_VARIANT_URGENT },
	{ "Shaded", 1 << RULE_VARIANT_SHADED },
	{ "Maximized", 1 << RULE_VARIANT_MAXIMIZED },
	{ "Borderless", 1 << RULE_VARIANT_BORDERLESS },
	{ "Dialog", 1 << RULE_VARIANT_DIALOG },
};

static const struct word deny_words[] = {
	{ "Maximize", RULE_DENY_MAXIMIZE },
	{ "Fullscreen", RULE_DENY_FULLSCREEN },
	{ "Iconify", RULE_DENY_ICONIFY },
	{ "Activate", RULE_DENY_ACTIVATE },
	{ "Move", RULE_DENY_MOVE },
	{ "Resize", RULE_DENY_RESIZE },
};

static const struct word action_words[] = {
	{ "Move", RULE_ACT_MOVE },
	{ "Resize", RULE_ACT_RESIZE },
	{ "Iconify", RULE_ACT_ICONIFY },
	{ "Shade", RULE_ACT_SHADE },
	{ "Maximize", RULE_ACT_MAXIMIZE },
	{ "Fullscreen", RULE_ACT_FULLSCREEN },
	{ "Close", RULE_ACT_CLOSE },
	{ "Layer", RULE_ACT_LAYER },
	{ "Omnipresent", RULE_ACT_OMNIPRESENT },
};

/* Title = "/regex/flags replacement": flags i (any case) and g (every
 * match); the replacement may hold \0 to \9. */
static void parse_title(struct loader *l, struct rule *r, const char *v) {
	const char *end = v + 1;
	if (*v != '/') {
		goto bad;
	}
	while (*end && *end != '/') {
		end += end[0] == '\\' && end[1] ? 2 : 1;
	}
	if (*end != '/') {
		goto bad;
	}
	int flags = REG_EXTENDED;
	bool global = false;
	const char *s;
	for (s = end + 1; *s && *s != ' ' && *s != '\t'; s++) {
		if (*s == 'i') {
			flags |= REG_ICASE;
		} else if (*s == 'g') {
			global = true;
		} else {
			warnf(l, "Title: unknown regex flag '%c'; use i or g", *s);
			return;
		}
	}
	if (*s) {
		s++; /* one space between; the rest is the replacement */
	}
	char *re = strndup(v + 1, end - v - 1);
	regex_t compiled;
	int err = re ? regcomp(&compiled, re, flags) : REG_ESPACE;
	if (err) {
		char msg[128] = "out of memory";
		if (re) {
			regerror(err, &compiled, msg, sizeof(msg));
		}
		warnf(l, "Title: bad regex /%s/: %s", re ? re : "", msg);
		free(re);
		return;
	}
	free(re);
	if (r->has_title) {
		regfree(&r->title_re);
		free(r->title_repl);
	}
	r->has_title = true;
	r->title_global = global;
	r->title_re = compiled;
	r->title_repl = strdup(s);
	return;
bad:
	warnf(l, "Title = \"%s\": write it like \"/ - Mozilla Firefox$/\" or "
		"\"/^(.*) - (.*)$/ \\2: \\1\"", v);
}

/* Properties from the plan that aren't built yet: refused by name, so the
 * warning says so. */
static const char *const planned[] = {
	"Workspace", "Sticky", "Skip", "Decoration",
};

static void load_prop(struct loader *l, struct rule *r) {
	const char *k = l->at->key, *v = l->at->value;
	struct rule_props *p = &r->props;
	if (strcasecmp(k, "ApplyOn") == 0) {
		r->apply_on = parse_apply_on(l, v);
		return;
	}
	if (strcasecmp(v, "default") == 0) {
		return; /* leave alone; checked below only for a known key */
	}
	int *yn = NULL;
	if (strcasecmp(k, "Fullscreen") == 0) {
		yn = &p->fullscreen;
	} else if (strcasecmp(k, "Iconified") == 0) {
		yn = &p->iconified;
	} else if (strcasecmp(k, "Shaded") == 0) {
		yn = &p->shaded;
	} else if (strcasecmp(k, "Decor") == 0) {
		yn = &p->decor;
	} else if (strcasecmp(k, "Focus") == 0) {
		yn = &p->focus;
	}
	if (yn) {
		if (!parse_yes_no(v, yn)) {
			warnf(l, "%s = \"%s\": use yes, no or default", k, v);
		}
	} else if (strcasecmp(k, "Maximized") == 0) {
		int on;
		if (parse_yes_no(v, &on)) {
			p->maximized = on ? 3 : 0;
		} else if (strcasecmp(v, "horizontal") == 0) {
			p->maximized = 1;
		} else if (strcasecmp(v, "vertical") == 0) {
			p->maximized = 2;
		} else {
			warnf(l, "Maximized = \"%s\": use yes, no, horizontal, "
				"vertical or default", v);
		}
	} else if (strcasecmp(k, "Layer") == 0) {
		if (strcasecmp(v, "below") == 0) {
			p->layer = RULE_LAYER_BELOW;
		} else if (strcasecmp(v, "normal") == 0) {
			p->layer = RULE_LAYER_NORMAL;
		} else if (strcasecmp(v, "above") == 0) {
			p->layer = RULE_LAYER_ABOVE;
		} else {
			warnf(l, "Layer = \"%s\": use below, normal, above or "
				"default", v);
		}
	} else if (strcasecmp(k, "Geometry") == 0) {
		if (parse_geometry(v, &p->geometry)) {
			p->has_geometry = true;
		} else {
			warnf(l, "Geometry = \"%s\": write it like 800x600+10+20, "
				"50%%x100%%, or -0+0", v);
		}
	} else if (strcasecmp(k, "Placement") == 0) {
		char bad[64];
		if (!place_parse(v, &p->placement, bad, sizeof(bad))) {
			warnf(l, "Placement: \"%s\" isn't a method; use Smart, "
				"Centered, CenteredOnParent, UnderMouse or MouseNotUnder "
				"(at most %d)", bad, PLACE_MAX);
		}
	} else if (strcasecmp(k, "Variant") == 0) {
		int bits = parse_words(l, v, WORDS(variant_words));
		p->variants = bits >= 0 ? bits : p->variants;
	} else if (strcasecmp(k, "CfgDeny") == 0) {
		int bits = parse_words(l, v, WORDS(deny_words));
		p->deny = bits >= 0 ? bits : p->deny;
	} else if (strcasecmp(k, "AllowedActions") == 0) {
		int bits = parse_words(l, v, WORDS(action_words));
		p->allowed = bits >= 0 ? bits : p->allowed;
	} else if (strcasecmp(k, "DisallowedActions") == 0) {
		int bits = parse_words(l, v, WORDS(action_words));
		p->allowed = bits >= 0 ? RULE_ACT_ALL & ~bits : p->allowed;
	} else if (strcasecmp(k, "Title") == 0) {
		parse_title(l, r, v);
	} else if (strcasecmp(k, "Opacity") == 0) {
		/* "focused [unfocused]", in percent. */
		char *end;
		long f = strtol(v, &end, 10), u = f;
		if (end != v && *end == '%') {
			end++;
		}
		const char *rest = end + strspn(end, " \t");
		if (end != v && *rest) {
			u = strtol(rest, &end, 10);
			if (end == rest) {
				u = -1;
			} else if (*end == '%') {
				end++;
			}
		}
		if (end == v || *end || f < 0 || f > 100 || u < 0 || u > 100) {
			warnf(l, "Opacity = \"%s\": use a percent such as 90, or "
				"focused and unfocused such as \"100 80\"", v);
		} else {
			p->opacity = (int)f;
			p->opacity_unfocused = (int)u;
		}
	} else if (strcasecmp(k, "Monitor") == 0) {
		free(r->monitor);
		r->monitor = strdup(v);
		p->monitor = r->monitor;
	} else if (strcasecmp(k, "Group") == 0) {
		free(r->group);
		r->group = strdup(v);
		p->group = r->group;
	} else {
		for (size_t i = 0; i < sizeof(planned) / sizeof(planned[0]); i++) {
			if (strcasecmp(k, planned[i]) == 0) {
				warnf(l, "rule property \"%s\" is planned but not built "
					"yet; ignored", k);
				return;
			}
		}
		warnf(l, "unknown rule property \"%s\"", k);
	}
}

void rules_load(struct rules *r, const struct conf *conf,
		conf_warn_fn warn, void *data) {
	*r = (struct rules){0};
	struct loader l = { warn, data, NULL };
	unsigned block = 0;
	bool skip = false;
	for (size_t i = 0; i < conf->len; i++) {
		const struct conf_entry *c = &conf->entries[i];
		if (strncasecmp(c->section, "Rules", 5) != 0 ||
				(c->section[5] != '\0' && c->section[5] != '.')) {
			continue;
		}
		l.at = c;
		if (c->section[5] == '\0') {
			warnf(&l, "\"%s\" outside a rule; put it in a rule such as "
				"\"app_id=foot\" { ... }", c->key);
			continue;
		}
		if (c->block != block) {
			/* A new rule. */
			block = c->block;
			struct rule nr = { .apply_on = RULE_ON_NEW };
			props_init(&nr.props);
			skip = !parse_match(&l, c->section + 6, &nr);
			if (skip) {
				free_terms(nr.terms, nr.nterms);
				continue;
			}
			struct rule *grown = realloc(r->rules,
				(r->len + 1) * sizeof(*grown));
			if (!grown) {
				free_terms(nr.terms, nr.nterms);
				skip = true;
				continue;
			}
			r->rules = grown;
			r->rules[r->len++] = nr;
		}
		if (!skip) {
			load_prop(&l, &r->rules[r->len - 1]);
		}
	}
}

static bool rule_matches(const struct rule *rule, const char *app_id,
		const char *title);

static bool term_matches(const struct rule_term *t, const char *app_id,
		const char *title) {
	const char *s = t->field == FIELD_APP_ID ? app_id : title;
	s = s ? s : "";
	bool hit = t->is_regex ? regexec(&t->re, s, 0, NULL, 0) == 0
		: strcmp(s, t->text) == 0;
	return hit != t->invert;
}

#define MERGE(f) if (p->f != -1) out->f = p->f

void rules_match(const struct rules *r, const char *app_id, const char *title,
		unsigned when, bool transient, struct rule_props *out) {
	props_init(out);
	for (size_t i = 0; i < r->len; i++) {
		const struct rule *rule = &r->rules[i];
		if (!(rule->apply_on & when) ||
				(transient && !(rule->apply_on & RULE_ON_TRANSIENT))) {
			continue;
		}
		if (!rule_matches(rule, app_id, title)) {
			continue;
		}
		const struct rule_props *p = &rule->props;
		MERGE(maximized);
		MERGE(fullscreen);
		MERGE(iconified);
		MERGE(shaded);
		MERGE(decor);
		MERGE(focus);
		MERGE(layer);
		MERGE(variants);
		MERGE(deny);
		MERGE(allowed);
		if (p->opacity != -1) {
			out->opacity = p->opacity;
			out->opacity_unfocused = p->opacity_unfocused;
		}
		if (p->monitor) {
			out->monitor = p->monitor;
		}
		/* Size and position merge apart, so one rule can size a window
		 * and a later one place it. */
		if (p->geometry.has_size) {
			out->geometry.has_size = true;
			out->geometry.width = p->geometry.width;
			out->geometry.height = p->geometry.height;
		}
		if (p->geometry.has_position) {
			out->geometry.has_position = true;
			out->geometry.x = p->geometry.x;
			out->geometry.y = p->geometry.y;
		}
		out->has_geometry = out->geometry.has_size ||
			out->geometry.has_position;
		if (p->group) {
			out->group = p->group;
		}
		if (p->placement.len) {
			out->placement = p->placement;
		}
	}
}

static bool rule_matches(const struct rule *rule, const char *app_id,
		const char *title) {
	for (size_t j = 0; j < rule->nterms; j++) {
		if (!term_matches(&rule->terms[j], app_id, title)) {
			return false;
		}
	}
	return true;
}

/* Append n bytes of s to the string being built. */
static bool append(char **buf, size_t *len, size_t *cap, const char *s,
		size_t n) {
	if (*len + n + 1 > *cap) {
		size_t c = (*len + n + 1) * 2;
		char *grown = realloc(*buf, c);
		if (!grown) {
			return false;
		}
		*buf = grown;
		*cap = c;
	}
	memcpy(*buf + *len, s, n);
	*len += n;
	(*buf)[*len] = '\0';
	return true;
}

static char *substitute(const struct rule *rule, const char *title) {
	char *buf = NULL;
	size_t len = 0, cap = 0;
	regmatch_t m[10];
	const char *s = title;
	int eflags = 0;
	bool ok = append(&buf, &len, &cap, "", 0);
	while (ok && regexec(&rule->title_re, s, 10, m, eflags) == 0) {
		ok = append(&buf, &len, &cap, s, m[0].rm_so);
		for (const char *p = rule->title_repl; ok && *p; p++) {
			if (p[0] == '\\' && p[1] >= '0' && p[1] <= '9') {
				int g = *++p - '0';
				if (m[g].rm_so >= 0) {
					ok = append(&buf, &len, &cap, s + m[g].rm_so,
						m[g].rm_eo - m[g].rm_so);
				}
			} else if (p[0] == '\\' && p[1] == '\\') {
				ok = append(&buf, &len, &cap, ++p, 1);
			} else {
				ok = append(&buf, &len, &cap, p, 1);
			}
		}
		if (m[0].rm_eo == m[0].rm_so) {
			/* An empty match: step past one character. */
			if (ok && s[m[0].rm_eo]) {
				ok = append(&buf, &len, &cap, s + m[0].rm_eo, 1);
			}
			s += m[0].rm_eo + (s[m[0].rm_eo] != '\0');
			if (!*s) {
				break;
			}
		} else {
			s += m[0].rm_eo;
		}
		eflags = REG_NOTBOL;
		if (!rule->title_global) {
			break;
		}
	}
	if (ok) {
		ok = append(&buf, &len, &cap, s, strlen(s));
	}
	if (!ok) {
		free(buf);
		return NULL;
	}
	return buf;
}

char *rules_title(const struct rules *r, const char *app_id,
		const char *title, bool transient) {
	const struct rule *last = NULL;
	for (size_t i = 0; i < r->len; i++) {
		const struct rule *rule = &r->rules[i];
		if (rule->has_title &&
				(!transient || (rule->apply_on & RULE_ON_TRANSIENT)) &&
				rule_matches(rule, app_id, title)) {
			last = rule;
		}
	}
	return last ? substitute(last, title ? title : "") : NULL;
}

void rules_finish(struct rules *r) {
	for (size_t i = 0; i < r->len; i++) {
		free_terms(r->rules[i].terms, r->rules[i].nterms);
		free(r->rules[i].group);
		free(r->rules[i].monitor);
		if (r->rules[i].has_title) {
			regfree(&r->rules[i].title_re);
			free(r->rules[i].title_repl);
		}
	}
	free(r->rules);
	*r = (struct rules){0};
}
