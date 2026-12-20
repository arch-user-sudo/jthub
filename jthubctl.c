/* jthubctl - send a command to a running jthub.
 *
 * Usage:
 *   jthubctl accent '#RRGGBB'      change the accent live
 *   jthubctl '#RRGGBB'            shorthand for the same
 *   jthubctl rainbow [on|off|toggle]  cycle accent colours
 *   jthubctl fonts               re-read /etc/jt/fonts.conf
 *   jthubctl quit                close the hub
 */
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>

static int
ctl_path(char *buf, size_t n)
{
	const char *rt = getenv("XDG_RUNTIME_DIR");
	int len;

	if (rt && rt[0])
		len = snprintf(buf, n, "%s/jthub-ctl.sock", rt);
	else
		len = snprintf(buf, n, "/tmp/jthub-ctl-%u.sock", (unsigned)getuid());
	return len >= 0 && (size_t)len < n;
}

/* The server treats each line as one command: reject control characters so
 * an argument cannot smuggle a second command. */
static int
clean_arg(const char *s)
{
	if (!s)
		return 0;
	for (const unsigned char *p = (const unsigned char *)s; *p; p++)
		if (*p < 0x20 || *p == 0x7F)
			return 0;
	return 1;
}

static int
build_line(char *buf, size_t n, const char *fmt, ...)
{
	va_list ap;
	int len;

	va_start(ap, fmt);
	len = vsnprintf(buf, n, fmt, ap);
	va_end(ap);
	if (len < 0 || (size_t)len >= n) {
		fprintf(stderr, "jthubctl: command too long\n");
		return 0;
	}
	return 1;
}

int
main(int argc, char **argv)
{
	char line[256] = "";
	char path[256];
	int ok = 0;

	if (!ctl_path(path, sizeof path)) {
		fprintf(stderr, "jthubctl: control socket path too long\n");
		return 1;
	}
	if (argc < 2) {
		fprintf(stderr,
		    "usage: %s accent '#RRGGBB' | rainbow [on|off|toggle] | fonts\n",
		    argv[0]);
		return 2;
	}

	if (!strcmp(argv[1], "accent") && argc >= 3) {
		if (clean_arg(argv[2]))
			ok = build_line(line, sizeof line, "accent %s\n", argv[2]);
	} else if (!strcmp(argv[1], "rainbow")) {
		if (argc == 2)
			ok = build_line(line, sizeof line, "rainbow\n");
		else if (argc == 3 &&
		         (!strcmp(argv[2], "on") || !strcmp(argv[2], "off") ||
		          !strcmp(argv[2], "toggle")))
			ok = build_line(line, sizeof line, "rainbow %s\n", argv[2]);
		else {
			fprintf(stderr, "%s: rainbow takes on, off or toggle\n",
			        argv[0]);
			return 2;
		}
	} else if (!strcmp(argv[1], "fonts")) {
		ok = build_line(line, sizeof line, "fonts\n");
	} else if (!strcmp(argv[1], "quit")) {
		ok = build_line(line, sizeof line, "quit\n");
	} else if (argv[1][0] == '#') {
		if (clean_arg(argv[1]))
			ok = build_line(line, sizeof line, "accent %s\n", argv[1]);
	} else {
		fprintf(stderr, "%s: unknown command '%s'\n", argv[0], argv[1]);
		return 2;
	}
	if (!ok)
		return 2;

	int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	if (fd < 0) {
		perror("jthubctl: socket");
		return 1;
	}

	struct sockaddr_un addr = { .sun_family = AF_UNIX };
	if (strlen(path) >= sizeof(addr.sun_path)) {
		fprintf(stderr, "jthubctl: path too long: %s\n", path);
		close(fd);
		return 1;
	}
	memcpy(addr.sun_path, path, strlen(path) + 1);

	if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
		fprintf(stderr, "jthubctl: is jthub running? (%s)\n", path);
		close(fd);
		return 1;
	}

	size_t len = strlen(line), off = 0;
	while (off < len) {
		ssize_t n = write(fd, line + off, len - off);

		if (n < 0) {
			if (errno == EINTR)
				continue;
			perror("jthubctl: write");
			close(fd);
			return 1;
		}
		if (n == 0) {
			fprintf(stderr, "jthubctl: write failed\n");
			close(fd);
			return 1;
		}
		off += (size_t)n;
	}
	close(fd);
	return 0;
}
