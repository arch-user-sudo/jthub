/* overview.c - the Slab Hub Overview, redrawn in cairo for jthub.
 *
 * Geometry follows the QML source (HubOverlay.qml) one-to-one: a 1012x532
 * content grid under a 36px header, a 206px left rail and a 796px right
 * canvas split into three rows.  The outer shell and close button are
 * intentionally absent - only the cards remain, on a transparent layer.
 *
 * Colours come from jtsettings: dark zen surfaces, #404040 frames and the
 * live accent (switchable over the control socket, rainbow-capable).
 */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "overview.h"
#include "config.h"
#include "data.h"
#include "draw.h"
#include "icons.h"
#include "theme.h"
#include "toplevel.h"

#include <errno.h>
#include <gio/gio.h>
#include <gio/gdesktopappinfo.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define RIGHT_X 216.0

#define R_CARD  10.0
#define R_CTRL  8.0

/* ------------------------------------------------------------------ */
/* small helpers                                                       */
static void
set_rgb(cairo_t *cr, uint32_t hex, double a)
{
	cairo_set_source_rgba(cr,
	    ((hex >> 16) & 0xFF) / 255.0,
	    ((hex >> 8) & 0xFF) / 255.0,
	    (hex & 0xFF) / 255.0, a);
}

static uint32_t
ink_for(uint32_t rgb)
{
	double r = ((rgb >> 16) & 0xFF) / 255.0;
	double g = ((rgb >> 8) & 0xFF) / 255.0;
	double b = (rgb & 0xFF) / 255.0;

	r = r <= 0.04045 ? r / 12.92 : pow((r + 0.055) / 1.055, 2.4);
	g = g <= 0.04045 ? g / 12.92 : pow((g + 0.055) / 1.055, 2.4);
	b = b <= 0.04045 ? b / 12.92 : pow((b + 0.055) / 1.055, 2.4);
	return 0.2126 * r + 0.7152 * g + 0.0722 * b > 0.42
	       ? 0x14100A : 0xFFFFFF;
}

static void
border(cairo_t *cr, double x, double y, double w, double h, double r,
       uint32_t rgb, double alpha, double width)
{
	draw_round_rect(cr, x, y, w, h, r);
	set_rgb(cr, rgb, alpha);
	cairo_set_line_width(cr, width);
	cairo_stroke(cr);
}

static void
chip(cairo_t *cr, double x, double y, double w, double h, double r,
     uint32_t fill, int shadow)
{
	draw_slab(cr, x, y, w, h, r, fill, 0.85, shadow);
}

static void
card_tint(cairo_t *cr, double x, double y, double w, double h, double r,
          uint32_t rgb, double alpha)
{
	draw_card(cr, x, y, w, h, r);
	cairo_save(cr);
	draw_round_rect(cr, x, y, w, h, r);
	cairo_clip(cr);
	set_rgb(cr, rgb, alpha);
	cairo_paint(cr);
	cairo_restore(cr);
}

static void
initials_from(const char *name, char *out, size_t n)
{
	const char *parts[8];
	int np = 0;
	char buf[96];

	snprintf(buf, sizeof buf, "%s", name && *name ? name : "Hub");
	char *p = buf;
	while (*p && np < 8) {
		while (*p == ' ')
			p++;
		if (!*p)
			break;
		parts[np++] = p;
		while (*p && *p != ' ')
			p++;
		if (*p)
			*p++ = '\0';
	}
	if (np >= 2)
		snprintf(out, n, "%c%c", parts[0][0], parts[np - 1][0]);
	else if (np == 1)
		snprintf(out, n, "%.2s", parts[0]);
	else
		snprintf(out, n, "H");
	for (char *q = out; *q; q++)
		if (*q >= 'a' && *q <= 'z')
			*q -= 32;
}

static Icon
wx_icon(const char *key)
{
	if (!strcmp(key, "clear")) return ICON_WX_SUN;
	if (!strcmp(key, "partly")) return ICON_WX_PARTLY;
	if (!strcmp(key, "cloudy")) return ICON_WX_CLOUD;
	if (!strcmp(key, "fog")) return ICON_WX_FOG;
	if (!strcmp(key, "drizzle")) return ICON_WX_DRIZZLE;
	if (!strcmp(key, "rain")) return ICON_WX_RAIN;
	if (!strcmp(key, "showers")) return ICON_WX_HEAVY_RAIN;
	if (!strcmp(key, "snow")) return ICON_WX_SNOW;
	if (!strcmp(key, "storm")) return ICON_WX_STORM;
	return ICON_WX_SUN;
}

static void
fmt_micros(double us, char *out, size_t n)
{
	long sec;

	if (us <= 0) {
		snprintf(out, n, "0:00");
		return;
	}
	sec = (long)(us / 1000000.0);
	snprintf(out, n, "%ld:%02ld", sec / 60, sec % 60);
}

static int g_hover_item = -1;

static bool
item_hovered(int id)
{
	return id >= 0 && g_hover_item == id;
}

static const struct {
	const char *name;
	const char *host;
	const char *url;
	Icon icon;
	int tint;
} g_links[6] = {
	{ "GitHub",  "github.com",             "https://github.com",             ICON_GITHUB,  TINT_ACCENT },
	{ "YouTube", "youtube.com",            "https://youtube.com",            ICON_YOUTUBE, TINT_ACCENT_HI },
	{ "Gemini",  "gemini.google.com",      "https://gemini.google.com",      ICON_GEMINI,  TINT_ACCENT_LO },
	{ "Gmail",   "mail.google.com",        "https://mail.google.com",        ICON_GMAIL,   TINT_ACCENT },
	{ "Reddit",  "reddit.com",             "https://reddit.com",             ICON_REDDIT,  TINT_GREEN },
	{ "Fedora",  "docs.fedoraproject.org", "https://docs.fedoraproject.org",  ICON_FEDORA,  TINT_ACCENT_HI },
};


