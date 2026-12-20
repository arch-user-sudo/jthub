/* test_draw.c - headless render to PNG (no compositor required).
 * Build: make testdraw && ./build/testdraw
 * Produces /tmp/hudtest.png with the hub centred on a desktop-like
 * backdrop so contrast and spacing can be inspected without a session.
 */
#include "hud.h"
#include "theme.h"
#include "overview.h"
#include "config.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TEST_W 1280
#define TEST_H 720

int
main(void)
{
	HUD h = { 0 };
	size_t i;

	memset(&h, 0, sizeof h);
	h.running = true;

	theme_init();
	hud_init_modules(&h);
	if (h.nmod == 0) {
		fprintf(stderr, "testdraw: no modules\n");
		return 1;
	}

	h.width  = TEST_W;
	h.height = TEST_H;

	h.cbuf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32,
	                                     TEST_W, TEST_H);
	if (cairo_surface_status(h.cbuf) != CAIRO_STATUS_SUCCESS) {
		fprintf(stderr, "testdraw: cairo surface create failed\n");
		return 1;
	}
	h.cr = cairo_create(h.cbuf);

	hud_layout(&h);

	/* desktop-like backdrop */
	{
		cairo_pattern_t *pat = cairo_pattern_create_linear(0, 0, 0, TEST_H);

		cairo_pattern_add_color_stop_rgb(pat, 0.0, 0.13, 0.15, 0.18);
		cairo_pattern_add_color_stop_rgb(pat, 1.0, 0.05, 0.06, 0.08);
		cairo_set_source(h.cr, pat);
		cairo_paint(h.cr);
		cairo_pattern_destroy(pat);
	}

	/* first snapshot (simulates the first scheduler tick) */
	for (i = 0; i < h.nmod; i++)
		h.mod[i]->update(h.mod[i]);

	/* optional hover preview for eyeballing the pointer states */
	{
		const char *hv = getenv("JTHUB_TEST_HOVER");

		if (hv)
			overview_item_hover(atoi(hv));
	}

	/* force everything dirty for the single frame */
	for (i = 0; i < h.nmod; i++)
		h.mod[i]->dirty = true;

	hud_render(&h);

	if (cairo_surface_write_to_png(h.cbuf, "/tmp/hudtest.png") !=
	    CAIRO_STATUS_SUCCESS) {
		fprintf(stderr, "testdraw: PNG write failed\n");
		return 1;
	}

	/* cleanup */
	for (i = 0; i < h.nmod; i++) {
		if (h.mod[i]->fini)
			h.mod[i]->fini(h.mod[i]);
		free(h.mod[i]);
	}
	free(h.mod);
	if (h.cr)
		cairo_destroy(h.cr);
	if (h.cbuf)
		cairo_surface_destroy(h.cbuf);
	theme_fini();

	printf("wrote /tmp/hudtest.png (%dx%d)\n", TEST_W, TEST_H);
	return 0;
}
