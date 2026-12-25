// SPDX-License-Identifier: GPL-2.0-or-later
#define _POSIX_C_SOURCE 200809L
#include "conf.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define MAX_DEPTH 8
#define MAX_PATH 256

struct parser {
	struct conf *out;
	const char *name;
	conf_warn_fn warn;
	void *data;
	int line;
	char path[MAX_PATH];  /* current section path, dot-joined */
	size_t depth_len[MAX_DEPTH + 1]; /* path length at each depth */
	int depth;
	int skip_depth;       /* sections opened past MAX_DEPTH, ignored */
};

static void warnf(struct parser *p, const char *fmt, const char *arg) {
	if (p->warn == NULL) {
		return;
	}
	char msg[300];
	snprintf(msg, sizeof(msg), fmt, arg ? arg : "");
	p->warn(p->data, p->name, p->line, msg);
}

static bool is_name_char(char c) {
	/* Names cover keys such as Mod+Shift+E and file-like words. */
	return c != '\0' && !isspace((unsigned char)c) &&
		c != '{' && c != '}' && c != '=' && c != '"' && c != '#';
}

static void add_entry(struct parser *p, const char *key, size_t key_len,
		const char *value) {
	struct conf *c = p->out;
	struct conf_entry *e = realloc(c->entries, (c->len + 1) * sizeof(*e));
	if (e == NULL) {
		return;
	}
	c->entries = e;
	e = &c->entries[c->len++];
	e->section = strdup(p->path);
	e->key = strndup(key, key_len);
	e->value = strdup(value);
	e->line = p->line;
}

/* Read a quoted string starting at *s (on the opening quote) into buf.
 * Returns false if it doesn't end on this line. */
static bool read_string(const char **s, char *buf, size_t size) {
	const char *q = *s + 1;
	size_t n = 0;
	while (*q != '"') {
		if (*q == '\0' || *q == '\n') {
			return false;
		}
		if (*q == '\\' && (q[1] == '"' || q[1] == '\\')) {
			q++;
		}
		if (n + 1 < size) {
			buf[n++] = *q;
		}
		q++;
	}
	buf[n] = '\0';
	*s = q + 1;
	return true;
}

static const char *skip_space(const char *s) {
	while (*s == ' ' || *s == '\t' || *s == '\r') {
		s++;
	}
	return s;
}

static void open_section(struct parser *p, const char *name, size_t len) {
	if (p->skip_depth > 0 || p->depth >= MAX_DEPTH) {
		if (p->skip_depth == 0) {
			warnf(p, "sections nested too deeply; this one is ignored", NULL);
		}
		p->skip_depth++;
		return;
	}
	size_t cur = strlen(p->path);
	size_t need = cur + (cur ? 1 : 0) + len;
	if (need + 1 > sizeof(p->path)) {
		warnf(p, "section name too long; this section is ignored", NULL);
		p->skip_depth++;
		return;
	}
	p->depth_len[p->depth] = cur;
	if (cur) {
		p->path[cur++] = '.';
	}
	memcpy(p->path + cur, name, len);
	p->path[cur + len] = '\0';
	p->depth++;
}

static void close_section(struct parser *p) {
	if (p->skip_depth > 0) {
		p->skip_depth--;
	} else if (p->depth == 0) {
		warnf(p, "'}' without a section to close", NULL);
	} else {
		p->depth--;
		p->path[p->depth_len[p->depth]] = '\0';
	}
}

/* Parse one line. On a mistake, warn and drop the rest of the line. */
static void parse_line(struct parser *p, const char *s) {
	char value[1024];
	for (;;) {
		s = skip_space(s);
		if (*s == '\0' || *s == '\n' || *s == '#') {
			return;
		}
		if (*s == '}') {
			close_section(p);
			s++;
			continue;
		}
		if (*s == '{') {
			warnf(p, "'{' without a section name; rest of line skipped", NULL);
			return;
		}
		if (*s == '"' || *s == '=') {
			warnf(p, "expected a name; rest of line skipped", NULL);
			return;
		}
		const char *name = s;
		while (is_name_char(*s)) {
			s++;
		}
		size_t name_len = s - name;
		s = skip_space(s);
		if (*s == '{') {
			open_section(p, name, name_len);
			s++;
			continue;
		}
		if (*s != '=') {
			warnf(p, "expected '=' or '{' after a name; rest of line skipped",
				NULL);
			return;
		}
		s = skip_space(s + 1);
		if (*s != '"') {
			warnf(p, "values must be in double quotes; rest of line skipped",
				NULL);
			return;
		}
		if (!read_string(&s, value, sizeof(value))) {
			warnf(p, "missing closing quote; rest of line skipped", NULL);
			return;
		}
		if (p->skip_depth > 0) {
			continue;
		}
		if (p->depth == 0) {
			warnf(p, "setting outside any section; skipped", NULL);
			continue;
		}
		add_entry(p, name, name_len, value);
	}
}

void conf_parse_string(struct conf *out, const char *text, const char *name,
		conf_warn_fn warn, void *data) {
	struct parser p = {
		.out = out, .name = name, .warn = warn, .data = data,
	};
	out->entries = NULL;
	out->len = 0;
	const char *s = text;
	while (*s) {
		p.line++;
		parse_line(&p, s);
		const char *nl = strchr(s, '\n');
		if (nl == NULL) {
			break;
		}
		s = nl + 1;
	}
	if (p.depth > 0 || p.skip_depth > 0) {
		warnf(&p, "section '%s' is not closed at the end of the file",
			p.path);
	}
}

bool conf_parse_file(struct conf *out, const char *path,
		conf_warn_fn warn, void *data) {
	out->entries = NULL;
	out->len = 0;
	FILE *f = fopen(path, "rb");
	if (f == NULL) {
		return false;
	}
	char *text = NULL;
	size_t len = 0, cap = 0;
	char buf[4096];
	size_t n;
	while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
		if (len + n + 1 > cap) {
			cap = (len + n + 1) * 2;
			char *t = realloc(text, cap);
			if (t == NULL) {
				free(text);
				fclose(f);
				return false;
			}
			text = t;
		}
		memcpy(text + len, buf, n);
		len += n;
	}
	fclose(f);
	if (text == NULL) {
		return true; /* empty file */
	}
	text[len] = '\0';
	conf_parse_string(out, text, path, warn, data);
	free(text);
	return true;
}

const char *conf_get(const struct conf *conf, const char *section,
		const char *key) {
	for (size_t i = conf->len; i-- > 0;) {
		const struct conf_entry *e = &conf->entries[i];
		if (strcasecmp(e->section, section) == 0 &&
				strcasecmp(e->key, key) == 0) {
			return e->value;
		}
	}
	return NULL;
}

void conf_finish(struct conf *conf) {
	for (size_t i = 0; i < conf->len; i++) {
		free(conf->entries[i].section);
		free(conf->entries[i].key);
		free(conf->entries[i].value);
	}
	free(conf->entries);
	conf->entries = NULL;
	conf->len = 0;
}
