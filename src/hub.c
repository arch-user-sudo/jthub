/* hub.c - the overview module: owns the scene state, polls the system and
 * paints the whole hub. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "hub.h"
#include "config.h"
#include "data.h"
#include "overview.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct {
	HubState state;
} HubPriv;

static unsigned long long
mono_ms(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (unsigned long long)ts.tv_sec * 1000 +
	       (unsigned long long)ts.tv_nsec / 1000000;
}

static bool
hub_init(Module *m)
{
	HubPriv *p = m->priv = calloc(1, sizeof *p);

	if (!p)
		return false;
	data_init();
	return true;
}

static bool
hub_update(Module *m)
{
	HubPriv *p = m->priv;

	data_update(&p->state, mono_ms());
	/* The clock ticks every second, so a redraw per update keeps the
	 * scene honest without tracking individual fields. */
	return true;
}

static void
hub_draw(Module *m, cairo_t *cr)
{
	HubPriv *p = m->priv;

	/* The region is reused between frames: clear it first. */
	cairo_save(cr);
	cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
	cairo_paint(cr);
	cairo_restore(cr);

	overview_draw(cr, &p->state, m->region.w, m->region.h);
}

static void
hub_fini(Module *m)
{
	data_fini();
	free(m->priv);
}

Module *
hub_new(void)
{
	Module *m = calloc(1, sizeof *m);

	if (!m)
		return NULL;
	m->init = hub_init;
	m->update = hub_update;
	m->draw = hub_draw;
	m->fini = hub_fini;
	return m;
}
