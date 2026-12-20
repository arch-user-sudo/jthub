/* draw.c - cairo + pango primitives for the hub.
 *
 * All text goes through Pango (pangocairo); cairo is used for the shapes,
 * borders and icons.  Font descriptions are cached by size + weight.
 */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "draw.h"
#include "theme.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include <gdk-pixbuf/gdk-pixbuf.h>
#include <pango/pangocairo.h>

#define FONT_CACHE 256
#define IMG_CACHE  8

typedef struct {
	int key;
	PangoFontDescription *fd;
} FontEnt;

static FontEnt g_fonts[FONT_CACHE];
static int g_font_count;
static char g_font_family[128] = "Monospace";
static char g_mono_family[128] = "Monospace";

static const double PI2 = 6.28318530717958647692;

void
draw_font_family_set(const char *family)
{
	if (!family || !*family)
		return;
	snprintf(g_font_family, sizeof g_font_family, "%s", family);
	for (int i = 0; i < g_font_count; i++)
		pango_font_description_free(g_fonts[i].fd);
	g_font_count = 0;
}

void
draw_font_family_reset(void)
{
	snprintf(g_font_family, sizeof g_font_family, "%s", g_mono_family);
	g_font_count = 0;
}

static PangoFontDescription *
font_get(double size, int weight, bool mono)
{
	int key = (int)lround(size * 10.0) * 10000 + weight + (mono ? 5000 : 0);
	PangoFontDescription *fd;

	for (int i = 0; i < g_font_count; i++)
		if (g_fonts[i].key == key)
			return g_fonts[i].fd;

	fd = pango_font_description_new();
	pango_font_description_set_family(fd,
	    mono ? g_mono_family : g_font_family);
	pango_font_description_set_absolute_size(fd, size * PANGO_SCALE);
	pango_font_description_set_weight(fd, (PangoWeight)weight);
	if (g_font_count < FONT_CACHE) {
		g_fonts[g_font_count].key = key;
		g_fonts[g_font_count].fd = fd;
		g_font_count++;
	}
	return fd;
}

static PangoLayout *
layout_make(cairo_t *cr, const char *s, double size, int weight, bool mono)
{
	PangoLayout *l = pango_cairo_create_layout(cr);

	pango_layout_set_font_description(l, font_get(size, weight, mono));
	pango_layout_set_text(l, s && *s ? s : "", -1);
	return l;
}

/* x is the left edge, centre or right edge according to align.
 * y is the top of the logical box. */
static double
text_draw(cairo_t *cr, const char *s, double size, int weight, bool mono,
          uint32_t rgb, double alpha, double x, double y, int align,
          double maxw)
{
	PangoLayout *l;
	PangoRectangle logical;
	double w;

	if (!s || !*s)
		return 0.0;

	l = layout_make(cr, s, size, weight, mono);
	pango_layout_get_pixel_extents(l, NULL, &logical);
	w = logical.width;
	/* Only constrain when the text actually overflows: setting a width
	 * always would make Pango report that width and break centring. */
	if (maxw > 0 && w > maxw) {
		pango_layout_set_width(l, (int)lround(maxw * PANGO_SCALE));
		pango_layout_set_ellipsize(l, PANGO_ELLIPSIZE_END);
		w = maxw;
	}
	if (align == ALIGN_CENTER)
		x -= w / 2.0;
	else if (align == ALIGN_RIGHT)
		x -= w;

	cairo_move_to(cr, x, y);
	cairo_set_source_rgba(cr,
	    ((rgb >> 16) & 0xFF) / 255.0,
	    ((rgb >> 8) & 0xFF) / 255.0,
	    (rgb & 0xFF) / 255.0,
	    alpha);
	pango_cairo_show_layout(cr, l);
	g_object_unref(l);
	return w;
}

double
draw_text(cairo_t *cr, const char *s, double size, int weight,
          uint32_t rgb, double alpha, double x, double y, int align,
          double maxw)
{
	return text_draw(cr, s, size, weight, false, rgb, alpha, x, y, align,
	                 maxw);
}

