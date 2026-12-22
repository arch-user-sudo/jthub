/* theme.c - follows the jtsettings colour scheme.
 *
 * The palette is jtsettings' dark zen scheme; the accent is the same live
 * value jtsettings exposes through its control socket:
 *
 *   /etc/jt/accent.conf           shared accent, polled for changes
 *   /etc/jt/rainbow.conf          shared rainbow on/off boot flag
 *   $XDG_RUNTIME_DIR/jthub-ctl.sock  accent / rainbow / fonts / quit
 *
 * The rainbow wheel, accent derivation and ink-on-accent rule are ported
 * from jtsettings so the hub matches it hue for hue.
 */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "theme.h"
#include "draw.h"
#include "config.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

#define ACCENT_CONF_PATH  "/etc/jt/accent.conf"
#define RAINBOW_CONF_PATH "/etc/jt/rainbow.conf"
#define FONTS_CONF_PATH   "/etc/jt/fonts.conf"

unsigned accent_rgb = 0xE8A03C;
unsigned accent_hi_rgb = 0xF2B25C;
unsigned accent_lo_rgb = 0xCE8A2F;
unsigned on_accent_rgb = 0x14100A;

static unsigned accent_base_rgb = 0xE8A03C;
int rainbow_mode = 0;
static double rainbow_start = 0.0;

static time_t accent_conf_mtime;
static double last_conf_poll = -1e9;

static char g_font_family[128] = "Monospace";

/* ------------------------------------------------------------------ */
/* colour helpers                                                      */
static double
clampd(double v, double lo, double hi)
{
	if (!isfinite(v))
		return lo;
	return v < lo ? lo : (v > hi ? hi : v);
}

uint32_t
theme_mix(uint32_t rgb, uint32_t toward, double amount)
{
	unsigned r, g, b;

	amount = clampd(amount, 0.0, 1.0);
	r = (unsigned)lround(((rgb >> 16) & 0xFF) * (1.0 - amount) +
	                     ((toward >> 16) & 0xFF) * amount);
	g = (unsigned)lround(((rgb >> 8) & 0xFF) * (1.0 - amount) +
	                     ((toward >> 8) & 0xFF) * amount);
	b = (unsigned)lround((rgb & 0xFF) * (1.0 - amount) +
	                     (toward & 0xFF) * amount);
	return (r << 16) | (g << 8) | b;
}

uint32_t
theme_tint(int which)
{
	switch (which) {
	case TINT_ACCENT:    return C_ACCENT;
	case TINT_ACCENT_HI: return C_ACCENT_HI;
	case TINT_ACCENT_LO: return C_ACCENT_LO;
	case TINT_GREEN:     return C_GREEN;
	case TINT_NEUTRAL:   return C_TRACK;
	case TINT_FAINT:     return C_FAINT;
	case TINT_SOFT:      return theme_mix(C_CARD, C_ACCENT, 0.16);
	default:             return C_ACCENT;
	}
}

/* ------------------------------------------------------------------ */
/* accent                                                              */
static int
accent_hex_nibble(char c)
{
	if (c >= '0' && c <= '9') return c - '0';
	if (c >= 'a' && c <= 'f') return c - 'a' + 10;
	if (c >= 'A' && c <= 'F') return c - 'A' + 10;
	return -1;
}

static int
accent_parse(const char *s, unsigned *out)
{
	unsigned value = 0;

	if (!s)
		return 0;
	if (*s == '#')
		s++;
	else if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
		s += 2;
	if (strlen(s) != 6)
		return 0;
	for (int i = 0; i < 6; i++) {
		int nibble = accent_hex_nibble(s[i]);

		if (nibble < 0)
			return 0;
		value = (value << 4) | (unsigned)nibble;
	}
	*out = value;
	return 1;
}

static double
accent_linear_channel(unsigned channel)
{
	double c = channel / 255.0;

	return c <= 0.04045 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4);
}

static double
accent_luminance(unsigned rgb)
{
	return 0.2126 * accent_linear_channel((rgb >> 16) & 0xFF) +
	       0.7152 * accent_linear_channel((rgb >> 8) & 0xFF) +
	       0.0722 * accent_linear_channel(rgb & 0xFF);
}

static unsigned
accent_ink(unsigned rgb)
{
	return accent_luminance(rgb) > 0.42 ? 0x14100A : 0xFFFFFF;
}

