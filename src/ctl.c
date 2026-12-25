// SPDX-License-Identifier: GPL-2.0-or-later
#define _GNU_SOURCE
#include "ctl.h"

#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>
#include <wlr/util/log.h>

#define MAX_REQUEST 4096

struct ctl {
	struct wl_event_loop *loop;
	struct wl_event_source *source;
	int fd;
	char path[sizeof(((struct sockaddr_un *)0)->sun_path)];
	ctl_handler handler;
	void *data;
};

struct ctl_client {
	struct ctl *ctl;
	struct wl_event_source *source;
	int fd;
	char buf[MAX_REQUEST];
	size_t len;
};

void ctl_printf(struct ctl_reply *reply, const char *fmt, ...) {
	va_list ap;
	va_start(ap, fmt);
	int n = vsnprintf(NULL, 0, fmt, ap);
	va_end(ap);
	if (n < 0) {
		return;
	}
	if (reply->len + n + 1 > reply->size) {
		size_t size = (reply->len + n + 1) * 2;
		char *text = realloc(reply->text, size);
		if (text == NULL) {
			return;
		}
		reply->text = text;
		reply->size = size;
	}
	va_start(ap, fmt);
	vsnprintf(reply->text + reply->len, n + 1, fmt, ap);
	va_end(ap);
	reply->len += n;
}

static void client_close(struct ctl_client *client) {
	wl_event_source_remove(client->source);
	close(client->fd);
	free(client);
}

static void client_answer(struct ctl_client *client) {
	struct ctl_reply reply = {0};
	client->ctl->handler(client->ctl->data, client->buf, &reply);
	if (reply.len == 0) {
		ctl_printf(&reply, "ok\n");
	}
	/* Replies are small; the socket buffer takes them whole. A client that
	 * never reads loses the rest rather than stalling the compositor. */
	size_t off = 0;
	while (off < reply.len) {
		ssize_t n = send(client->fd, reply.text + off, reply.len - off,
			MSG_DONTWAIT | MSG_NOSIGNAL);
		if (n <= 0) {
			break;
		}
		off += n;
	}
	free(reply.text);
	client_close(client);
}

static int client_readable(int fd, uint32_t mask, void *data) {
	struct ctl_client *client = data;
	if (mask & (WL_EVENT_HANGUP | WL_EVENT_ERROR)) {
		client_close(client);
		return 0;
	}
	ssize_t n = read(fd, client->buf + client->len,
		sizeof(client->buf) - 1 - client->len);
	if (n < 0 && (errno == EAGAIN || errno == EINTR)) {
		return 0;
	}
	if (n <= 0 && client->len == 0) {
		client_close(client);
		return 0;
	}
	client->len += n > 0 ? n : 0;
	client->buf[client->len] = '\0';
	char *nl = strchr(client->buf, '\n');
	if (nl) {
		*nl = '\0';
	} else if (n > 0 && client->len < sizeof(client->buf) - 1) {
		return 0; /* wait for the rest of the line */
	}
	client_answer(client);
	return 0;
}

static int ctl_acceptable(int fd, uint32_t mask, void *data) {
	struct ctl *ctl = data;
	int cfd = accept4(fd, NULL, NULL, SOCK_NONBLOCK | SOCK_CLOEXEC);
	if (cfd < 0) {
		return 0;
	}
	struct ctl_client *client = calloc(1, sizeof(*client));
	if (client == NULL) {
		close(cfd);
		return 0;
	}
	client->ctl = ctl;
	client->fd = cfd;
	client->source = wl_event_loop_add_fd(ctl->loop, cfd, WL_EVENT_READABLE,
		client_readable, client);
	if (client->source == NULL) {
		close(cfd);
		free(client);
	}
	return 0;
}

struct ctl *ctl_create(struct wl_event_loop *loop, const char *name,
		ctl_handler handler, void *data) {
	const char *dir = getenv("XDG_RUNTIME_DIR");
	if (dir == NULL || dir[0] == '\0') {
		wlr_log(WLR_ERROR, "XDG_RUNTIME_DIR is not set; no trinitywm-ctl");
		return NULL;
	}
	struct ctl *ctl = calloc(1, sizeof(*ctl));
	if (ctl == NULL) {
		return NULL;
	}
	int n = snprintf(ctl->path, sizeof(ctl->path), "%s/trinitywm.%s.sock",
		dir, name);
	if (n < 0 || (size_t)n >= sizeof(ctl->path)) {
		wlr_log(WLR_ERROR, "Control socket path too long; no trinitywm-ctl");
		free(ctl);
		return NULL;
	}
	ctl->loop = loop;
	ctl->handler = handler;
	ctl->data = data;
	ctl->fd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
	struct sockaddr_un addr = {.sun_family = AF_UNIX};
	memcpy(addr.sun_path, ctl->path, sizeof(addr.sun_path));
	/* The Wayland socket of the same name is ours, so any old file here was
	 * left by a TrinityWM that crashed. */
	unlink(ctl->path);
	mode_t old = umask(0077);
	bool ok = ctl->fd >= 0 &&
		bind(ctl->fd, (struct sockaddr *)&addr, sizeof(addr)) == 0 &&
		listen(ctl->fd, 8) == 0;
	umask(old);
	if (ok) {
		ctl->source = wl_event_loop_add_fd(loop, ctl->fd, WL_EVENT_READABLE,
			ctl_acceptable, ctl);
	}
	if (!ok || ctl->source == NULL) {
		wlr_log_errno(WLR_ERROR, "Can't open %s; no trinitywm-ctl", ctl->path);
		if (ctl->fd >= 0) {
			close(ctl->fd);
		}
		free(ctl);
		return NULL;
	}
	return ctl;
}

const char *ctl_path(const struct ctl *ctl) {
	return ctl->path;
}

void ctl_destroy(struct ctl *ctl) {
	if (ctl == NULL) {
		return;
	}
	wl_event_source_remove(ctl->source);
	close(ctl->fd);
	unlink(ctl->path);
	free(ctl);
}
