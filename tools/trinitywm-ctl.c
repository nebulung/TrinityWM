// SPDX-License-Identifier: GPL-2.0-or-later
/* trinitywm-ctl: send one request to a running TrinityWM and print the
 * reply. Exits 1 if the reply is an error, 2 if TrinityWM can't be reached.
 */
#define _DEFAULT_SOURCE
#include <dirent.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

static const char usage[] =
	"Usage: trinitywm-ctl REQUEST...\n"
	"\n"
	"  action \"LIST\"   run actions on the focused window, such as\n"
	"                  trinitywm-ctl action \"Raise; Execute foot\"\n"
	"  windows         list the windows: id, focused, size and place,\n"
	"                  states, app id, title\n"
	"  reload          read the settings and theme again\n"
	"  help            list the requests TrinityWM knows\n"
	"\n"
	"The socket is $TRINITYWM_SOCK, else the one for $WAYLAND_DISPLAY,\n"
	"else the only trinitywm.*.sock in $XDG_RUNTIME_DIR.\n";

/* Find the socket. Returns false with a message printed if it can't. */
static bool find_socket(char *path, size_t size) {
	const char *env = getenv("TRINITYWM_SOCK");
	if (env && env[0]) {
		snprintf(path, size, "%s", env);
		return true;
	}
	const char *dir = getenv("XDG_RUNTIME_DIR");
	if (!dir || !dir[0]) {
		fprintf(stderr, "trinitywm-ctl: XDG_RUNTIME_DIR is not set\n");
		return false;
	}
	const char *display = getenv("WAYLAND_DISPLAY");
	if (display && display[0] && !strchr(display, '/')) {
		snprintf(path, size, "%s/trinitywm.%s.sock", dir, display);
		if (access(path, F_OK) == 0) {
			return true;
		}
	}
	DIR *d = opendir(dir);
	int found = 0;
	if (d) {
		struct dirent *e;
		while ((e = readdir(d)) != NULL) {
			size_t len = strlen(e->d_name);
			if (strncmp(e->d_name, "trinitywm.", 10) == 0 && len > 15 &&
					strcmp(e->d_name + len - 5, ".sock") == 0) {
				if (found++ == 0) {
					snprintf(path, size, "%s/%s", dir, e->d_name);
				}
			}
		}
		closedir(d);
	}
	if (found == 1) {
		return true;
	}
	fprintf(stderr, found ? "trinitywm-ctl: several TrinityWMs are "
		"running; set TRINITYWM_SOCK\n" : "trinitywm-ctl: TrinityWM is "
		"not running\n");
	return false;
}

int main(int argc, char **argv) {
	if (argc < 2 || strcmp(argv[1], "-h") == 0 ||
			strcmp(argv[1], "--help") == 0) {
		fputs(usage, argc < 2 ? stderr : stdout);
		return argc < 2 ? 2 : 0;
	}
	char request[4096];
	size_t len = 0;
	for (int i = 1; i < argc; i++) {
		int n = snprintf(request + len, sizeof(request) - len, "%s%s",
			i > 1 ? " " : "", argv[i]);
		if (n < 0 || (size_t)n >= sizeof(request) - len - 1) {
			fprintf(stderr, "trinitywm-ctl: request too long\n");
			return 2;
		}
		len += n;
	}
	if (strchr(request, '\n')) {
		fprintf(stderr, "trinitywm-ctl: a request is one line\n");
		return 2;
	}
	request[len++] = '\n';

	struct sockaddr_un addr = {.sun_family = AF_UNIX};
	if (!find_socket(addr.sun_path, sizeof(addr.sun_path))) {
		return 2;
	}
	int fd = socket(AF_UNIX, SOCK_STREAM, 0);
	if (fd < 0 || connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
		perror("trinitywm-ctl: can't connect");
		return 2;
	}
	if (write(fd, request, len) != (ssize_t)len) {
		perror("trinitywm-ctl: can't send");
		return 2;
	}
	char reply[4096];
	ssize_t n;
	bool first = true, error = false;
	while ((n = read(fd, reply, sizeof(reply))) > 0) {
		if (first) {
			error = n >= 6 && strncmp(reply, "error:", 6) == 0;
			first = false;
		}
		fwrite(reply, 1, n, stdout);
	}
	close(fd);
	if (first) {
		fprintf(stderr, "trinitywm-ctl: no reply\n");
		return 2;
	}
	return error ? 1 : 0;
}
