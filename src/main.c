/* main.c - entry point */
#include "hud.h"
#include "overview.h"
#include "theme.h"
#include "config.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void
shutdown(HUD *h)
{
	if (h->frame_cb)
		wl_callback_destroy(h->frame_cb);

	for (size_t i = 0; i < h->nmod; i++) {
		if (h->mod[i]->fini)
			h->mod[i]->fini(h->mod[i]); /* frees m->priv */
		free(h->mod[i]);                 /* the Module wrapper */
	}

	if (h->cr)
		cairo_destroy(h->cr);
	if (h->cbuf)
		cairo_surface_destroy(h->cbuf);
	buffer_destroy(&h->bufs[0]);
	buffer_destroy(&h->bufs[1]);
	free(h->mod);

	theme_fini();
	if (h->dpy)
		wl_display_disconnect(h->dpy);
}

int
main(int argc, char **argv)
{
	HUD h = { 0 };

	for (int i = 1; i < argc; i++) {
		if (strcmp(argv[i], "--scale") == 0 && i + 1 < argc) {
			overview_set_scale(atof(argv[++i]));
		}
	}

	theme_init();
	if (!hud_new(&h))
		return 1;
	hud_init_modules(&h);
	hud_layout(&h);
	hud_run(&h);
	shutdown(&h);
	return 0;
}
