/* icons.h - the hub's hand-drawn cairo icon set. */
#ifndef ICONS_H
#define ICONS_H

#include <stdint.h>

#include <cairo.h>

typedef enum {
	ICON_HUB,
	ICON_BROWSER,
	ICON_CHROME,
	ICON_TERMINAL,
	ICON_FOLDER,
	ICON_BAG,
	ICON_GEAR,
	ICON_MONITOR,
	ICON_GITHUB,
	ICON_YOUTUBE,
	ICON_GEMINI,
	ICON_GMAIL,
	ICON_REDDIT,
	ICON_FEDORA,
	ICON_THEME_MOON,
	ICON_THEME_SUN,
	ICON_SCREENSHOT,
	ICON_LOCK,
	ICON_PIN,
	ICON_WX_SUN,
	ICON_WX_MOON,
	ICON_WX_PARTLY,
	ICON_WX_CLOUD,
	ICON_WX_FOG,
	ICON_WX_DRIZZLE,
	ICON_WX_RAIN,
	ICON_WX_HEAVY_RAIN,
	ICON_WX_SNOW,
	ICON_WX_STORM,
	ICON_VOL,
	ICON_MUTE,
	ICON_SUN,
	ICON_SPEC_OS,
	ICON_SPEC_DE,
	ICON_SPEC_SHELL,
	ICON_SPEC_HOST,
	ICON_SPEC_UPTIME,
	ICON_SPEC_PKG,
	ICON_SPEC_HEADER,
	ICON_MEDIA_NOTE,
	ICON_MEDIA_DISC,
	ICON_PREV,
	ICON_PLAY,
	ICON_PAUSE,
	ICON_NEXT,
	ICON_CPU,
	ICON_RAM,
	ICON_DISK,
	ICON_CHECK,
	ICON_CAL,
	ICON_COUNT
} Icon;

/* Draw `ic` with its top-left at (x, y), `size` pixels square, in `rgb`.
 * The icon is designed on a 24x24 grid and scales cleanly. */
void draw_icon(cairo_t *cr, Icon ic, double x, double y, double size,
               uint32_t rgb);

#endif