/* ------------------------------------------------------------------ */
/* left rail                                                           */
static void
draw_profile(cairo_t *cr, HubState *s, double x, double y)
{
	char initials[4];
	char uhost[160];

	draw_card(cr, x, y, 206, 166, R_CARD);

	/* avatar */
	double ax = x + 75, ay = y + 12;
	draw_fill_round_rect(cr, ax, ay, 56, 56, 12, TINT_ACCENT, 1.0);
	if (s->avatar[0])
		draw_image_rounded(cr, s->avatar, ax + 4, ay + 4, 48, 48, 8);
	else {
		initials_from(s->full_name, initials, sizeof initials);
		draw_text_mid(cr, initials, 20, WEIGHT_BOLD, C_ON_ACCENT, 1.0,
		              ax + 28, ay, 56, ALIGN_CENTER, 0);
	}
	border(cr, ax, ay, 56, 56, 12, C_BORDER, 0.9, 2.0);

	draw_text(cr, s->full_name, 13, WEIGHT_BOLD, C_FG, 1.0,
	          x + 103, y + 74, ALIGN_CENTER, 182);
	snprintf(uhost, sizeof uhost, "%s@%s", s->user, s->host);
	draw_mono(cr, uhost, 10, WEIGHT_MEDIUM, C_DIM, 1.0,
	          x + 103, y + 94, ALIGN_CENTER, 182);

	/* theme / screenshot / lock */
	static const Icon icons[3] = {
		ICON_THEME_MOON, ICON_SCREENSHOT, ICON_LOCK
	};
	for (int i = 0; i < 3; i++) {
		double bx = x + 24 + i * 56, by = y + 120;
		bool hov = item_hovered(OV_ITEM_PROFILE_THEME + i);
		uint32_t fill;

		if (i == 0)
			fill = hov ? C_ACCENT_HI : C_ACCENT;
		else
			fill = hov ? theme_mix(C_CARD, C_ACCENT, 0.20) : C_CARD;

		chip(cr, bx, by, 44, 30, R_CTRL, fill, 2);
		draw_icon(cr, icons[i], bx + 14, by + 7, 16,
		          i == 0 ? C_ON_ACCENT : C_FG);
	}
}

#define APP_COUNT 6

static const struct {
	const char *label;
	Icon icon;
} g_apps[APP_COUNT] = {
	{ "Browser",  ICON_BROWSER },
	{ "Terminal", ICON_TERMINAL },
	{ "File",     ICON_FOLDER },
	{ "Packages", ICON_BAG },
	{ "Settings", ICON_GEAR },
	{ "Display",  ICON_MONITOR },
};

#define APP_PILL_X      11.0
#define APP_PILL_Y      186.0   /* card y (176) + column inset (10) */
#define APP_PILL_PITCH  50.0
#define APP_PILL_W      184.0   /* 182 face + 2 shadow */
#define APP_PILL_H      42.0    /* 40 face + 2 shadow */

static void
draw_apps(cairo_t *cr, double x, double y)
{
	draw_card(cr, x, y, 206, 312, R_CARD);
	for (int i = 0; i < APP_COUNT; i++) {
		bool hov = item_hovered(OV_ITEM_APP(i));
		/* The slab hover lifts the face up-left over its fixed shadow. */
		double bx = x + 11 - (hov ? 1 : 0);
		double by = y + 10 + i * 50 - (hov ? 1 : 0);
		uint32_t fill = hov ? theme_mix(C_CARD, C_ACCENT, 0.22) : C_CARD;

		chip(cr, bx, by, 182, 40, R_CTRL, fill, 2);
		draw_icon(cr, g_apps[i].icon, bx + 10, by + 7, 26, C_ACCENT);
		draw_text_mid(cr, g_apps[i].label, 13, WEIGHT_BOLD, C_FG, 1.0,
		              bx + 46, by, 40, ALIGN_LEFT, 120);
	}
}

/* ------------------------------------------------------------------ */
/* launching                                                           */
static void
launch_argv(char *const argv[])
{
	pid_t pid = fork();

	if (pid == 0) {
		/* Double fork so the app is reparented to init and the hub never
		 * has to reap it.  Only async-signal-safe calls before exec. */
		pid_t grand;

		setsid();
		grand = fork();
		if (grand == 0) {
			execvp(argv[0], argv);
			_exit(127);
		}
		_exit(0);
	}
	if (pid > 0) {
		int st;

		while (waitpid(pid, &st, 0) < 0 && errno == EINTR)
			;
	}
}

static const char *
prog_path(const char *name, char *buf, size_t n)
{
	char *p = g_find_program_in_path(name);

	if (!p)
		return NULL;
	snprintf(buf, n, "%s", p);
	g_free(p);
	return buf;
}

static bool
jt_program(const char *path)
{
	const char *base = strrchr(path, '/');

	base = base ? base + 1 : path;
	return !strncmp(base, "jt", 2);
}

/* Resolve an XDG default app.  Returns its executable and whether it is one
 * of the accent-aware jt tools. */