double
draw_mono(cairo_t *cr, const char *s, double size, int weight,
          uint32_t rgb, double alpha, double x, double y, int align,
          double maxw)
{
	return text_draw(cr, s, size, weight, true, rgb, alpha, x, y, align,
	                 maxw);
}

static double
text_mid(cairo_t *cr, const char *s, double size, int weight, bool mono,
         uint32_t rgb, double alpha, double x, double y, double h, int align,
         double maxw)
{
	PangoLayout *l;
	PangoRectangle logical;

	if (!s || !*s)
		return 0.0;
	l = layout_make(cr, s, size, weight, mono);
	pango_layout_get_pixel_extents(l, NULL, &logical);
	g_object_unref(l);
	return text_draw(cr, s, size, weight, mono, rgb, alpha, x,
	                 y + (h - logical.height) / 2.0, align, maxw);
}

double
draw_text_mid(cairo_t *cr, const char *s, double size, int weight,
              uint32_t rgb, double alpha, double x, double y, double h,
              int align, double maxw)
{
	return text_mid(cr, s, size, weight, false, rgb, alpha, x, y, h, align,
	                maxw);
}

double
draw_mono_mid(cairo_t *cr, const char *s, double size, int weight,
              uint32_t rgb, double alpha, double x, double y, double h,
              int align, double maxw)
{
	return text_mid(cr, s, size, weight, true, rgb, alpha, x, y, h, align,
	                maxw);
}

static double
text_width(cairo_t *cr, const char *s, double size, int weight, bool mono)
{
	PangoLayout *l;
	PangoRectangle logical;
	double w;

	if (!s || !*s)
		return 0.0;
	l = layout_make(cr, s, size, weight, mono);
	pango_layout_get_pixel_extents(l, NULL, &logical);
	w = logical.width;
	g_object_unref(l);
	return w;
}

double
draw_text_width(cairo_t *cr, const char *s, double size, int weight)
{
	return text_width(cr, s, size, weight, false);
}

double
draw_mono_width(cairo_t *cr, const char *s, double size, int weight)
{
	return text_width(cr, s, size, weight, true);
}

double
draw_text_wrap(cairo_t *cr, const char *s, double size, int weight,
               uint32_t rgb, double alpha, double x, double y,
               double width, int max_lines)
{
	PangoLayout *l;
	PangoRectangle logical;

	if (!s || !*s)
		return 0.0;
	l = layout_make(cr, s, size, weight, false);
	pango_layout_set_width(l, (int)lround(width * PANGO_SCALE));
	pango_layout_set_wrap(l, PANGO_WRAP_WORD_CHAR);
	pango_layout_set_ellipsize(l, PANGO_ELLIPSIZE_END);
	if (max_lines > 0)
		pango_layout_set_height(l, -max_lines);

	cairo_move_to(cr, x, y);
	cairo_set_source_rgba(cr,
	    ((rgb >> 16) & 0xFF) / 255.0,
	    ((rgb >> 8) & 0xFF) / 255.0,
	    (rgb & 0xFF) / 255.0,
	    alpha);
	pango_cairo_show_layout(cr, l);
	pango_layout_get_pixel_extents(l, NULL, &logical);
	g_object_unref(l);
	return logical.height;
}

/* ------------------------------------------------------------------ */
/* shapes                                                              */
void
draw_round_rect(cairo_t *cr, double x, double y, double w, double h, double r)
{
	double d = 2.0 * r;

	if (d > w) d = w;
	if (d > h) d = h;
	r = d / 2.0;

	cairo_new_sub_path(cr);
	cairo_arc(cr, x + w - r, y + r, r, -PI2 / 4.0, 0);
	cairo_arc(cr, x + w - r, y + h - r, r, 0, PI2 / 4.0);
	cairo_arc(cr, x + r, y + h - r, r, PI2 / 4.0, PI2 / 2.0);
	cairo_arc(cr, x + r, y + r, r, PI2 / 2.0, PI2 * 3.0 / 4.0);
	cairo_close_path(cr);
}

