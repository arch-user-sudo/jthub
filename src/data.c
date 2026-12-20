/* data.c - live data for the hub: clock, identity, usage meters, MPRIS now
 * playing, volume/brightness and the weather forecast shared by JTLab.
 *
 * Weather is not fetched here: JTLab owns the Open-Meteo requests and writes
 * $XDG_CACHE_HOME/jtlab/weather.json, which this file reads on startup and
 * whenever it changes.
 */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "data.h"
#include "theme.h"

#include <dirent.h>
#include <errno.h>
#include <gio/gio.h>
#include <json-glib/json-glib.h>
#include <math.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <time.h>
#include <unistd.h>

#define PATH_MAX_LEN 512

static unsigned long long
mono_ms(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (unsigned long long)ts.tv_sec * 1000 +
	       (unsigned long long)ts.tv_nsec / 1000000;
}

static void
trim(char *s)
{
	size_t n = strlen(s);

	while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' ||
	                s[n - 1] == '\r' || s[n - 1] == '\n'))
		s[--n] = '\0';
}

/* Run a command without a shell, capturing stdout and dropping stderr.
 * g_spawn uses posix_spawn where available, which is safe in a process
 * that also runs GLib worker threads (unlike popen/fork). */
static int
spawn_capture(const char *cmdline, char **out)
{
	char **argv = NULL;
	int argc = 0, ok;

	*out = NULL;
	if (!g_shell_parse_argv(cmdline, &argc, &argv, NULL))
		return 0;
	ok = g_spawn_sync(NULL, argv, NULL,
	                 G_SPAWN_SEARCH_PATH | G_SPAWN_STDERR_TO_DEV_NULL,
	                 NULL, NULL, out, NULL, NULL, NULL);
	g_strfreev(argv);
	return ok;
}

/* ------------------------------------------------------------------ */
/* clock                                                               */
static void
clock_update(HubState *s)
{
	struct tm tm;
	time_t t = time(NULL);

	localtime_r(&t, &tm);
	s->hour = tm.tm_hour;
	s->minute = tm.tm_min;
	strftime(s->weekday, sizeof s->weekday, "%A", &tm);
	strftime(s->date_short, sizeof s->date_short, "%b %e", &tm);
	for (char *p = s->weekday; *p; p++)
		if (*p >= 'a' && *p <= 'z')
			*p -= 32;
	for (char *p = s->date_short; *p; p++)
		if (*p >= 'a' && *p <= 'z')
			*p -= 32;
}

/* ------------------------------------------------------------------ */
/* identity (profile card)                                             */
static void
read_avatar(char *out, size_t n)
{
	const char *home = getenv("HOME");
	char path[PATH_MAX_LEN];
	FILE *f;

	out[0] = '\0';
	/* jtsettings stores the chosen profile photo here. */
	snprintf(path, sizeof path, "%s/.config/jt/profile.config", home);
	f = fopen(path, "r");
	if (f) {
		char line[512];

		while (fgets(line, sizeof line, f)) {
			trim(line);
			if (!strncmp(line, "profile_photo=", 14) &&
			    line[14] && access(line + 14, R_OK) == 0) {
				snprintf(out, n, "%s", line + 14);
				fclose(f);
				return;
			}
		}
		fclose(f);
	}
	const char *cands[] = { ".face.icon", ".face" };
	for (size_t i = 0; i < 2; i++) {
		snprintf(path, sizeof path, "%s/%s", home, cands[i]);
		if (access(path, R_OK) == 0) {
			snprintf(out, n, "%s", path);
			return;
		}
	}
}

static void
identity_update(HubState *s)
{
	static int loaded;
	static char user[64], full[96], host[64], avatar[PATH_MAX_LEN];

	if (!loaded) {
		loaded = 1;
		struct passwd *pw = getpwuid(getuid());

		if (pw) {
			snprintf(user, sizeof user, "%s", pw->pw_name);
			char *comma = strchr(pw->pw_gecos, ',');
			if (comma)
				*comma = '\0';
			if (pw->pw_gecos[0])
				snprintf(full, sizeof full, "%s", pw->pw_gecos);
			else
				snprintf(full, sizeof full, "%s", pw->pw_name);
		} else {
			snprintf(user, sizeof user, "user");
			snprintf(full, sizeof full, "User");
		}
		if (gethostname(host, sizeof host) != 0)
			snprintf(host, sizeof host, "localhost");
		host[sizeof host - 1] = '\0';
		char *dot = strchr(host, '.');
		if (dot)
			*dot = '\0';
		read_avatar(avatar, sizeof avatar);
	}

	snprintf(s->user, sizeof s->user, "%s", user);
	snprintf(s->full_name, sizeof s->full_name, "%s", full);
	snprintf(s->host, sizeof s->host, "%s", host);
	snprintf(s->avatar, sizeof s->avatar, "%s", avatar);
}

