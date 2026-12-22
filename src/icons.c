/* icons.c - hand-drawn cairo icons on a 24x24 design grid.
 *
 * The slab hub ships SVG glyphs; jthub has no asset pipeline, so each icon
 * is expressed directly as cairo paths at the same optical size.
 */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "icons.h"

#include <math.h>

static const double TAU = 6.28318530717958647692;

static void
circle(cairo_t *cr, double cx, double cy, double r)
{
	cairo_new_sub_path(cr);
	cairo_arc(cr, cx, cy, r, 0, TAU);
}

static void
line(cairo_t *cr, double x1, double y1, double x2, double y2)
{
	cairo_move_to(cr, x1, y1);
	cairo_line_to(cr, x2, y2);
}

static void
rays(cairo_t *cr, double cx, double cy, double r1, double r2, int n,
     double phase)
{
	for (int i = 0; i < n; i++) {
		double a = phase + TAU * i / n;

		line(cr, cx + cos(a) * r1, cy + sin(a) * r1,
		     cx + cos(a) * r2, cy + sin(a) * r2);
	}
}

static void
cloud_path(cairo_t *cr, double x, double y, double s)
{
	/* A filled cloud centred around (x, y), roughly s wide. */
	cairo_move_to(cr, x - s * 0.50, y + s * 0.30);
	cairo_curve_to(cr, x - s * 0.72, y + s * 0.05,
	               x - s * 0.40, y - s * 0.20,
	               x - s * 0.22, y - s * 0.08);
	cairo_curve_to(cr, x - s * 0.18, y - s * 0.42,
	               x + s * 0.36, y - s * 0.42,
	               x + s * 0.38, y - s * 0.06);
	cairo_curve_to(cr, x + s * 0.70, y - s * 0.12,
	               x + s * 0.78, y + s * 0.30,
	               x + s * 0.48, y + s * 0.30);
	cairo_close_path(cr);
}