static bool
xdg_default_exe(const char *type_or_scheme, char *out, size_t n, bool *jt)
{
	GAppInfo *ai = !strcmp(type_or_scheme, "https")
	    ? g_app_info_get_default_for_uri_scheme("https")
	    : g_app_info_get_default_for_type(type_or_scheme, FALSE);
	const char *exe;

	if (!ai)
		return false;
	exe = g_app_info_get_executable(ai);
	snprintf(out, n, "%s", exe ? exe : "");
	g_object_unref(ai);
	if (!out[0])
		return false;
	*jt = jt_program(out);
	return true;
}

static uint64_t
now_ms(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (uint64_t)ts.tv_sec * 1000 + (uint64_t)ts.tv_nsec / 1000000;
}

/* Send one line to a companion app's control socket.  A missing socket just
 * means the app is not running. */
static bool
app_socket_send(const char *app, const char *msg)
{
	struct sockaddr_un addr = { .sun_family = AF_UNIX };
	const char *rt = getenv("XDG_RUNTIME_DIR");
	char path[256];
	size_t len = strlen(msg), off = 0;
	int fd;

	if (rt && rt[0])
		snprintf(path, sizeof path, "%s/%s-ctl.sock", rt, app);
	else
		snprintf(path, sizeof path, "/tmp/%s-ctl-%u.sock", app,
		         (unsigned)getuid());
	if (strlen(path) >= sizeof addr.sun_path)
		return false;
	memcpy(addr.sun_path, path, strlen(path) + 1);

	fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	if (fd < 0)
		return false;
	if (connect(fd, (struct sockaddr *)&addr, sizeof addr) < 0) {
		close(fd);
		return false;
	}
	while (off < len) {
		ssize_t n = write(fd, msg + off, len - off);

		if (n < 0) {
			if (errno == EINTR)
				continue;
			break;
		}
		if (n == 0)
			break;
		off += (size_t)n;
	}
	close(fd);
	return off == len;
}

/* Resolve jtsettings, preferring the working copy like the Settings button. */
static const char *
settings_prog(const char *home, char *buf, size_t n)
{
	snprintf(buf, n, "%s/jtupdate/repos/jtsettings/jtsettings", home);
	if (access(buf, X_OK) == 0)
		return buf;
	return prog_path("jtsettings", buf, n);
}

/* Launch the app behind a pill, or raise it if it is already open.
 * Returns true when something was actually done, so the caller can close
 * the hub out of the way. */
static bool
launch_app(int index)
{
	char accent[16];
	char buf[512], home[512];
	char *argv[6];
	const char *home_env = getenv("HOME");
	const char *prog;
	bool jt = false;
	int n;
	static uint64_t last_settings_ms, last_display_ms, last_packages_ms;

	snprintf(accent, sizeof accent, "#%06X", accent_rgb & 0xFFFFFF);
	snprintf(home, sizeof home, "%s", home_env && *home_env ? home_env : "/");

	switch (index) {
	case 0: /* Browser */
		if (xdg_default_exe("https", buf, sizeof buf, &jt) && jt) {
			argv[0] = buf; argv[1] = accent; argv[2] = NULL;
		} else {
			argv[0] = "xdg-open"; argv[1] = "https://"; argv[2] = NULL;
		}
		break;

	case 1: /* Terminal */
		if (prog_path("xdg-terminal-exec", buf, sizeof buf)) {
			argv[0] = buf; argv[1] = NULL;
		} else if (getenv("TERMINAL") && *getenv("TERMINAL")) {
			snprintf(buf, sizeof buf, "%s", getenv("TERMINAL"));
			argv[0] = buf;
			argv[1] = jt_program(buf) ? accent : NULL;
			argv[2] = NULL;
		} else if ((prog = prog_path("jterm", buf, sizeof buf))) {
			argv[0] = (char *)prog; argv[1] = accent; argv[2] = NULL;
		} else if ((prog = prog_path("foot", buf, sizeof buf)) ||
		           (prog = prog_path("kitty", buf, sizeof buf)) ||
		           (prog = prog_path("alacritty", buf, sizeof buf)) ||
		           (prog = prog_path("konsole", buf, sizeof buf)) ||
		           (prog = prog_path("xterm", buf, sizeof buf))) {
			argv[0] = (char *)prog; argv[1] = NULL;
		} else {
			return false;
		}
		break;

	case 2: /* File */
		if (xdg_default_exe("inode/directory", buf, sizeof buf, &jt) &&
		    jt) {
			argv[0] = buf; argv[1] = accent; argv[2] = NULL;
		} else {
			argv[0] = "xdg-open"; argv[1] = home; argv[2] = NULL;
		}
		break;

	case 3: /* Packages - focus the open window, else launch it */
		if (toplevel_focus("jarch"))
			return true;
		if (now_ms() - last_packages_ms <= 1500)
			return false;
		last_packages_ms = now_ms();
		snprintf(buf, sizeof buf, "%s/jarch/jarch", home);
		if (access(buf, X_OK) != 0 &&
		    !(prog = prog_path("jarch", buf, sizeof buf)))
			return false;
		n = 0;
		argv[n++] = buf;
		argv[n++] = accent;
		if (rainbow_mode)
			argv[n++] = "rainbow";
		argv[n] = NULL;
		break;

	case 4: /* Settings - focus the open window, else launch it */
		if (toplevel_focus("jtsettings"))
			return true;
		if (now_ms() - last_settings_ms <= 1500)
			return false;
		last_settings_ms = now_ms();
		if (!(prog = settings_prog(home, buf, sizeof buf)))
			return false;
		n = 0;
		argv[n++] = (char *)prog;
		argv[n++] = accent;
		if (rainbow_mode)
			argv[n++] = "rainbow";
		argv[n] = NULL;
		break;

	case 5: /* Display - jtsettings' display page */
		if (toplevel_focus("jtsettings")) {
			app_socket_send("jtsettings", "page displays\n");
			return true;
		}
		if (now_ms() - last_display_ms <= 1500)
			return false;
		last_display_ms = now_ms();
		if (!(prog = settings_prog(home, buf, sizeof buf)))
			return false;
		n = 0;
		argv[n++] = (char *)prog;
		argv[n++] = accent;
		if (rainbow_mode)
			argv[n++] = "rainbow";
		argv[n++] = "--page";
		argv[n++] = "displays";
		argv[n] = NULL;
		break;

	default:
		return false;
	}
	launch_argv(argv);
	return true;
}