/* ------------------------------------------------------------------ */
/* usage meters                                                        */
static long double cpu_prev[7];
static int cpu_has_prev;

static void
meters_update(HubState *s)
{
	FILE *f = fopen("/proc/stat", "r");
	long double cur[7];
	int pct = s->cpu;

	if (f) {
		int n = fscanf(f, "%*s %Lf %Lf %Lf %Lf %Lf %Lf %Lf",
		               &cur[0], &cur[1], &cur[2], &cur[3],
		               &cur[4], &cur[5], &cur[6]);
		fclose(f);
		if (n == 7) {
			if (cpu_has_prev) {
				long double total = 0, busy = 0;

				for (int i = 0; i < 7; i++) {
					long double d = cur[i] - cpu_prev[i];

					total += d;
					if (i == 0 || i == 1 || i == 2 || i == 5 || i == 6)
						busy += d;
				}
				if (total > 0) {
					pct = (int)(100.0 * busy / total);
					if (pct < 0) pct = 0;
					if (pct > 100) pct = 100;
				}
			}
			memcpy(cpu_prev, cur, sizeof cur);
			cpu_has_prev = 1;
		}
	}
	s->cpu = pct;

	f = fopen("/proc/meminfo", "r");
	if (f) {
		char line[256];
		long long total = 0, avail = 0;

		while (fgets(line, sizeof line, f)) {
			if (!strncmp(line, "MemTotal:", 9))
				total = strtoll(line + 9, NULL, 10);
			else if (!strncmp(line, "MemAvailable:", 13))
				avail = strtoll(line + 13, NULL, 10);
		}
		fclose(f);
		if (total > 0)
			s->ram = (int)(100.0 * (total - avail) / total + 0.5);
	}

	struct statvfs st;
	if (statvfs("/", &st) == 0) {
		unsigned long long used =
		    (unsigned long long)(st.f_blocks - st.f_bfree) * st.f_frsize;
		unsigned long long avail =
		    (unsigned long long)st.f_bavail * st.f_frsize;

		if (used + avail > 0)
			s->disk = (int)(100.0 * used / (used + avail) + 0.5);
	}
	if (s->ram < 0) s->ram = 0;
	if (s->ram > 100) s->ram = 100;
	if (s->disk < 0) s->disk = 0;
	if (s->disk > 100) s->disk = 100;
}

/* ------------------------------------------------------------------ */
/* now playing (MPRIS over the session bus)                             */
static GDBusConnection *mpris_bus;
static int mpris_ok;
static char mpris_player[256];
static char mp_status[32];
static char mp_title[256], mp_artist[256], mp_album[256], mp_art[512];
static long long mp_pos_us, mp_len_us;
static double mp_rate = 1.0;
static unsigned long long mp_pos_stamp;

static GVariant *
bus_call(const char *name, const char *path, const char *iface,
         const char *method, GVariant *args, const GVariantType *reply,
         int timeout_ms)
{
	if (!mpris_bus)
		return NULL;
	return g_dbus_connection_call_sync(mpris_bus, name, path, iface, method,
	    args, reply, G_DBUS_CALL_FLAGS_NONE, timeout_ms, NULL, NULL);
}