/* One full hue wheel every eight seconds, identical to jtsettings. */
static unsigned
rainbow_color(double t)
{
	double phase = fmod(t, 8.0);
	double h, f, q, r = 0.0, g = 0.0, b = 0.0;
	int i;

	if (phase < 0.0)
		phase += 8.0;
	h = phase * 0.75;
	i = (int)h;
	f = h - i;
	q = 1.0 - f;
	switch (i) {
	case 0: r = 1.0; g = f;   b = 0.0; break;
	case 1: r = q;   g = 1.0; b = 0.0; break;
	case 2: r = 0.0; g = 1.0; b = f;   break;
	case 3: r = 0.0; g = q;   b = 1.0; break;
	case 4: r = f;   g = 0.0; b = 1.0; break;
	default:r = 1.0; g = 0.0; b = q;   break;
	}
	return ((unsigned)lround(r * 255.0) << 16) |
	       ((unsigned)lround(g * 255.0) << 8) |
	       (unsigned)lround(b * 255.0);
}

static void
accent_apply(unsigned rgb)
{
	accent_rgb = rgb;
	accent_hi_rgb = theme_mix(rgb, 0xFFFFFF, 0.16);
	accent_lo_rgb = theme_mix(rgb, 0x000000, 0.14);
	on_accent_rgb = accent_ink(rgb);
}

static void
accent_set(unsigned rgb)
{
	accent_base_rgb = rgb;
	accent_apply(rgb);
}

static void
rainbow_set(int on, double t)
{
	int was_on = rainbow_mode;

	rainbow_mode = on ? 1 : 0;
	if (rainbow_mode) {
		if (!was_on) {
			accent_base_rgb = accent_rgb;
			rainbow_start = t;
			accent_apply(rainbow_color(0.0));
		}
	} else if (was_on) {
		accent_apply(accent_base_rgb);
	}
}

/* Returns 1 only when the displayed hue changed. */
static int
accent_tick(double t)
{
	unsigned rgb;

	if (!rainbow_mode)
		return 0;
	rgb = rainbow_color(t - rainbow_start);
	if (rgb == accent_rgb)
		return 0;
	accent_apply(rgb);
	return 1;
}

