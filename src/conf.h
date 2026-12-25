// SPDX-License-Identifier: GPL-2.0-or-later
/* The shared parser for every TrinityWM file: settings, keys, mouse, menus,
 * rules and themes.
 *
 * Format: Section { Key = "value" }. Sections may nest; a nested section's
 * name is its path joined with dots, such as "Buttons.Close". A name may be
 * put in quotes to hold spaces, such as "Mod4 Shift a" = "Close". A section
 * name can hold a dot only in quotes, such as a rule's "app_id=org.foo".
 * Each opened section gets its own block number, so two sections of the
 * same name stay apart.
 *
 * Comments: # or // to the end of the line, and slash-star ... star-slash
 * across lines, anywhere outside quotes. Inside quotes, \" \\ and \$ are
 * escapes.
 *
 * Variables: $Name = "value" sets one, anywhere. $Name or ${Name} in a later
 * value is replaced by it. $_NAME reads the environment variable NAME. A value
 * is expanded when it is set, so variables can never refer to each other in a
 * loop. An unknown $Name is kept as written, with a warning.
 *
 * INCLUDE = "file" reads another file in place, inside the current section.
 * A relative path is relative to the including file; ~/ is the home folder.
 * Including a file that is already being read is refused.
 *
 * Templates: Define Name { ... } stores entries without adding them. @Name
 * inside a section adds a copy of them there, nested sections included.
 *
 * Layering: conf_add_file can be called many times on one conf, such as the
 * system file then the user's. Later entries win, and variables and templates
 * carry over from one file to the next.
 *
 * A mistake is reported through the warn callback with its line number, and
 * only the rest of that line is skipped. Nothing here stops the caller.
 */
#ifndef TRINITYWM_CONF_H
#define TRINITYWM_CONF_H

#include <stdbool.h>
#include <stddef.h>

struct conf_entry {
	const char *file; /* the name it was read from, owned by the conf */
	char *section;    /* never "": keys need a section */
	char *key;
	char *value;
	int line;
	unsigned block;   /* the section it was in; unique within the conf */
};

struct conf_var;
struct conf_template;

struct conf {
	struct conf_entry *entries; /* in file order */
	size_t len;
	unsigned nblocks; /* sections opened so far */
	char **sections;  /* the path of each section opened, even if empty */
	size_t nsections;
	/* Private to conf.c. */
	char **files;
	size_t nfiles;
	struct conf_var *vars;
	size_t nvars;
	struct conf_template *templates;
	size_t ntemplates;
};

typedef void (*conf_warn_fn)(void *data, const char *name, int line,
	const char *msg);

void conf_init(struct conf *conf);

/* Add the entries in text. name is used in warnings; INCLUDE paths are
 * relative to its folder. */
void conf_add_string(struct conf *conf, const char *text, const char *name,
	conf_warn_fn warn, void *data);

/* Add the entries in a file. Returns false, adding nothing, if it can't be
 * read. */
bool conf_add_file(struct conf *conf, const char *path,
	conf_warn_fn warn, void *data);

/* conf_init, then conf_add_*. Release out with conf_finish either way. */
void conf_parse_string(struct conf *out, const char *text, const char *name,
	conf_warn_fn warn, void *data);
bool conf_parse_file(struct conf *out, const char *path,
	conf_warn_fn warn, void *data);

/* The value of the last matching entry, or NULL. Names ignore case. */
const char *conf_get(const struct conf *conf, const char *section,
	const char *key);

/* Whether a section with this path was opened, even with nothing in it.
 * Names ignore case. */
bool conf_has_section(const struct conf *conf, const char *path);

/* A variable's value, or NULL. Names ignore case. */
const char *conf_var(const struct conf *conf, const char *name);

void conf_finish(struct conf *conf);

#endif