static void
metadata_parse(GVariant *dict)
{
	GVariantIter it;
	const char *key;
	GVariant *val;

	mp_title[0] = mp_artist[0] = mp_album[0] = mp_art[0] = '\0';
	mp_len_us = 0;
	g_variant_iter_init(&it, dict);
	while (g_variant_iter_next(&it, "{&sv}", &key, &val)) {
		if (!strcmp(key, "xesam:title") &&
		    g_variant_is_of_type(val, G_VARIANT_TYPE_STRING)) {
			snprintf(mp_title, sizeof mp_title, "%s",
			         g_variant_get_string(val, NULL));
		} else if (!strcmp(key, "xesam:artist")) {
			if (g_variant_is_of_type(val, G_VARIANT_TYPE_STRING_ARRAY)) {
				GVariantIter ai;
				const char *ar;
				size_t off = 0;

				g_variant_iter_init(&ai, val);
				while (g_variant_iter_next(&ai, "&s", &ar)) {
					int n = snprintf(mp_artist + off,
					                 sizeof mp_artist - off,
					                 "%s%s", off ? ", " : "", ar);
					if (n < 0)
						break;
					off += (size_t)n;
					if (off >= sizeof mp_artist)
						break;
				}
			} else if (g_variant_is_of_type(val, G_VARIANT_TYPE_STRING)) {
				snprintf(mp_artist, sizeof mp_artist, "%s",
				         g_variant_get_string(val, NULL));
			}
		} else if (!strcmp(key, "xesam:album") &&
		           g_variant_is_of_type(val, G_VARIANT_TYPE_STRING)) {
			snprintf(mp_album, sizeof mp_album, "%s",
			         g_variant_get_string(val, NULL));
		} else if (!strcmp(key, "mpris:length") &&
		           g_variant_is_of_type(val, G_VARIANT_TYPE_INT64)) {
			mp_len_us = g_variant_get_int64(val);
		} else if (!strcmp(key, "mpris:artUrl") &&
		           g_variant_is_of_type(val, G_VARIANT_TYPE_STRING)) {
			snprintf(mp_art, sizeof mp_art, "%s",
			         g_variant_get_string(val, NULL));
		}
		g_variant_unref(val);
	}
}

/* Fetch the Player interface properties of one player.  Returns a score
 * used to pick the most interesting player. */
static int
mpris_probe(const char *name, int refresh)
{
	GVariant *r;
	int score = 0;

	r = bus_call(name, "/org/mpris/MediaPlayer2",
	    "org.freedesktop.DBus.Properties", "Get",
	    g_variant_new("(ss)", "org.mpris.MediaPlayer2.Player",
	                  "PlaybackStatus"),
	    G_VARIANT_TYPE("(v)"), 200);
	if (!r)
		return -1;
	GVariant *v;
	g_variant_get(r, "(v)", &v);
	snprintf(mp_status, sizeof mp_status, "%s", g_variant_get_string(v, NULL));
	g_variant_unref(v);
	g_variant_unref(r);

	if (!strcmp(mp_status, "Playing"))
		score += 2;

	r = bus_call(name, "/org/mpris/MediaPlayer2",
	    "org.freedesktop.DBus.Properties", "Get",
	    g_variant_new("(ss)", "org.mpris.MediaPlayer2.Player", "Metadata"),
	    G_VARIANT_TYPE("(v)"), 200);
	if (r) {
		g_variant_get(r, "(v)", &v);
		if (g_variant_is_of_type(v, G_VARIANT_TYPE("a{sv}")))
			metadata_parse(v);
		g_variant_unref(v);
		g_variant_unref(r);
	}
	if (mp_title[0])
		score += 1;

	if (refresh) {
		r = bus_call(name, "/org/mpris/MediaPlayer2",
		    "org.freedesktop.DBus.Properties", "Get",
		    g_variant_new("(ss)", "org.mpris.MediaPlayer2.Player",
		                  "Position"),
		    G_VARIANT_TYPE("(v)"), 200);
		if (r) {
			g_variant_get(r, "(v)", &v);
			if (g_variant_is_of_type(v, G_VARIANT_TYPE_INT64))
				mp_pos_us = g_variant_get_int64(v);
			g_variant_unref(v);
			g_variant_unref(r);
		}
		r = bus_call(name, "/org/mpris/MediaPlayer2",
		    "org.freedesktop.DBus.Properties", "Get",
		    g_variant_new("(ss)", "org.mpris.MediaPlayer2.Player",
		                  "Rate"),
		    G_VARIANT_TYPE("(v)"), 200);
		if (r) {
			g_variant_get(r, "(v)", &v);
			if (g_variant_is_of_type(v, G_VARIANT_TYPE_DOUBLE))
				mp_rate = g_variant_get_double(v);
			g_variant_unref(v);
			g_variant_unref(r);
		}
		mp_pos_stamp = mono_ms();
	}
	return score;
}