static bool
launch_url(const char *url)
{
	char *argv[4];

	argv[0] = "xdg-open";
	argv[1] = (char *)url;
	argv[2] = NULL;
	launch_argv(argv);
	return true;
}

/* The bar owns the system-wide rainbow state: ask it, exactly like
 * jtsettings does, and let its broadcast come back over our socket. */
static void
launch_rainbow_toggle(void)
{
	char buf[512], *argv[4];
	const char *prog = prog_path("jtlabctl", buf, sizeof buf);

	if (!prog)
		return;
	argv[0] = (char *)prog;
	argv[1] = "rainbow";
	argv[2] = "toggle";
	argv[3] = NULL;
	launch_argv(argv);
}

/* Start a screenshot.  Returns true when a tool was launched, so the
 * caller can close the hub out of its way. */
static bool
launch_screenshot(void)
{
	const char *home = getenv("HOME");
	char buf[512], dir[512], path[640], stamp[32], *argv[4];
	struct timespec ts;
	struct tm tm;
	const char *prog;

	/* JTLab owns the interactive region selector: ask it over its
	 * control socket instead of grabbing the screen ourselves. */
	if ((prog = prog_path("jtlabctl", buf, sizeof buf))) {
		argv[0] = (char *)prog;
		argv[1] = "screenshot";
		argv[2] = NULL;
		launch_argv(argv);
		return true;
	}

	/* No bar to ask: fall back to a plain full-output grab. */
	if (!home || !*home)
		return false;
	clock_gettime(CLOCK_REALTIME, &ts);
	localtime_r(&ts.tv_sec, &tm);
	strftime(stamp, sizeof stamp, "%Y-%m-%d-%H%M%S", &tm);
	snprintf(dir, sizeof dir, "%s/Pictures", home);
	g_mkdir_with_parents(dir, 0755);
	snprintf(path, sizeof path, "%s/Screenshot-%s.png", dir, stamp);
	argv[0] = "grim";
	argv[1] = path;
	argv[2] = NULL;
	launch_argv(argv);
	return true;
}

/* ------------------------------------------------------------------ */
/* item geometry and dispatch                                          */
static void
overview_item_rect(int id, int *x, int *y, int *w, int *h)
{
	*x = *y = *w = *h = 0;
	if (id >= OV_ITEM_PROFILE_THEME && id <= OV_ITEM_PROFILE_LOCK) {
		*x = 24 + (id - OV_ITEM_PROFILE_THEME) * 56;
		*y = 120;
		*w = 46;
		*h = 32;
	} else if (id >= OV_ITEM_APP0 && id <= OV_ITEM_APP5) {
		/* One pixel of slack: the hover lift shifts the face up-left, and
		 * the hit rect must keep covering it or the edge would flicker. */
		*x = (int)APP_PILL_X - 1;
		*y = (int)(APP_PILL_Y + (id - OV_ITEM_APP0) * APP_PILL_PITCH) - 1;
		*w = (int)APP_PILL_W + 2;
		*h = (int)APP_PILL_H + 2;
	} else if (id == OV_ITEM_MEDIA_PREV) {
		*x = (int)RIGHT_X + 190; *y = 182 + 114; *w = 32; *h = 32;
	} else if (id == OV_ITEM_MEDIA_PLAY) {
		*x = (int)RIGHT_X + 230; *y = 182 + 112; *w = 36; *h = 36;
	} else if (id == OV_ITEM_MEDIA_NEXT) {
		*x = (int)RIGHT_X + 274; *y = 182 + 114; *w = 32; *h = 32;
	} else if (id >= OV_ITEM_LINK0 && id <= OV_ITEM_LINK5) {
		*x = (int)RIGHT_X + 20 + (id - OV_ITEM_LINK0) * 58;
		*y = 364 + 32;
		*w = 48;
		*h = 48;
	}
}

/* Scale of the cards; shrunk to fit when the surface is too small. */
static double g_scale = 1.0;

void
overview_set_scale(double scale)
{
	g_scale = scale > 0 ? scale : 1.0;
}

static double
overview_scale(int surface_w, int surface_h)
{
	double fit_w = (double)surface_w / OVERVIEW_W;
	double fit_h = (double)surface_h / OVERVIEW_H;
	double fit = fit_w < fit_h ? fit_w : fit_h;

	/* The surface is in logical units, so on a scaled display it is
	 * smaller and the scene must shrink with it: that keeps the cards
	 * the same physical size whatever the display scale is. */
	if (fit <= 0.0) {
		return g_scale;
	}
	return g_scale > fit ? fit : g_scale;
}

void
overview_origin(int surface_w, int surface_h, int *ox, int *oy)
{
	double scale = overview_scale(surface_w, surface_h);

	*ox = (int)((surface_w - OVERVIEW_W * scale) / 2);
	*oy = (int)((surface_h - OVERVIEW_H * scale) / 2);
	if (*ox < 0)
		*ox = 0;
	if (*oy < 0)
		*oy = 0;
}

