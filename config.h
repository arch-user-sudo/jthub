/* config.def.h - jthub compile-time configuration (dwl-style)
 *
 * Copy to config.h to customise; config.h is generated automatically
 * from this file on the first `make` if it does not already exist.
 */
#ifndef CONFIG_H
#define CONFIG_H

#include "src/core.h"

/* ===================================================================
 * Overview geometry
 *
 * The hub is a fixed, non-resizable scene: the Slab Hub Overview is
 * 1012x488 logical pixels (just the cards, without the old outer shell).
 * It is centred on the layer and never reflows or scales.
 * =================================================================== */
static const int overview_w = 1012;
static const int overview_h = 488;

/* Fallback interface font.  /etc/jt/fonts.conf (shared with jtsettings)
 * overrides it at runtime. */
static const char font_family[] = "Monospace";

/* ===================================================================
 * Module schedule
 * =================================================================== */
Module *hub_new(void);

static const ModuleSpec modules[] = {
	/*   name    label   interval_ms  spawn   */
	{  "hub",   NULL,      1000,     hub_new },
};

#define NUM_MODULES (sizeof modules / sizeof modules[0])

#endif