static void
mpris_update(HubState *s, unsigned long long now)
{
	static unsigned long long last;
	char best[256] = "";
	int best_score = -1;

	if (now - last < 1000)
		goto display;
	last = now;

	if (!mpris_ok) {
		mpris_ok = 1;
		mpris_bus = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, NULL);
		if (!mpris_bus)
			mpris_ok = -1;
	}
	if (mpris_ok < 0) {
		/* retry every 30 s in case the bus appears later */
		static unsigned long long last_retry;

		if (now - last_retry < 30000)
			goto display;
		last_retry = now;
		mpris_bus = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, NULL);
		if (!mpris_bus)
			goto display;
		mpris_ok = 1;
	}

	GVariant *r = bus_call("org.freedesktop.DBus", "/org/freedesktop/DBus",
	    "org.freedesktop.DBus", "ListNames", NULL,
	    G_VARIANT_TYPE("(as)"), 200);
	if (r) {
		gchar **names;
		g_variant_get(r, "(^as)", &names);
		for (int i = 0; names && names[i]; i++) {
			if (strncmp(names[i], "org.mpris.MediaPlayer2.", 22))
				continue;
			int score = mpris_probe(names[i], 0);
			if (score > best_score) {
				best_score = score;
				snprintf(best, sizeof best, "%s", names[i]);
			}
		}
		g_strfreev(names);
		g_variant_unref(r);
	}

	if (best[0]) {
		snprintf(mpris_player, sizeof mpris_player, "%s", best);
		mpris_probe(mpris_player, 1);
	} else {
		mpris_player[0] = '\0';
		mp_title[0] = mp_artist[0] = mp_album[0] = mp_art[0] = '\0';
		mp_status[0] = '\0';
		mp_pos_us = mp_len_us = 0;
	}

display:
	s->has_player = mpris_player[0] != '\0';
	s->playing = !strcmp(mp_status, "Playing");
	s->has_track = mp_title[0] != '\0';
	snprintf(s->mtitle, sizeof s->mtitle, "%s",
	         s->has_track ? mp_title : "Nothing Playing");
	if (s->has_track) {
		if (mp_artist[0] && mp_album[0])
			snprintf(s->martist, sizeof s->martist, "%s · %s",
			         mp_artist, mp_album);
		else if (mp_artist[0])
			snprintf(s->martist, sizeof s->martist, "%s", mp_artist);
		else if (mp_album[0])
			snprintf(s->martist, sizeof s->martist, "%s", mp_album);
		else
			snprintf(s->martist, sizeof s->martist, "Active Media");
	} else {
		snprintf(s->martist, sizeof s->martist,
		         "Open Spotify, Chrome, or a media player");
	}
	snprintf(s->malbum, sizeof s->malbum, "%s", mp_album);
	snprintf(s->marturl, sizeof s->marturl, "%s", mp_art);
	s->mlen_us = (double)mp_len_us;
	s->mrate = mp_rate;
	s->mpos_ms = mp_pos_stamp;
	double pos = (double)mp_pos_us;
	if (s->playing)
		pos += (double)(now - mp_pos_stamp) * 1000.0 * mp_rate;
	if (pos < 0)
		pos = 0;
	if (s->mlen_us > 0 && pos > s->mlen_us)
		pos = s->mlen_us;
	s->mpos_us = pos;
}

/* Transport control from the hub's media buttons. */
void
data_media_action(int action)
{
	const char *method = action == MEDIA_PREV ? "Previous"
	    : action == MEDIA_NEXT ? "Next" : "PlayPause";
	GVariant *r;

	if (!mpris_player[0] || !mpris_bus)
		return;
	r = bus_call(mpris_player, "/org/mpris/MediaPlayer2",
	    "org.mpris.MediaPlayer2.Player", method, NULL, NULL, 200);
	if (r)
		g_variant_unref(r);
}

/* ------------------------------------------------------------------ */
/* weather - read from the cache JTLab fills                           */static char wx_cache_path[PATH_MAX_LEN];
static time_t wx_mtime;
static int wx_parsed;