int
overview_item_hit(double x, double y, int surface_w, int surface_h)
{
	int ox, oy;

	overview_origin(surface_w, surface_h, &ox, &oy);
	double scale = overview_scale(surface_w, surface_h);
	x = (x - ox) / scale;
	y = (y - oy) / scale;
	for (int id = 0; id < OV_ITEM_COUNT; id++) {
		int rx, ry, rw, rh;

		overview_item_rect(id, &rx, &ry, &rw, &rh);
		if (rw > 0 && x >= rx && x < rx + rw &&
		    y >= ry && y < ry + rh)
			return id;
	}
	return -1;
}

bool
overview_contains(double x, double y, int surface_w, int surface_h)
{
	int ox, oy;

	overview_origin(surface_w, surface_h, &ox, &oy);
	double scale = overview_scale(surface_w, surface_h);
	return x >= ox && x < ox + OVERVIEW_W * scale &&
	       y >= oy && y < oy + OVERVIEW_H * scale;
}

void
overview_item_hover(int id)
{
	g_hover_item = id;
}

void
overview_item_click(int id)
{
	if (id >= OV_ITEM_APP0 && id <= OV_ITEM_APP5) {
		/* The hub has done its job once the app is up (or raised), so
		 * get out of its way. */
		if (launch_app(id - OV_ITEM_APP0))
			theme_request_quit();
	} else if (id >= OV_ITEM_LINK0 && id <= OV_ITEM_LINK5) {
		if (launch_url(g_links[id - OV_ITEM_LINK0].url))
			theme_request_quit();
	} else if (id == OV_ITEM_MEDIA_PREV) {
		data_media_action(MEDIA_PREV);
	} else if (id == OV_ITEM_MEDIA_PLAY) {
		data_media_action(MEDIA_PLAYPAUSE);
	} else if (id == OV_ITEM_MEDIA_NEXT) {
		data_media_action(MEDIA_NEXT);
	} else if (id == OV_ITEM_PROFILE_THEME) {
		launch_rainbow_toggle();
	} else if (id == OV_ITEM_PROFILE_SHOT) {
		/* Close the hub so it is not in the captured frame or in the
		 * way of the region selector. */
		if (launch_screenshot())
			theme_request_quit();
	} else if (id == OV_ITEM_PROFILE_LOCK) {
		char accent[16], buf[512], *argv[4];
		const char *prog;
		static uint64_t last_lock_ms;

		if (now_ms() - last_lock_ms <= 1500)
			return;
		last_lock_ms = now_ms();
		snprintf(accent, sizeof accent, "#%06X",
		         accent_rgb & 0xFFFFFF);
		if ((prog = prog_path("jtgreeter", buf, sizeof buf))) {
			argv[0] = (char *)prog;
			argv[1] = "--lock";
			argv[2] = accent;
			argv[3] = NULL;
		} else {
			argv[0] = "loginctl";
			argv[1] = "lock-session";
			argv[2] = NULL;
		}
		launch_argv(argv);
	}
}

/* ------------------------------------------------------------------ */
/* row 1                                                               */
static void
draw_clock(cairo_t *cr, HubState *s, double x, double y)
{
	char hh[8], mm[8];
	double colon_w, total, rx;
	double box_y = y + 10;

	snprintf(hh, sizeof hh, "%02d", s->hour);
	snprintf(mm, sizeof mm, "%02d", s->minute);
	colon_w = draw_mono_width(cr, ":", 22, WEIGHT_BOLD);
	total = 56 + 6 + colon_w + 6 + 56 + 6 + 4 + 6 + 102;
	rx = x + (286 - total) / 2.0;

	draw_card(cr, x, y, 286, 68, R_CARD);

	/* hour */
	draw_fill_round_rect(cr, rx, box_y, 56, 48, R_CTRL, C_ACCENT, 1.0);
	border(cr, rx, box_y, 56, 48, R_CTRL, C_BORDER, 0.9, 2.0);
	draw_mono_mid(cr, hh, 24, WEIGHT_BOLD, C_ON_ACCENT, 1.0,
	              rx + 28, box_y, 48, ALIGN_CENTER, 0);
	rx += 56 + 6;

	/* colon */
	draw_mono_mid(cr, ":", 22, WEIGHT_BOLD, C_FG, 1.0,
	              rx, box_y, 48, ALIGN_LEFT, 0);
	rx += colon_w + 6;

	/* minute */
	draw_fill_round_rect(cr, rx, box_y, 56, 48, R_CTRL, C_ACCENT, 1.0);
	border(cr, rx, box_y, 56, 48, R_CTRL, C_BORDER, 0.9, 2.0);
	draw_mono_mid(cr, mm, 24, WEIGHT_BOLD, C_ON_ACCENT, 1.0,
	              rx + 28, box_y, 48, ALIGN_CENTER, 0);
	rx += 56 + 6 + 4 + 6;

	/* date stack */
	draw_fill_round_rect(cr, rx, box_y, 102, 18, R_CTRL, C_ACCENT_HI, 1.0);
	border(cr, rx, box_y, 102, 18, R_CTRL, C_BORDER, 0.9, 2.0);
	draw_fill_round_rect(cr, rx, box_y + 16, 102, 32, R_CTRL, C_CARD, 1.0);
	border(cr, rx, box_y + 16, 102, 32, R_CTRL, C_BORDER, 0.9, 2.0);
	draw_text_mid(cr, s->weekday, 9, WEIGHT_BOLD, ink_for(C_ACCENT_HI), 1.0,
	              rx + 51, box_y, 18, ALIGN_CENTER, 98);
	draw_mono_mid(cr, s->date_short, 14, WEIGHT_BOLD, C_FG, 1.0,
	              rx + 51, box_y + 16, 32, ALIGN_CENTER, 98);
}

