// SPDX-License-Identifier: GPL-2.0-or-later
/* The shared parser for trinitywm.conf and theme.conf.
 *
 * Format: Section { Key = "value" }. Sections may nest; a nested section's
 * name is its path joined with dots, such as "Buttons.Close". Everything after
 * a # outside quotes is a comment. Inside quotes, \" and \\ are escapes.
 *
 * A mistake is reported through the warn callback with its line number, and
 * only the rest of that line is skipped. Nothing here stops the caller.
 */
#ifndef TRINITYWM_CONF_H
#define TRINITYWM_CONF_H

#include <stdbool.h>
#include <stddef.h>

struct conf_entry {
	char *section; /* "" for none is never stored: keys need a section */
	char *key;
	char *value;
	int line;
};

struct conf {
	struct conf_entry *entries; /* in file order */
	size_t len;
};

typedef void (*conf_warn_fn)(void *data, const char *name, int line,
	const char *msg);

/* Parse text. name is used only in warnings. Always succeeds; out must be
 * released with conf_finish. */
void conf_parse_string(struct conf *out, const char *text, const char *name,
	conf_warn_fn warn, void *data);

/* Parse a file. Returns false, with out empty, if it can't be read. */
bool conf_parse_file(struct conf *out, const char *path,
	conf_warn_fn warn, void *data);

/* The value of the last matching entry, or NULL. Names ignore case. */
const char *conf_get(const struct conf *conf, const char *section,
	const char *key);

void conf_finish(struct conf *conf);

#endif
