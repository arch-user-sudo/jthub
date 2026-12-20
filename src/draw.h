/* draw.h - cairo + pango helpers: text, rounded rectangles, slab-style
 * boxes and rounded images. */
#ifndef DRAW_H
#define DRAW_H

#include <stdbool.h>
#include <stdint.h>

#include <cairo.h>

enum { ALIGN_LEFT, ALIGN_CENTER, ALIGN_RIGHT };
enum {
	WEIGHT_MEDIUM    = 500,
	WEIGHT_SEMIBOLD  = 600,
	WEIGHT_BOLD      = 700,
	WEIGHT_EXTRABOLD = 800
};

void draw_font_family_set(const char *family);
void draw_font_family_reset(void);

/* Draw text with its top-left (or top-centre / top-right) at (x, y).
 * Returns the logical width.  If maxw > 0 the text is ellipsized. */
double draw_text(cairo_t *cr, const char *s, double size, int weight,
                 uint32_t rgb, double alpha, double x, double y, int align,
                 double maxw);
double draw_mono(cairo_t *cr, const char *s, double size, int weight,
                 uint32_t rgb, double alpha, double x, double y, int align,
                 double maxw);

/* Vertically centred in [y, y + h]. */
double draw_text_mid(cairo_t *cr, const char *s, double size, int weight,
                     uint32_t rgb, double alpha, double x, double y, double h,
                     int align, double maxw);
double draw_mono_mid(cairo_t *cr, const char *s, double size, int weight,
                     uint32_t rgb, double alpha, double x, double y, double h,
                     int align, double maxw);

double draw_text_width(cairo_t *cr, const char *s, double size, int weight);
double draw_mono_width(cairo_t *cr, const char *s, double size, int weight);

/* Word-wrapped text in a fixed width, ellipsized after max_lines.
 * Returns the height used. */
double draw_text_wrap(cairo_t *cr, const char *s, double size, int weight,
                      uint32_t rgb, double alpha, double x, double y,
                      double width, int max_lines);

/* Rounded rectangle path / fill. */
void draw_round_rect(cairo_t *cr, double x, double y, double w, double h,
                     double r);
void draw_fill_round_rect(cairo_t *cr, double x, double y, double w, double h,
                         double r, uint32_t rgb, double alpha);

/* A hub card: subtle vertical gradient plus a 1.5px frame. */
void draw_card(cairo_t *cr, double x, double y, double w, double h, double r);

/* A recessed well inside a card (jtsettings background tone). */
void draw_well(cairo_t *cr, double x, double y, double w, double h, double r);

/* Slab-style raised box: optional hard offset shadow, fill, border.
 * The face is drawn at (x, y) with the given size; the shadow extends
 * `shadow` pixels past its bottom-right corner. */
void draw_slab(cairo_t *cr, double x, double y, double w, double h, double r,
               uint32_t fill, double border_alpha, int shadow);

/* Thin horizontal rule. */
void draw_rule(cairo_t *cr, double x, double y, double w);

/* Load an image (png/jpg/...) from a path or file:// URL and draw it
 * rounded into the given box.  Returns false when it cannot be loaded. */
bool draw_image_rounded(cairo_t *cr, const char *path_or_url,
                        double x, double y, double w, double h, double r);

#endif
