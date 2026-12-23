/* overview.h - the fixed-size hub overview scene. */
#ifndef JTHUB_OVERVIEW_H
#define JTHUB_OVERVIEW_H

#include "hub.h"

#include <cairo.h>

/* Design size of the scene (the hub content without its outer shell). */
#define OVERVIEW_W 1012
#define OVERVIEW_H 488

/* Button-like elements that react to the pointer. */
enum {
	OV_ITEM_PROFILE_THEME,
	OV_ITEM_PROFILE_SHOT,
	OV_ITEM_PROFILE_LOCK,
	OV_ITEM_APP0,
	OV_ITEM_APP1,
	OV_ITEM_APP2,
	OV_ITEM_APP3,
	OV_ITEM_APP4,
	OV_ITEM_APP5,
	OV_ITEM_MEDIA_PREV,
	OV_ITEM_MEDIA_PLAY,
	OV_ITEM_MEDIA_NEXT,
	OV_ITEM_LINK0,
	OV_ITEM_LINK1,
	OV_ITEM_LINK2,
	OV_ITEM_LINK3,
	OV_ITEM_LINK4,
	OV_ITEM_LINK5,
	OV_ITEM_COUNT
};

#define OV_ITEM_APP(i)  (OV_ITEM_APP0 + (i))
#define OV_ITEM_LINK(i) (OV_ITEM_LINK0 + (i))

/* The hub is centred on the surface; the rest is dimmed backdrop. */
void overview_origin(int surface_w, int surface_h, int *ox, int *oy);

/* Requested scale of the cards (default 1).  The scene is drawn at this
 * scale, or smaller when it would not fit the surface. */
void overview_set_scale(double scale);

/* Draw the whole scene (backdrop + cards) on a surface_w x surface_h surface. */
void overview_draw(cairo_t *cr, HubState *s, int surface_w, int surface_h);

/* Item under (x, y), or -1. */
int  overview_item_hit(double x, double y, int surface_w, int surface_h);

/* True when (x, y) is inside the hub's card grid. */
bool overview_contains(double x, double y, int surface_w, int surface_h);

/* Highlight one item (-1 clears). */
void overview_item_hover(int id);

/* Run the item's action. */
void overview_item_click(int id);

#endif