static void
draw_weather(cairo_t *cr, HubState *s, double x, double y)
{
	char temp[32], hi[32], lo[32], right[64];
	double cy;

	draw_card(cr, x, y, 286, 96, R_CARD);

	draw_fill_round_rect(cr, x + 12, y + 12, 44, 44, R_CTRL,
	                     C_ACCENT_LO, 1.0);
	border(cr, x + 12, y + 12, 44, 44, R_CTRL, C_BORDER, 0.9, 1.5);
	draw_icon(cr, wx_icon(s->wicon), x + 20, y + 20, 28, C_FG);

	if (s->wvalid)
		snprintf(temp, sizeof temp, "%d°%s", s->wtemp,
		         s->wunits[0] ? s->wunits : "C");
	else
		snprintf(temp, sizeof temp, "--°%s",
		         s->wunits[0] ? s->wunits : "C");
	draw_mono(cr, temp, 22, WEIGHT_BOLD, C_FG, 1.0,
	          x + 66, y + 12, ALIGN_LEFT, 0);
	draw_text(cr, s->wcond, 11, WEIGHT_SEMIBOLD, C_DIM, 1.0,
	          x + 66, y + 39, ALIGN_LEFT, 132);

	if (s->wvalid) {
		snprintf(hi, sizeof hi, "HIGH %d°", s->whigh);
		snprintf(lo, sizeof lo, "LOW %d°", s->wlow);
	} else {
		snprintf(hi, sizeof hi, "HIGH --°");
		snprintf(lo, sizeof lo, "LOW --°");
	}
	draw_mono(cr, hi, 10, WEIGHT_BOLD, C_FG, 1.0,
	          x + 274, y + 16, ALIGN_RIGHT, 0);
	draw_mono(cr, lo, 10, WEIGHT_BOLD, C_DIM, 1.0,
	          x + 274, y + 32, ALIGN_RIGHT, 0);

	/* location strip */
	draw_fill_round_rect(cr, x + 12, y + 64, 262, 22, 6, C_BG, 1.0);
	border(cr, x + 12, y + 64, 262, 22, 6, C_BORDER, 0.55, 1.0);
	cy = y + 75;
	draw_icon(cr, ICON_PIN, x + 20, cy - 6, 12, C_DIM);
	draw_text_mid(cr, s->wcity, 10, WEIGHT_SEMIBOLD, C_FG, 1.0,
	              x + 38, y + 64, 22, ALIGN_LEFT, 118);
	snprintf(right, sizeof right, "%d%% · %d km/h", s->whum, s->wwind);
	draw_mono_mid(cr, right, 10, WEIGHT_MEDIUM, C_DIM, 1.0,
	              x + 266, y + 64, 22, ALIGN_RIGHT, 120);
}

static void
draw_sliders(cairo_t *cr, HubState *s, double x, double y)
{
	struct {
		const char *value;
		Icon icon;
		int pct;
		uint32_t fill;
	} slots[2];
	double title_y;

	slots[0].value = s->muted ? "MUTE" : NULL;
	{
		static char volbuf[16];

		snprintf(volbuf, sizeof volbuf, "%d%%", s->vol);
		slots[0].value = s->muted ? "MUTE" : volbuf;
	}
	slots[0].icon = s->muted ? ICON_MUTE : ICON_VOL;
	slots[0].pct = s->muted ? 0 : s->vol;
	slots[0].fill = C_ACCENT_LO;

	slots[1].value = NULL;
	{
		static char bbuf[16];

		snprintf(bbuf, sizeof bbuf, "%d%%", s->bright);
		slots[1].value = s->bright_avail ? bbuf : "N/A";
	}
	slots[1].icon = ICON_SUN;
	slots[1].pct = s->bright_avail ? s->bright : 0;
	slots[1].fill = C_ACCENT;

	draw_card(cr, x, y, 82, 172, R_CARD);
	for (int i = 0; i < 2; i++) {
		double px = x + 8, py = y + 6 + i * 84;
		int pct = slots[i].pct;

		if (pct < 0) pct = 0;
		if (pct > 100) pct = 100;

		draw_fill_round_rect(cr, px, py, 66, 76, R_CARD, C_BG, 1.0);
		cairo_save(cr);
		draw_round_rect(cr, px + 1, py + 1, 64, 74, R_CARD - 1);
		cairo_clip(cr);
		if (pct > 0) {
			double fh = 72.0 * pct / 100.0;

			if (fh < 10)
				fh = 10;
			draw_fill_round_rect(cr, px + 2, py + 2 + (72 - fh),
			                     62, fh, 8, slots[i].fill, 1.0);
		}
		cairo_restore(cr);
		border(cr, px, py, 66, 76, R_CARD, C_BORDER, 0.9, 2.0);

		draw_icon(cr, slots[i].icon, px + 24, py + 12, 18, C_FG);
		title_y = py + 50;
		draw_mono(cr, slots[i].value, 11, WEIGHT_BOLD, C_FG, 1.0,
		          px + 33, title_y, ALIGN_CENTER, 0);
	}
}