void
draw_fill_round_rect(cairo_t *cr, double x, double y, double w, double h,
                     double r, uint32_t rgb, double alpha)
{
	draw_round_rect(cr, x, y, w, h, r);
	cairo_set_source_rgba(cr,
	    ((rgb >> 16) & 0xFF) / 255.0,
	    ((rgb >> 8) & 0xFF) / 255.0,
	    (rgb & 0xFF) / 255.0,
	    alpha);
	cairo_fill(cr);
}

void
draw_card(cairo_t *cr, double x, double y, double w, double h, double r)
{
	cairo_pattern_t *pat;

	draw_round_rect(cr, x, y, w, h, r);
	pat = cairo_pattern_create_linear(x, y, x, y + h);
	cairo_pattern_add_color_stop_rgb(pat, 0.0,
	    ((C_CARD_TOP >> 16) & 0xFF) / 255.0,
	    ((C_CARD_TOP >> 8) & 0xFF) / 255.0,
	    (C_CARD_TOP & 0xFF) / 255.0);
	cairo_pattern_add_color_stop_rgb(pat, 1.0,
	    ((C_CARD >> 16) & 0xFF) / 255.0,
	    ((C_CARD >> 8) & 0xFF) / 255.0,
	    (C_CARD & 0xFF) / 255.0);
	cairo_set_source(cr, pat);
	cairo_fill_preserve(cr);
	cairo_pattern_destroy(pat);

	cairo_set_source_rgba(cr,
	    ((C_BORDER >> 16) & 0xFF) / 255.0,
	    ((C_BORDER >> 8) & 0xFF) / 255.0,
	    (C_BORDER & 0xFF) / 255.0,
	    0.85);
	cairo_set_line_width(cr, 1.5);
	cairo_stroke(cr);
}

void
draw_well(cairo_t *cr, double x, double y, double w, double h, double r)
{
	draw_fill_round_rect(cr, x, y, w, h, r, C_BG, 1.0);
	draw_round_rect(cr, x, y, w, h, r);
	cairo_set_source_rgba(cr,
	    ((C_BORDER >> 16) & 0xFF) / 255.0,
	    ((C_BORDER >> 8) & 0xFF) / 255.0,
	    (C_BORDER & 0xFF) / 255.0,
	    0.55);
	cairo_set_line_width(cr, 1.0);
	cairo_stroke(cr);
}

void
draw_slab(cairo_t *cr, double x, double y, double w, double h, double r,
          uint32_t fill, double border_alpha, int shadow)
{
	if (shadow > 0) {
		draw_fill_round_rect(cr, x + shadow, y + shadow, w, h, r,
		                     0x000000, 0.55);
	}
	draw_fill_round_rect(cr, x, y, w, h, r, fill, 1.0);
	draw_round_rect(cr, x, y, w, h, r);
	cairo_set_source_rgba(cr,
	    ((C_BORDER >> 16) & 0xFF) / 255.0,
	    ((C_BORDER >> 8) & 0xFF) / 255.0,
	    (C_BORDER & 0xFF) / 255.0,
	    border_alpha);
	cairo_set_line_width(cr, 1.5);
	cairo_stroke(cr);
}

void
draw_rule(cairo_t *cr, double x, double y, double w)
{
	cairo_set_source_rgba(cr,
	    ((C_BORDER >> 16) & 0xFF) / 255.0,
	    ((C_BORDER >> 8) & 0xFF) / 255.0,
	    (C_BORDER & 0xFF) / 255.0,
	    0.55);
	cairo_rectangle(cr, x, y, w, 1.0);
	cairo_fill(cr);
}

/* ------------------------------------------------------------------ */
/* images                                                              */
typedef struct {
	char path[512];
	time_t mtime;
	cairo_surface_t *surface;
} ImgEnt;

static ImgEnt g_imgs[IMG_CACHE];
static int g_img_count;

static void
img_strip_file(const char *in, char *out, size_t n)
{
	if (!strncmp(in, "file://", 7))
		in += 7;
	/* file:// URIs percent-encode spaces and friends; decode the common
	 * ones so album art with spaces still loads. */
	size_t o = 0;
	for (size_t i = 0; in[i] && o + 1 < n; i++) {
		if (in[i] == '%' && in[i + 1] && in[i + 2]) {
			char hex[3] = { in[i + 1], in[i + 2], 0 };
			char *end = NULL;
			long v = strtol(hex, &end, 16);

			if (end && *end == '\0') {
				out[o++] = (char)v;
				i += 2;
				continue;
			}
		}
		out[o++] = in[i];
	}
	out[o] = '\0';
}