static void
draw_body(cairo_t *cr, Icon ic)
{
	switch (ic) {
	case ICON_HUB:
		circle(cr, 12, 12, 2.4);
		cairo_fill(cr);
		for (int i = 0; i < 6; i++) {
			double a = TAU * i / 6 - M_PI / 2;
			double px = 12 + cos(a) * 7.0, py = 12 + sin(a) * 7.0;

			circle(cr, px, py, 1.7);
			cairo_fill(cr);
			line(cr, 12 + cos(a) * 3.4, 12 + sin(a) * 3.4,
			     px - cos(a) * 1.8, py - sin(a) * 1.8);
			cairo_stroke(cr);
		}
		break;

	case ICON_BROWSER:
		circle(cr, 12, 12, 9);
		cairo_stroke(cr);
		cairo_save(cr);
		cairo_translate(cr, 12, 12);
		cairo_scale(cr, 0.45, 1.0);
		circle(cr, 0, 0, 9);
		cairo_restore(cr);
		cairo_stroke(cr);
		line(cr, 3, 12, 21, 12);
		cairo_stroke(cr);
		break;

	case ICON_CHROME:
		circle(cr, 12, 12, 9);
		cairo_stroke(cr);
		circle(cr, 12, 12, 3.4);
		cairo_stroke(cr);
		for (int i = 0; i < 3; i++) {
			double a = TAU * i / 3 - M_PI / 2;

			line(cr, 12 + cos(a) * 3.4, 12 + sin(a) * 3.4,
			     12 + cos(a) * 9.0, 12 + sin(a) * 9.0);
			cairo_stroke(cr);
		}
		break;

	case ICON_TERMINAL:
		cairo_rectangle(cr, 3, 4.5, 18, 15);
		cairo_stroke(cr);
		line(cr, 7, 9, 11, 12);
		line(cr, 11, 12, 7, 15);
		cairo_stroke(cr);
		line(cr, 12.5, 15.2, 16.5, 15.2);
		cairo_stroke(cr);
		break;

	case ICON_FOLDER:
		cairo_move_to(cr, 3, 8);
		cairo_line_to(cr, 9, 8);
		cairo_line_to(cr, 11, 10.2);
		cairo_line_to(cr, 21, 10.2);
		cairo_line_to(cr, 21, 19);
		cairo_line_to(cr, 3, 19);
		cairo_close_path(cr);
		cairo_stroke(cr);
		break;

	case ICON_BAG:
		cairo_move_to(cr, 5.5, 8);
		cairo_line_to(cr, 18.5, 8);
		cairo_line_to(cr, 20, 20);
		cairo_line_to(cr, 4, 20);
		cairo_close_path(cr);
		cairo_stroke(cr);
		cairo_move_to(cr, 9, 8);
		cairo_line_to(cr, 9, 6);
		cairo_arc(cr, 12, 6, 3, M_PI, TAU);
		cairo_line_to(cr, 15, 8);
		cairo_stroke(cr);
		break;

	case ICON_GEAR:
		/* Same gear as JTLab's settings icon: eight teeth radiating
		 * from a ring with a hollow hub. */
		cairo_set_line_width(cr, 2.2);
		rays(cr, 12, 12, 4.4, 7.4, 8, 0.0);
		cairo_stroke(cr);
		cairo_set_line_width(cr, 1.5);
		circle(cr, 12, 12, 5.2);
		cairo_stroke(cr);
		circle(cr, 12, 12, 2.0);
		cairo_stroke(cr);
		break;

	case ICON_MONITOR:
		cairo_rectangle(cr, 3, 4.5, 18, 12);
		cairo_stroke(cr);
		line(cr, 12, 16.5, 12, 19.5);
		line(cr, 8, 20, 16, 20);
		cairo_stroke(cr);
		break;

	case ICON_GITHUB:
		circle(cr, 7, 5.5, 2.2);
		circle(cr, 7, 18.5, 2.2);
		circle(cr, 17, 9.5, 2.2);
		cairo_stroke(cr);
		line(cr, 7, 7.7, 7, 16.3);
		cairo_stroke(cr);
		cairo_move_to(cr, 7, 12.5);
		cairo_curve_to(cr, 7, 9.5, 14.8, 12.0, 14.8, 9.5);
		cairo_stroke(cr);
		break;

	case ICON_YOUTUBE:
		cairo_rectangle(cr, 2.5, 6, 19, 12);
		cairo_stroke(cr);
		cairo_move_to(cr, 10, 9);
		cairo_line_to(cr, 10, 15);
		cairo_line_to(cr, 15.5, 12);
		cairo_close_path(cr);
		cairo_fill(cr);
		break;

	case ICON_GEMINI:
		cairo_move_to(cr, 12, 2.5);
		cairo_curve_to(cr, 13.0, 8.5, 15.5, 11.0, 21.5, 12);
		cairo_curve_to(cr, 15.5, 13.0, 13.0, 15.5, 12, 21.5);
		cairo_curve_to(cr, 11.0, 15.5, 8.5, 13.0, 2.5, 12);
		cairo_curve_to(cr, 8.5, 11.0, 11.0, 8.5, 12, 2.5);
		cairo_close_path(cr);
		cairo_fill(cr);
		break;

	case ICON_GMAIL:
		cairo_rectangle(cr, 3, 6, 18, 12);
		cairo_stroke(cr);
		line(cr, 3, 7, 12, 14);
		line(cr, 12, 14, 21, 7);
		cairo_stroke(cr);
		break;

	case ICON_REDDIT:
		circle(cr, 12, 13.5, 6.2);
		cairo_stroke(cr);
		line(cr, 12, 7.3, 12, 4.2);
		circle(cr, 12, 3.5, 1.2);
		cairo_fill(cr);
		circle(cr, 9.3, 13, 1.1);
		circle(cr, 14.7, 13, 1.1);
		cairo_fill(cr);
		cairo_move_to(cr, 9, 16.8);
		cairo_curve_to(cr, 10.5, 18.2, 13.5, 18.2, 15, 16.8);
		cairo_stroke(cr);
		break;

	case ICON_FEDORA:
		circle(cr, 12, 12, 8.5);
		cairo_stroke(cr);
		cairo_move_to(cr, 14, 7.5);
		cairo_line_to(cr, 12.5, 7.5);
		cairo_arc(cr, 10.7, 9.1, 1.8, M_PI * 1.5, M_PI);
		cairo_line_to(cr, 10.7, 17);
		cairo_stroke(cr);
		line(cr, 8.5, 11.5, 13.5, 11.5);
		cairo_stroke(cr);
		break;

	case ICON_THEME_MOON:
		/* Crescent: the outer disc with an offset disc subtracted. Clipping
		 * to the outer disc lets the even-odd fill carve the bite exactly,
		 * so both edges are true circles and the glyph stays centred on the
		 * grid -- hand-picked arc endpoints left chord segments between the
		 * two outlines and pushed the shape off-centre. */
		cairo_save(cr);
		cairo_arc(cr, 12, 12, 8.6, 0, TAU);
		cairo_clip(cr);
		cairo_set_fill_rule(cr, CAIRO_FILL_RULE_EVEN_ODD);
		cairo_arc(cr, 15.2, 11.4, 6.8, 0, TAU);
		cairo_arc(cr, 12, 12, 8.6, 0, TAU);
		cairo_fill(cr);
		cairo_restore(cr);
		break;

	case ICON_THEME_SUN:
	case ICON_SUN:
	case ICON_WX_SUN:
		circle(cr, 12, 12, ic == ICON_WX_SUN ? 4.0 : 4.2);
		cairo_fill(cr);
		rays(cr, 12, 12, 6.4, 9.4, 8, 0.0);
		cairo_stroke(cr);
		break;

	case ICON_SCREENSHOT:
		cairo_rectangle(cr, 3, 7, 18, 12);
		cairo_stroke(cr);
		circle(cr, 12, 13, 3.4);
		cairo_stroke(cr);
		cairo_move_to(cr, 8.5, 7);
		cairo_line_to(cr, 9.5, 4.5);
		cairo_line_to(cr, 14.5, 4.5);
		cairo_line_to(cr, 15.5, 7);
		cairo_stroke(cr);
		break;

	case ICON_LOCK:
		cairo_move_to(cr, 8, 10.5);
		cairo_line_to(cr, 8, 8);
		cairo_arc(cr, 12, 8, 4, M_PI, TAU);
		cairo_line_to(cr, 16, 10.5);
		cairo_stroke(cr);
		cairo_rectangle(cr, 5.5, 10.5, 13, 9);
		cairo_stroke(cr);
		break;

	case ICON_PIN:
		cairo_move_to(cr, 12, 2.5);
		cairo_curve_to(cr, 7.9, 2.5, 5, 5.6, 5, 9.5);
		cairo_curve_to(cr, 5, 14.5, 12, 21.5, 12, 21.5);
		cairo_curve_to(cr, 12, 21.5, 19, 14.5, 19, 9.5);
		cairo_curve_to(cr, 19, 5.6, 16.1, 2.5, 12, 2.5);
		cairo_close_path(cr);
		cairo_stroke(cr);
		circle(cr, 12, 9.5, 2.5);
		cairo_stroke(cr);
		break;

	case ICON_WX_MOON:
		cairo_move_to(cr, 16, 4);
		cairo_arc(cr, 12, 12, 8.5, -M_PI * 0.45, M_PI * 0.45);
		cairo_arc(cr, 15.4, 11.6, 6.6, M_PI * 0.4, -M_PI * 0.35);
		cairo_fill(cr);
		break;

	case ICON_WX_PARTLY:
		circle(cr, 9, 8.5, 3.0);
		cairo_fill(cr);
		rays(cr, 9, 8.5, 4.6, 6.6, 6, -0.3);
		cairo_stroke(cr);
		cloud_path(cr, 13.5, 15, 12);
		cairo_fill(cr);
		break;

	case ICON_WX_CLOUD:
		cloud_path(cr, 12, 12, 16);
		cairo_fill(cr);
		break;

	case ICON_WX_FOG:
		line(cr, 4, 8, 20, 8);
		cairo_stroke(cr);
		line(cr, 6, 12, 18, 12);
		cairo_stroke(cr);
		line(cr, 3.5, 16, 17.5, 16);
		cairo_stroke(cr);
		break;

	case ICON_WX_DRIZZLE:
		cloud_path(cr, 12, 10, 15);
		cairo_fill(cr);
		for (int i = 0; i < 3; i++) {
			line(cr, 7.5 + i * 4.5, 16.5, 6.5 + i * 4.5, 19.5);
			cairo_stroke(cr);
		}
		break;

	case ICON_WX_RAIN:
		cloud_path(cr, 12, 9.5, 15.5);
		cairo_fill(cr);
		for (int i = 0; i < 3; i++) {
			line(cr, 7 + i * 4.8, 15.5, 5.5 + i * 4.8, 20.5);
			cairo_stroke(cr);
		}
		break;

	case ICON_WX_HEAVY_RAIN:
		cloud_path(cr, 12, 9, 15);
		cairo_fill(cr);
		for (int i = 0; i < 4; i++) {
			line(cr, 6 + i * 4, 14.5, 4.5 + i * 4, 20.5);
			cairo_stroke(cr);
		}
		break;

	case ICON_WX_SNOW:
		cloud_path(cr, 12, 9, 15);
		cairo_fill(cr);
		for (int i = 0; i < 3; i++) {
			double cx = 7 + i * 5, cy = 18;

			line(cr, cx - 1.7, cy, cx + 1.7, cy);
			line(cr, cx, cy - 1.7, cx, cy + 1.7);
			line(cr, cx - 1.2, cy - 1.2, cx + 1.2, cy + 1.2);
			line(cr, cx - 1.2, cy + 1.2, cx + 1.2, cy - 1.2);
			cairo_stroke(cr);
		}
		break;

	case ICON_WX_STORM:
		cloud_path(cr, 12, 8.5, 15);
		cairo_fill(cr);
		cairo_move_to(cr, 12.5, 14);
		cairo_line_to(cr, 8.5, 19.5);
		cairo_line_to(cr, 11.8, 19.5);
		cairo_line_to(cr, 10.5, 23);
		cairo_line_to(cr, 15.5, 17.2);
		cairo_line_to(cr, 12.2, 17.2);
		cairo_close_path(cr);
		cairo_fill(cr);
		break;

	case ICON_VOL:
		cairo_move_to(cr, 3.5, 9);
		cairo_line_to(cr, 7.5, 9);
		cairo_line_to(cr, 12, 4.5);
		cairo_line_to(cr, 12, 19.5);
		cairo_line_to(cr, 7.5, 15);
		cairo_line_to(cr, 3.5, 15);
		cairo_close_path(cr);
		cairo_fill(cr);
		cairo_arc(cr, 12, 12, 4.5, -M_PI / 3, M_PI / 3);
		cairo_stroke(cr);
		cairo_arc(cr, 12, 12, 7.5, -M_PI / 3, M_PI / 3);
		cairo_stroke(cr);
		break;

	case ICON_MUTE:
		cairo_move_to(cr, 3.5, 9);
		cairo_line_to(cr, 7.5, 9);
		cairo_line_to(cr, 12, 4.5);
		cairo_line_to(cr, 12, 19.5);
		cairo_line_to(cr, 7.5, 15);
		cairo_line_to(cr, 3.5, 15);
		cairo_close_path(cr);
		cairo_fill(cr);
		line(cr, 15, 9, 20, 15);
		line(cr, 20, 9, 15, 15);
		cairo_stroke(cr);
		break;

	case ICON_SPEC_OS:
		cairo_rectangle(cr, 3.5, 5, 17, 11.5);
		cairo_stroke(cr);
		line(cr, 12, 16.5, 12, 19);
		line(cr, 8.5, 19.5, 15.5, 19.5);
		cairo_stroke(cr);
		break;

	case ICON_SPEC_DE:
		cairo_rectangle(cr, 3.5, 4.5, 17, 15);
		cairo_stroke(cr);
		line(cr, 3.5, 8.5, 20.5, 8.5);
		cairo_stroke(cr);
		circle(cr, 6.3, 6.5, 0.9);
		circle(cr, 9.0, 6.5, 0.9);
		cairo_fill(cr);
		cairo_rectangle(cr, 6.5, 11, 11, 6);
		cairo_stroke(cr);
		break;

	case ICON_SPEC_SHELL:
		cairo_rectangle(cr, 3, 4.5, 18, 15);
		cairo_stroke(cr);
		line(cr, 6.5, 8.5, 10, 11.5);
		line(cr, 10, 11.5, 6.5, 14.5);
		cairo_stroke(cr);
		line(cr, 11.5, 15, 16, 15);
		cairo_stroke(cr);
		break;

	case ICON_SPEC_HOST:
		cairo_rectangle(cr, 6.5, 6.5, 11, 11);
		cairo_stroke(cr);
		cairo_rectangle(cr, 9.5, 9.5, 5, 5);
		cairo_stroke(cr);
		for (int i = 0; i < 3; i++) {
			double p = 8.5 + i * 3.5;

			line(cr, p, 3, p, 6.5);
			line(cr, p, 17.5, p, 21);
			line(cr, 3, p, 6.5, p);
			line(cr, 17.5, p, 21, p);
		}
		cairo_stroke(cr);
		break;

	case ICON_SPEC_UPTIME:
		circle(cr, 12, 12.5, 8);
		cairo_stroke(cr);
		line(cr, 12, 12.5, 12, 7.5);
		line(cr, 12, 12.5, 15.5, 14.5);
		cairo_stroke(cr);
		line(cr, 9.5, 2.5, 14.5, 2.5);
		cairo_stroke(cr);
		break;

	case ICON_SPEC_PKG:
		cairo_move_to(cr, 12, 2.8);
		cairo_line_to(cr, 21, 7.5);
		cairo_line_to(cr, 21, 16.5);
		cairo_line_to(cr, 12, 21.2);
		cairo_line_to(cr, 3, 16.5);
		cairo_line_to(cr, 3, 7.5);
		cairo_close_path(cr);
		cairo_stroke(cr);
		line(cr, 3, 7.5, 12, 12.2);
		line(cr, 12, 12.2, 21, 7.5);
		line(cr, 12, 12.2, 12, 21.2);
		cairo_stroke(cr);
		break;

	case ICON_SPEC_HEADER:
		cairo_rectangle(cr, 5, 5, 14, 14);
		cairo_stroke(cr);
		circle(cr, 12, 12, 3);
		cairo_fill(cr);
		rays(cr, 12, 12, 8.5, 11, 4, M_PI / 4);
		cairo_stroke(cr);
		break;

	case ICON_MEDIA_NOTE:
		cairo_save(cr);
		cairo_translate(cr, 8.5, 17.5);
		cairo_scale(cr, 1.35, 1.0);
		circle(cr, 0, 0, 2.6);
		cairo_fill(cr);
		cairo_restore(cr);
		line(cr, 11.0, 17.5, 11.0, 6.5);
		cairo_stroke(cr);
		cairo_move_to(cr, 11.0, 6.5);
		cairo_curve_to(cr, 14.0, 7.5, 16.5, 9.5, 17.5, 12.5);
		cairo_stroke(cr);
		break;

	case ICON_MEDIA_DISC:
		circle(cr, 12, 12, 8.8);
		cairo_stroke(cr);
		circle(cr, 12, 12, 2.2);
		cairo_fill(cr);
		cairo_arc(cr, 12, 12, 5.5, 0.4, 2.2);
		cairo_stroke(cr);
		break;

	case ICON_PREV:
		cairo_rectangle(cr, 4, 5, 2.4, 14);
		cairo_fill(cr);
		cairo_move_to(cr, 17.5, 5);
		cairo_line_to(cr, 17.5, 19);
		cairo_line_to(cr, 7.5, 12);
		cairo_close_path(cr);
		cairo_fill(cr);
		break;

	case ICON_NEXT:
		cairo_rectangle(cr, 17.6, 5, 2.4, 14);
		cairo_fill(cr);
		cairo_move_to(cr, 6.5, 5);
		cairo_line_to(cr, 6.5, 19);
		cairo_line_to(cr, 16.5, 12);
		cairo_close_path(cr);
		cairo_fill(cr);
		break;

	case ICON_PLAY:
		cairo_move_to(cr, 8, 5);
		cairo_line_to(cr, 8, 19);
		cairo_line_to(cr, 19, 12);
		cairo_close_path(cr);
		cairo_fill(cr);
		break;

	case ICON_PAUSE:
		cairo_rectangle(cr, 7, 5, 3.6, 14);
		cairo_fill(cr);
		cairo_rectangle(cr, 13.4, 5, 3.6, 14);
		cairo_fill(cr);
		break;

	case ICON_CPU:
		cairo_rectangle(cr, 6, 6, 12, 12);
		cairo_stroke(cr);
		cairo_rectangle(cr, 10, 10, 4, 4);
		cairo_stroke(cr);
		for (int i = 0; i < 3; i++) {
			double p = 8.5 + i * 3.5;

			line(cr, p, 2.5, p, 6);
			line(cr, p, 18, p, 21.5);
			line(cr, 2.5, p, 6, p);
			line(cr, 18, p, 21.5, p);
		}
		cairo_stroke(cr);
		break;

	case ICON_RAM:
		cairo_rectangle(cr, 2.5, 7.5, 19, 9);
		cairo_stroke(cr);
		for (int i = 0; i < 4; i++) {
			double p = 5.5 + i * 4.4;

			line(cr, p, 16.5, p, 20);
		}
		cairo_stroke(cr);
		circle(cr, 12, 11, 1.2);
		cairo_fill(cr);
		break;

	case ICON_DISK:
		cairo_move_to(cr, 4, 7.5);
		cairo_curve_to(cr, 4, 5.4, 7.6, 4, 12, 4);
		cairo_curve_to(cr, 16.4, 4, 20, 5.4, 20, 7.5);
		cairo_line_to(cr, 20, 17.5);
		cairo_curve_to(cr, 20, 19.6, 16.4, 21, 12, 21);
		cairo_curve_to(cr, 7.6, 21, 4, 19.6, 4, 17.5);
		cairo_close_path(cr);
		cairo_stroke(cr);
		cairo_move_to(cr, 4, 7.5);
		cairo_curve_to(cr, 4, 9.6, 7.6, 11, 12, 11);
		cairo_curve_to(cr, 16.4, 11, 20, 9.6, 20, 7.5);
		cairo_stroke(cr);
		break;

	case ICON_CHECK:
		cairo_move_to(cr, 4.5, 12.5);
		cairo_line_to(cr, 9.8, 17.5);
		cairo_line_to(cr, 19.5, 6.5);
		cairo_stroke(cr);
		break;

	case ICON_CAL:
		cairo_rectangle(cr, 4, 5.5, 16, 14);
		cairo_stroke(cr);
		line(cr, 4, 9.5, 20, 9.5);
		line(cr, 8.5, 3.5, 8.5, 7);
		line(cr, 15.5, 3.5, 15.5, 7);
		cairo_stroke(cr);
		for (int r = 0; r < 2; r++)
			for (int c = 0; c < 3; c++) {
				cairo_rectangle(cr, 7.5 + c * 4, 12 + r * 3.6, 1.6, 1.6);
				cairo_fill(cr);
			}
		break;

	default:
		break;
	}
}

void
draw_icon(cairo_t *cr, Icon ic, double x, double y, double size,
          uint32_t rgb)
{
	if (ic < 0 || ic >= ICON_COUNT || size <= 0)
		return;

	cairo_save(cr);
	cairo_translate(cr, x, y);
	cairo_scale(cr, size / 24.0, size / 24.0);
	cairo_set_source_rgb(cr,
	    ((rgb >> 16) & 0xFF) / 255.0,
	    ((rgb >> 8) & 0xFF) / 255.0,
	    (rgb & 0xFF) / 255.0);
	cairo_set_line_width(cr, 1.7);
	cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
	cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
	draw_body(cr, ic);
	cairo_restore(cr);
}