/* ------------------------------------------------------------------ */
/* row 2                                                               */
static void
draw_media(cairo_t *cr, HubState *s, double x, double y)
{
	char pos[16], len[16];
	double progress = s->mlen_us > 0 ? s->mpos_us / s->mlen_us : 0;
	double dots_w = 14 * 8 + 13 * 3;
	double dots_x = x + 136 + 40 + (140 - dots_w) / 2.0;

	if (s->playing)
		card_tint(cr, x, y, 378, 172, R_CARD, C_ACCENT, 0.10);
	else
		draw_card(cr, x, y, 378, 172, R_CARD);

	/* album art */
	draw_fill_round_rect(cr, x + 14, y + 32, 108, 108, R_CARD,
	                     C_ACCENT_LO, 1.0);
	if (s->marturl[0])
		draw_image_rounded(cr, s->marturl, x + 16, y + 34, 104, 104,
		                   R_CARD - 2);
	else
		draw_icon(cr, s->has_track ? ICON_MEDIA_NOTE : ICON_MEDIA_DISC,
		          x + 46, y + 64, 44, C_FG);
	border(cr, x + 14, y + 32, 108, 108, R_CARD, C_BORDER, 0.9, 2.0);

	draw_text(cr, s->mtitle, 15, WEIGHT_BOLD, C_FG, 1.0,
	          x + 136, y + 30, ALIGN_LEFT, 228);
	draw_text(cr, s->martist, 11, WEIGHT_MEDIUM, C_DIM, 1.0,
	          x + 136, y + 52, ALIGN_LEFT, 228);

	/* seek row */
	fmt_micros(s->mpos_us, pos, sizeof pos);
	fmt_micros(s->mlen_us, len, sizeof len);
	draw_mono_mid(cr, pos, 10, WEIGHT_MEDIUM, C_DIM, 1.0,
	              x + 136, y + 78, 16, ALIGN_LEFT, 36);
	for (int i = 0; i < 14; i++) {
		int filled = s->has_track && ((i + 0.5) / 14.0) <= progress;

		draw_fill_round_rect(cr, dots_x + i * 11, y + 83, 8, 6, 3,
		                     filled ? C_ACCENT_HI : C_TRACK, 1.0);
	}
	draw_mono_mid(cr, len, 10, WEIGHT_MEDIUM, C_DIM, 1.0,
	              x + 364, y + 78, 16, ALIGN_RIGHT, 36);

	/* transport */
	chip(cr, x + 190, y + 114, 30, 30, R_CARD,
	     item_hovered(OV_ITEM_MEDIA_PREV)
	         ? theme_mix(C_CARD, C_ACCENT, 0.20) : C_CARD, 2);
	draw_icon(cr, ICON_PREV, x + 197, y + 121, 16, C_FG);

	chip(cr, x + 230, y + 112, 34, 34, R_CARD,
	     item_hovered(OV_ITEM_MEDIA_PLAY) ? C_ACCENT_HI : C_ACCENT, 2);
	draw_icon(cr, s->playing ? ICON_PAUSE : ICON_PLAY,
	          x + 238, y + 120, 18, C_ON_ACCENT);

	chip(cr, x + 274, y + 114, 30, 30, R_CARD,
	     item_hovered(OV_ITEM_MEDIA_NEXT)
	         ? theme_mix(C_CARD, C_ACCENT, 0.20) : C_CARD, 2);
	draw_icon(cr, ICON_NEXT, x + 281, y + 121, 16, C_FG);
}

static void
draw_meters(cairo_t *cr, HubState *s, double x, double y)
{
	struct {
		const char *label;
		int pct;
		uint32_t fill;
		int tint;
		Icon icon;
	} rows[3] = {
		{ "CPU", s->cpu,  C_ACCENT_HI, TINT_ACCENT_HI, ICON_CPU },
		{ "RAM", s->ram,  C_ACCENT,    TINT_ACCENT,    ICON_RAM },
		{ "DSK", s->disk, C_ACCENT_LO, TINT_ACCENT_LO, ICON_DISK },
	};

	draw_card(cr, x, y, 408, 172, R_CARD);
	draw_icon(cr, ICON_SPEC_HEADER, x + 14, y + 12, 14, C_ACCENT);
	draw_text_mid(cr, "System Usage", 12, WEIGHT_BOLD, C_FG, 1.0,
	              x + 34, y + 6, 26, ALIGN_LEFT, 200);
	draw_rule(cr, x + 14, y + 34, 380);

	for (int i = 0; i < 3; i++) {
		double ry = y + 42 + i * 42;
		int pct = rows[i].pct;
		int active;

		if (pct < 0) pct = 0;
		if (pct > 100) pct = 100;
		active = (int)lround(pct * 18 / 100.0);

		draw_fill_round_rect(cr, x + 14, ry, 380, 36, R_CTRL, C_BG, 1.0);
		border(cr, x + 14, ry, 380, 36, R_CTRL, C_BORDER, 0.9, 1.5);
		draw_fill_round_rect(cr, x + 22, ry + 6, 24, 24, 6,
		                     theme_tint(rows[i].tint), 1.0);
		border(cr, x + 22, ry + 6, 24, 24, 6, C_BORDER, 0.8, 1.0);
		draw_icon(cr, rows[i].icon, x + 27, ry + 11, 14,
		          ink_for(theme_tint(rows[i].tint)));
		draw_mono_mid(cr, rows[i].label, 10, WEIGHT_BOLD, C_DIM, 1.0,
		              x + 50, ry, 36, ALIGN_LEFT, 28);
		for (int j = 0; j < 18; j++)
			draw_fill_round_rect(cr, x + 100 + j * 11, ry + 11, 8, 14, 2,
			                     j < active ? rows[i].fill : C_TRACK,
			                     1.0);
		char pctbuf[8];

		snprintf(pctbuf, sizeof pctbuf, "%d%%", pct);
		draw_mono_mid(cr, pctbuf, 11, WEIGHT_BOLD, C_FG, 1.0,
		              x + 384, ry, 36, ALIGN_RIGHT, 0);
	}
}