static cairo_surface_t *
img_surface(const char *path)
{
	struct stat st;
	GdkPixbuf *pb;
	cairo_surface_t *sf;
	time_t mtime = 0;

	if (!path || !*path)
		return NULL;
	if (stat(path, &st) == 0)
		mtime = st.st_mtime;

	for (int i = 0; i < g_img_count; i++) {
		if (!strcmp(g_imgs[i].path, path) && g_imgs[i].mtime == mtime)
			return g_imgs[i].surface;
	}

	pb = gdk_pixbuf_new_from_file(path, NULL);
	if (!pb)
		return NULL;
	sf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32,
	                               gdk_pixbuf_get_width(pb),
	                               gdk_pixbuf_get_height(pb));
	if (cairo_surface_status(sf) == CAIRO_STATUS_SUCCESS) {
		cairo_t *cr = cairo_create(sf);
		int nch = gdk_pixbuf_get_n_channels(pb);
		int rs = gdk_pixbuf_get_rowstride(pb);
		const guchar *src = gdk_pixbuf_get_pixels(pb);
		unsigned char *dst = cairo_image_surface_get_data(sf);
		int ds = cairo_image_surface_get_stride(sf);
		int w = gdk_pixbuf_get_width(pb);
		int hgt = gdk_pixbuf_get_height(pb);

		for (int y = 0; y < hgt; y++) {
			const guchar *s = src + (size_t)y * (size_t)rs;
			uint32_t *d = (uint32_t *)(dst + (size_t)y * (size_t)ds);
			for (int x = 0; x < w; x++) {
				unsigned r = s[0], g = s[1], b = s[2];
				unsigned a = nch == 4 ? s[3] : 255;

				r = r * a / 255;
				g = g * a / 255;
				b = b * a / 255;
				d[x] = (a << 24) | (r << 16) | (g << 8) | b;
				s += nch;
			}
		}
		cairo_destroy(cr);
		cairo_surface_mark_dirty(sf);
	} else {
		cairo_surface_destroy(sf);
		sf = NULL;
	}
	g_object_unref(pb);
	if (!sf)
		return NULL;

	if (g_img_count >= IMG_CACHE) {
		/* drop the oldest entry */
		cairo_surface_destroy(g_imgs[0].surface);
		memmove(&g_imgs[0], &g_imgs[1],
		        sizeof(g_imgs[0]) * (IMG_CACHE - 1));
		g_img_count--;
	}
	snprintf(g_imgs[g_img_count].path, sizeof g_imgs[g_img_count].path,
	         "%s", path);
	g_imgs[g_img_count].mtime = mtime;
	g_imgs[g_img_count].surface = sf;
	g_img_count++;
	return sf;
}

bool
draw_image_rounded(cairo_t *cr, const char *path_or_url,
                   double x, double y, double w, double h, double r)
{
	char path[512];
	cairo_surface_t *sf;
	double sw, sh, scale;

	if (!path_or_url || !*path_or_url)
		return false;
	img_strip_file(path_or_url, path, sizeof path);
	sf = img_surface(path);
	if (!sf)
		return false;

	sw = cairo_image_surface_get_width(sf);
	sh = cairo_image_surface_get_height(sf);
	if (sw <= 0 || sh <= 0)
		return false;
	scale = w / sw > h / sh ? w / sw : h / sh;

	cairo_save(cr);
	draw_round_rect(cr, x, y, w, h, r);
	cairo_clip(cr);
	cairo_translate(cr, x + (w - sw * scale) / 2.0,
	                y + (h - sh * scale) / 2.0);
	cairo_scale(cr, scale, scale);
	cairo_set_source_surface(cr, sf, 0, 0);
	cairo_paint(cr);
	cairo_restore(cr);
	return true;
}