/* ------------------------------------------------------------------ */
/* shared config files                                                 */
static double
mono_sec(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

static int
accent_read_conf(unsigned *rgb)
{
	FILE *f = fopen(ACCENT_CONF_PATH, "r");
	char buf[64];
	int found = 0;

	if (!f)
		return 0;
	if (fgets(buf, sizeof buf, f)) {
		char *s = buf, *e;

		while (*s == ' ' || *s == '\t')
			s++;
		e = s + strlen(s);
		while (e > s && (e[-1] == ' ' || e[-1] == '\t' ||
		                 e[-1] == '\n' || e[-1] == '\r'))
			*--e = '\0';
		found = accent_parse(s, rgb);
	}
	fclose(f);
	return found;
}

static void
accent_load_default(void)
{
	struct stat st;
	unsigned rgb;

	if (stat(ACCENT_CONF_PATH, &st) == 0)
		accent_conf_mtime = st.st_mtime;
	if (accent_read_conf(&rgb))
		accent_set(rgb);
}

/* Mirror the toggle into the shared boot flag, exactly like jtsettings:
 * jtgreeter and the rest of the session read it at startup. */
static int
rainbow_system_write(int on)
{
	FILE *f;
	int ok;

	if (mkdir("/etc/jt", 0755) != 0 && errno != EEXIST)
		return 0;
	f = fopen(RAINBOW_CONF_PATH, "w");
	if (!f)
		return 0;
	fprintf(f, "rainbow=%s\n", on ? "on" : "off");
	ok = ferror(f) == 0;
	if (fclose(f) != 0)
		ok = 0;
	if (ok)
		chmod(RAINBOW_CONF_PATH, 0666);
	return ok;
}

static void
rainbow_load_default(void)
{
	FILE *f = fopen(RAINBOW_CONF_PATH, "r");
	char buf[64];

	if (!f)
		return;
	if (fgets(buf, sizeof buf, f)) {
		char *nl = strpbrk(buf, "\r\n");
		static const char prefix[] = "rainbow=";

		if (nl)
			*nl = '\0';
		if (!strncmp(buf, prefix, sizeof(prefix) - 1) &&
		    !strcmp(buf + sizeof(prefix) - 1, "on"))
			rainbow_set(1, mono_sec());
	}
	fclose(f);
}

/* Follow /etc/jt/accent.conf even when JTLab did not broadcast to us.
 * The mtime check keeps this cheap.  Rainbow owns the accent: consume the
 * mtime change without adopting the colour so "rainbow off" restores the
 * original base. */
static bool
accent_conf_poll(void)
{
	struct stat st;
	unsigned rgb;

	if (stat(ACCENT_CONF_PATH, &st) != 0)
		return false;
	if (accent_conf_mtime != 0 && st.st_mtime == accent_conf_mtime)
		return false;
	accent_conf_mtime = st.st_mtime;
	if (rainbow_mode)
		return false;
	if (accent_read_conf(&rgb)) {
		if (accent_rgb == rgb)
			return false;
		accent_set(rgb);
		return true;
	}
	return false;
}

/* ------------------------------------------------------------------ */
/* fonts                                                               */
static void
fonts_load(void)
{
	FILE *f = fopen(FONTS_CONF_PATH, "r");
	char line[256];

	if (!f)
		return;
	while (fgets(line, sizeof line, f)) {
		char *s = line, *e;

		while (*s == ' ' || *s == '\t')
			s++;
		if (*s == '#')
			continue;
		if (strncmp(s, "font=", 5))
			continue;
		s += 5;
		e = s + strlen(s);
		while (e > s && (e[-1] == ' ' || e[-1] == '\t' ||
		                 e[-1] == '\n' || e[-1] == '\r'))
			*--e = '\0';
		if (*s) {
			snprintf(g_font_family, sizeof g_font_family, "%s", s);
			draw_font_family_set(g_font_family);
		}
	}
	fclose(f);
}

const char *
theme_font_family(void)
{
	return g_font_family;
}

/* ------------------------------------------------------------------ */
/* control socket                                                      */
#define CTL_CLIENT_QUEUE 4

static int  ctl_fd = -1;
static int  ctl_client_fd = -1;
static int  ctl_queued[CTL_CLIENT_QUEUE];
static int  ctl_queued_count;
static char ctl_buf[256];
static size_t ctl_len;
static dev_t ctl_dev;
static ino_t ctl_ino;
static bool ctl_quit;

static void
ctl_path(char *buf, size_t n)
{
	const char *rt = getenv("XDG_RUNTIME_DIR");
	int len;

	if (rt && rt[0])
		len = snprintf(buf, n, "%s/jthub-ctl.sock", rt);
	else
		len = snprintf(buf, n, "/tmp/jthub-ctl-%u.sock",
		               (unsigned)getuid());
	if (len < 0 || (size_t)len >= n)
		buf[0] = '\0';
}

static void
ctl_unlink_owned(const char *path)
{
	struct stat st;

	if (!path || !*path || (ctl_dev == 0 && ctl_ino == 0))
		return;
	if (lstat(path, &st) == 0 && S_ISSOCK(st.st_mode) &&
	    st.st_dev == ctl_dev && st.st_ino == ctl_ino)
		unlink(path);
}

static bool
ctl_handle_line(char *line)
{
	size_t n;

	while (*line == ' ' || *line == '\t')
		line++;
	n = strlen(line);
	while (n > 0 && (line[n - 1] == ' ' || line[n - 1] == '\t' ||
	                line[n - 1] == '\r' || line[n - 1] == '\n'))
		line[--n] = '\0';

	if (!strncmp(line, "rainbow", 7) &&
	    (line[7] == '\0' || line[7] == ' ' || line[7] == '\t')) {
		const char *arg = line + 7;
		int on;

		while (*arg == ' ' || *arg == '\t')
			arg++;
		if (!*arg || !strcmp(arg, "toggle"))
			on = !rainbow_mode;
		else if (!strcmp(arg, "on"))
			on = 1;
		else if (!strcmp(arg, "off"))
			on = 0;
		else
			return false;
		rainbow_set(on, mono_sec());
		rainbow_system_write(rainbow_mode);
		return true;
	}

	if (!strncmp(line, "accent", 6) &&
	    (line[6] == ' ' || line[6] == '\t')) {
		const char *arg = line + 6;
		unsigned rgb;

		while (*arg == ' ' || *arg == '\t')
			arg++;
		if (accent_parse(arg, &rgb)) {
			if (rainbow_mode)
				rainbow_set(0, mono_sec());
			accent_set(rgb);
			rainbow_system_write(0);
			return true;
		}
		return false;
	}

	if (!strcmp(line, "quit")) {
		ctl_quit = true;
		return false;
	}

	if (!strcmp(line, "fonts")) {
		fonts_load();
		return true;
	}


	if (!strcmp(line, "rainbow") || !strcmp(line, "accent")) {
		/* Bare command: report nothing, just consume it. */
		return false;
	}

	return false;
}

static void
ctl_close_client(void)
{
	if (ctl_client_fd >= 0) {
		close(ctl_client_fd);
		ctl_client_fd = -1;
	}
	ctl_len = 0;
	if (ctl_queued_count > 0) {
		ctl_client_fd = ctl_queued[0];
		memmove(ctl_queued, ctl_queued + 1,
		        (size_t)(ctl_queued_count - 1) * sizeof(ctl_queued[0]));
		ctl_queued_count--;
	}
}

int
theme_ctl_fd(void)
{
	return ctl_fd;
}

int
theme_ctl_client_fd(void)
{
	return ctl_client_fd;
}

void
theme_ctl_accept(void)
{
	for (int accepted = 0; accepted < 8; accepted++) {
		int fd = accept4(ctl_fd, NULL, NULL, SOCK_NONBLOCK | SOCK_CLOEXEC);

		if (fd < 0) {
			if (errno == EINTR)
				continue;
			break;
		}
		if (ctl_client_fd >= 0) {
			if (ctl_queued_count < CTL_CLIENT_QUEUE)
				ctl_queued[ctl_queued_count++] = fd;
			else
				close(fd);
			continue;
		}
		ctl_client_fd = fd;
		ctl_len = 0;
	}
}

/* Read one client; returns true when the hub should repaint. */
bool
theme_ctl_read(void)
{
	char buf[128];
	bool changed = false;

	if (ctl_client_fd < 0)
		return false;

	for (int reads = 0; reads < 32; reads++) {
		ssize_t n = read(ctl_client_fd, buf, sizeof buf);

		if (n > 0) {
			if (ctl_len + (size_t)n > sizeof ctl_buf - 1) {
				ctl_close_client();
				return changed;
			}
			memcpy(ctl_buf + ctl_len, buf, (size_t)n);
			ctl_len += (size_t)n;
			continue;
		}
		if (n == 0) {
			/* flush a final unterminated line */
			if (ctl_len > 0) {
				ctl_buf[ctl_len] = '\0';
				changed |= ctl_handle_line(ctl_buf);
				ctl_len = 0;
			}
			ctl_close_client();
			return changed;
		}
		if (errno == EINTR)
			continue;
		if (errno != EAGAIN && errno != EWOULDBLOCK) {
			ctl_close_client();
			return changed;
		}
		break;
	}

	/* consume every complete line */
	size_t start = 0;
	for (size_t i = 0; i < ctl_len; i++) {
		if (ctl_buf[i] == '\n') {
			ctl_buf[i] = '\0';
			changed |= ctl_handle_line(ctl_buf + start);
			start = i + 1;
		}
	}
	if (start > 0) {
		memmove(ctl_buf, ctl_buf + start, ctl_len - start);
		ctl_len -= start;
	}
	return changed;
}

static bool
ctl_start(void)
{
	char path[256];
	struct sockaddr_un addr = { .sun_family = AF_UNIX };
	struct stat st;
	mode_t old_umask;
	int fd, bound;

	ctl_path(path, sizeof path);
	if (!path[0] || strlen(path) >= sizeof addr.sun_path)
		return false;
	memcpy(addr.sun_path, path, strlen(path) + 1);

	unlink(path);
	fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
	if (fd < 0)
		return false;

	old_umask = umask(0077);
	bound = bind(fd, (struct sockaddr *)&addr, sizeof addr);
	umask(old_umask);
	if (bound < 0) {
		close(fd);
		return false;
	}
	if (lstat(path, &st) != 0 || !S_ISSOCK(st.st_mode)) {
		close(fd);
		return false;
	}
	ctl_dev = st.st_dev;
	ctl_ino = st.st_ino;
	if (listen(fd, CTL_CLIENT_QUEUE) < 0) {
		close(fd);
		ctl_unlink_owned(path);
		return false;
	}
	ctl_fd = fd;
	ctl_client_fd = -1;
	ctl_queued_count = 0;
	ctl_len = 0;
	return true;
}

/* ------------------------------------------------------------------ */
/* lifecycle                                                           */
void
theme_init(void)
{
	memset(ctl_queued, -1, sizeof ctl_queued);
	accent_apply(accent_base_rgb);
	accent_load_default();
	rainbow_load_default();
	fonts_load();
}

bool
theme_ctl_start(void)
{
	return ctl_start();
}

void
theme_fini(void)
{
	while (ctl_client_fd >= 0 || ctl_queued_count > 0)
		ctl_close_client();
	if (ctl_fd >= 0) {
		char path[256];

		ctl_path(path, sizeof path);
		ctl_unlink_owned(path);
		close(ctl_fd);
		ctl_fd = -1;
	}
}

bool
theme_tick(double now)
{
	bool changed = false;

	if (rainbow_mode)
		changed |= accent_tick(now) != 0;
	if (now - last_conf_poll >= 1.0) {
		last_conf_poll = now;
		changed |= accent_conf_poll();
	}
	return changed;
}

/* Ask the hub to close, exactly like a "quit" on the control socket.
 * Actions that launch a full-screen tool (the screenshot selector) use
 * this so the hub does not sit in the way. */
void
theme_request_quit(void)
{
	ctl_quit = true;
}

/* One-shot: true when a "quit" arrived on the control socket. */
bool
theme_quit_requested(void)
{
	bool q = ctl_quit;

	ctl_quit = false;
	return q;
}