/* ------------------------------------------------------------------ */
/* row 3                                                               */
static void
draw_links(cairo_t *cr, double x, double y)
{
	draw_card(cr, x, y, 378, 124, R_CARD);
	draw_text(cr, "LINKS", 10, WEIGHT_BOLD, C_DIM, 1.0,
	          x + 14, y + 12, ALIGN_LEFT, 0);

	for (int i = 0; i < 6; i++) {
		double bx = x + 20 + i * 58, by = y + 32;
		uint32_t fill = theme_tint(g_links[i].tint);

		if (item_hovered(OV_ITEM_LINK(i)))
			fill = theme_mix(fill, 0xFFFFFF, 0.28);
		chip(cr, bx, by, 46, 46, R_CTRL, fill, 2);
		draw_icon(cr, g_links[i].icon, bx + 13, by + 13, 20, ink_for(fill));
	}
	draw_mono(cr, "Click any shortcut to open in browser", 10,
	          WEIGHT_MEDIUM, C_DIM, 1.0, x + 14, y + 92, ALIGN_LEFT, 350);
}

static void
draw_weather_forecast(cairo_t *cr, HubState *s, double x, double y,
                      double w, double h)
{
	double pad = 14;
	double head_h = 82;
	double rows_y = y + head_h;
	double row_h = (h - head_h - pad) / HUB_WX_DAYS;

	draw_card(cr, x, y, w, h, R_CARD);

	draw_text(cr, s->wcity, 11, WEIGHT_SEMIBOLD, C_DIM, 1.0,
	          x + pad, y + 12, ALIGN_LEFT, w - pad * 2);

	if (s->wvalid) {
		char tbuf[16];
		double tw;

		snprintf(tbuf, sizeof tbuf, "%d°%s", s->wtemp, s->wunits);
		draw_mono(cr, tbuf, 30, WEIGHT_BOLD, C_FG, 1.0,
		          x + pad, y + 28, ALIGN_LEFT, 0);
		tw = draw_mono_width(cr, tbuf, 30, WEIGHT_BOLD);
		draw_text(cr, s->wcond, 13, WEIGHT_SEMIBOLD, C_DIM, 1.0,
		          x + pad + tw + 10, y + 44, ALIGN_LEFT,
		          w - pad * 2 - tw - 10);
	} else {
		draw_text(cr, "No weather data", 13, WEIGHT_SEMIBOLD, C_DIM, 1.0,
		          x + pad, y + 34, ALIGN_LEFT, w - pad * 2);
	}

	draw_rule(cr, x + pad, rows_y - 8, w - pad * 2);

	for (int i = 0; i < HUB_WX_DAYS; i++) {
		double ry = rows_y + i * row_h;
		HubWxDay *d;

		if (i >= s->wxndays)
			break;
		d = &s->wxday[i];
		draw_text_mid(cr, d->name, 12, WEIGHT_BOLD, C_FG, 0.9,
		              x + pad, ry, row_h, ALIGN_LEFT, 34);
		draw_icon(cr, wx_icon(d->cond), x + pad + 44,
		          ry + (row_h - 18) / 2.0, 18, C_ACCENT);
		{
			char span[48];

			snprintf(span, sizeof span, "%d° / %d°",
			         (int)lround(d->tmin), (int)lround(d->tmax));
			draw_mono_mid(cr, span, 12, WEIGHT_MEDIUM, C_FG, 0.8,
			              x + pad + 70, ry, row_h, ALIGN_LEFT, 140);
		}
		if (d->rain >= 0) {
			char rb[16];

			snprintf(rb, sizeof rb, "%d%%", d->rain);
			draw_mono_mid(cr, rb, 11, WEIGHT_MEDIUM, C_DIM, 1.0,
			              x + w - pad, ry, row_h, ALIGN_RIGHT, 0);
		}
	}
}

/* ------------------------------------------------------------------ */
void
overview_draw(cairo_t *cr, HubState *s, int surface_w, int surface_h)
{
	int ox, oy;
	double scale;

	overview_origin(surface_w, surface_h, &ox, &oy);
	scale = overview_scale(surface_w, surface_h);

	/* Dark, translucent popup backdrop over the whole output. */
	set_rgb(cr, C_BG, 0.62);
	cairo_paint(cr);

	cairo_save(cr);
	cairo_translate(cr, ox, oy);
	cairo_scale(cr, scale, scale);

	/* left rail */
	draw_profile(cr, s, 0, 0);
	draw_apps(cr, 0, 176);

	/* right canvas */
	draw_clock(cr, s, RIGHT_X, 0);
	draw_weather(cr, s, RIGHT_X, 76);
	draw_sliders(cr, s, RIGHT_X + 296, 0);

	draw_media(cr, s, RIGHT_X, 182);
	draw_meters(cr, s, RIGHT_X + 388, 0);

	draw_links(cr, RIGHT_X, 364);
	/* Takes over the space the System Specs card used to occupy: the
	 * right column is now meters (172) + forecast (306) = 488. */
	draw_weather_forecast(cr, s, RIGHT_X + 388, 182, 408, 306);

	cairo_restore(cr);
}