static const char *
cond_label(const char *key)
{
	if (!strcmp(key, "clear"))    return "Clear";
	if (!strcmp(key, "partly"))   return "Partly cloudy";
	if (!strcmp(key, "cloudy"))   return "Overcast";
	if (!strcmp(key, "fog"))      return "Fog";
	if (!strcmp(key, "drizzle"))  return "Drizzle";
	if (!strcmp(key, "rain"))     return "Rain";
	if (!strcmp(key, "showers"))  return "Showers";
	if (!strcmp(key, "snow"))     return "Snow";
	if (!strcmp(key, "storm"))    return "Thunderstorm";
	return "Unknown";
}

/* jtsettings' profile page is the shared home of the unit choice. */
static int
fahrenheit_enabled(void)
{
	char path[PATH_MAX_LEN], line[256];
	FILE *f;
	int fahrenheit = 0;

	const char *home = getenv("HOME");

	if (!home)
		return 0;
	snprintf(path, sizeof path, "%s/.config/jt/profile.config", home);
	f = fopen(path, "r");
	if (!f)
		return 0;
	while (fgets(line, sizeof line, f)) {
		trim(line);
		if (!strncmp(line, "weather_units=", 14)) {
			const char *v = line + 14;

			fahrenheit = !strcasecmp(v, "fahrenheit") ||
			             !strcmp(v, "f") || !strcmp(v, "°f");
			break;
		}
	}
	fclose(f);
	return fahrenheit;
}

static double
deg_convert(double c, int fahrenheit)
{
	return fahrenheit ? c * 9.0 / 5.0 + 32.0 : c;
}

static void
weather_parse(HubState *s)
{
	JsonParser *p = json_parser_new();
	int fahrenheit = fahrenheit_enabled();

	s->wvalid = 0;
	s->wxndays = 0;
	s->wtemp = s->whigh = s->wlow = s->whum = s->wwind = 0;
	snprintf(s->wcity, sizeof s->wcity, "Local");
	snprintf(s->wcond, sizeof s->wcond, "No weather data");
	snprintf(s->wicon, sizeof s->wicon, "unknown");
	snprintf(s->wunits, sizeof s->wunits, "%s", fahrenheit ? "F" : "C");

	if (json_parser_load_from_file(p, wx_cache_path, NULL)) {
		JsonObject *o = json_node_get_object(json_parser_get_root(p));

		if (o) {
			s->wvalid = 1;
			if (json_object_has_member(o, "place"))
				snprintf(s->wcity, sizeof s->wcity, "%s",
				         json_object_get_string_member(o, "place"));
			if (json_object_has_member(o, "temp"))
				s->wtemp = (int)lround(deg_convert(
				    json_object_get_double_member(o, "temp"), fahrenheit));
			if (json_object_has_member(o, "cond"))
				snprintf(s->wicon, sizeof s->wicon, "%s",
				         json_object_get_string_member(o, "cond"));
			if (json_object_has_member(o, "humidity"))
				s->whum = (int)json_object_get_double_member(o, "humidity");
			if (json_object_has_member(o, "wind"))
				s->wwind = (int)lround(json_object_get_double_member(o, "wind"));
			snprintf(s->wcond, sizeof s->wcond, "%s",
			         cond_label(s->wicon));

			if (json_object_has_member(o, "days")) {
				JsonArray *days = json_object_get_array_member(o, "days");
				guint len = days ? json_array_get_length(days) : 0;

				for (guint i = 0; i < len && s->wxndays < HUB_WX_DAYS; i++) {
					JsonObject *d = json_array_get_object_element(days, i);
					HubWxDay *day;

					if (!d)
						continue;
					day = &s->wxday[s->wxndays++];
					if (json_object_has_member(d, "name"))
						snprintf(day->name, sizeof day->name, "%s",
						         json_object_get_string_member(d, "name"));
					if (json_object_has_member(d, "cond"))
						snprintf(day->cond, sizeof day->cond, "%s",
						         json_object_get_string_member(d, "cond"));
					day->tmax = deg_convert(
					    json_object_get_double_member(d, "tmax"), fahrenheit);
					day->tmin = deg_convert(
					    json_object_get_double_member(d, "tmin"), fahrenheit);
					day->rain = json_object_has_member(d, "rain")
					    ? (int)json_object_get_double_member(d, "rain") : -1;
				}
			}
			if (s->wxndays > 0) {
				s->whigh = (int)lround(s->wxday[0].tmax);
				s->wlow = (int)lround(s->wxday[0].tmin);
			}
		}
	}
	g_object_unref(p);
}

static void
weather_update(HubState *s)
{
	struct stat st;

	if (stat(wx_cache_path, &st) == 0) {
		if (!wx_parsed || st.st_mtime != wx_mtime) {
			wx_mtime = st.st_mtime;
			wx_parsed = 1;
			weather_parse(s);
		}
	} else if (!wx_parsed) {
		wx_parsed = 1;
		weather_parse(s);
	}
}

/* ------------------------------------------------------------------ */
/* volume / brightness                                                 */
static unsigned long long last_vol, last_bright;

static void
volume_update(HubState *s, unsigned long long now)
{
	char *out = NULL;

	if (now - last_vol < 2000)
		return;
	last_vol = now;

	if (spawn_capture("wpctl get-volume @DEFAULT_AUDIO_SINK@", &out) &&
	    out && strstr(out, "Volume:")) {
		double v = 0;
		if (sscanf(strstr(out, "Volume:") + 7, "%lf", &v) == 1) {
			s->vol = (int)lround(v * 100.0);
			s->muted = strstr(out, "MUTED") != NULL;
			s->vol_avail = 1;
		}
	}
	g_free(out);
	out = NULL;

	if (!s->vol_avail &&
	    spawn_capture("pactl get-sink-volume @DEFAULT_SINK@", &out) && out) {
		char *pct = strchr(out, '%');
		if (pct) {
			while (pct > out && pct[-1] >= '0' && pct[-1] <= '9')
				pct--;
			s->vol = atoi(pct);
			s->vol_avail = 1;
		}
	}
	g_free(out);
	out = NULL;
	if (s->vol_avail &&
	    spawn_capture("pactl get-sink-mute @DEFAULT_SINK@", &out) && out) {
		s->muted = strstr(out, "yes") != NULL;
	}
	g_free(out);
}

static void
brightness_update(HubState *s, unsigned long long now)
{
	DIR *d;
	struct dirent *de;
	long best_cur = -1, best_max = -1;

	if (now - last_bright < 2000)
		return;
	last_bright = now;

	d = opendir("/sys/class/backlight");
	if (!d) {
		s->bright_avail = 0;
		return;
	}
	while ((de = readdir(d))) {
		char path[PATH_MAX_LEN], buf[64];
		long cur = -1, max = -1;
		FILE *f;

		if (de->d_name[0] == '.')
			continue;
		snprintf(path, sizeof path, "/sys/class/backlight/%s/brightness",
		         de->d_name);
		f = fopen(path, "r");
		if (f) {
			if (fgets(buf, sizeof buf, f))
				cur = strtol(buf, NULL, 10);
			fclose(f);
		}
		snprintf(path, sizeof path,
		         "/sys/class/backlight/%s/max_brightness", de->d_name);
		f = fopen(path, "r");
		if (f) {
			if (fgets(buf, sizeof buf, f))
				max = strtol(buf, NULL, 10);
			fclose(f);
		}
		if (cur >= 0 && max > 0 && max > best_max) {
			best_cur = cur;
			best_max = max;
		}
	}
	closedir(d);
	if (best_max > 0) {
		s->bright_avail = 1;
		s->bright = (int)lround(100.0 * best_cur / best_max);
	} else {
		s->bright_avail = 0;
	}
}

/* ------------------------------------------------------------------ */
void
data_init(void)
{
	const char *cache = getenv("XDG_CACHE_HOME");
	char dir[PATH_MAX_LEN];

	const char *home = getenv("HOME");

	if (cache && cache[0])
		snprintf(dir, sizeof dir, "%s/jtlab", cache);
	else
		snprintf(dir, sizeof dir, "%s/.cache/jtlab",
		         home && *home ? home : "/tmp");
	snprintf(wx_cache_path, sizeof wx_cache_path, "%s/weather.json", dir);
}

void
data_fini(void)
{
	if (mpris_bus) {
		g_object_unref(mpris_bus);
		mpris_bus = NULL;
	}
}

void
data_update(HubState *s, unsigned long long now_ms)
{
	clock_update(s);
	identity_update(s);
	meters_update(s);
	mpris_update(s, now_ms);
	weather_update(s);
	volume_update(s, now_ms);
	brightness_update(s, now_ms);
}
