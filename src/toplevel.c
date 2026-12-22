/* toplevel.c - track foreign toplevels (zwlr-foreign-toplevel-management)
 * so clicking an app in the hub can focus its running window instead of
 * starting a duplicate.  Mirrors JTLab's focus_app_window() helper. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "toplevel.h"

#include "build/wlr-foreign-toplevel-management-client-protocol.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define MAX_TOPLEVELS 64

typedef struct {
	struct zwlr_foreign_toplevel_handle_v1 *handle;
	char app_id[128];
} Toplevel;

static struct zwlr_foreign_toplevel_manager_v1 *toplevel_mgr;
static struct wl_seat *toplevel_seat;
static Toplevel toplevels[MAX_TOPLEVELS];
static size_t ntoplevels;

static Toplevel *
find_toplevel(struct zwlr_foreign_toplevel_handle_v1 *handle)
{
	for (size_t i = 0; i < ntoplevels; i++)
		if (toplevels[i].handle == handle)
			return &toplevels[i];
	return NULL;
}

static void
handle_title(void *data, struct zwlr_foreign_toplevel_handle_v1 *h,
             const char *title)
{
	(void)data; (void)h; (void)title;
}

static void
handle_app_id(void *data, struct zwlr_foreign_toplevel_handle_v1 *h,
              const char *app_id)
{
	Toplevel *t = find_toplevel(h);

	(void)data;
	if (!t)
		return;
	snprintf(t->app_id, sizeof t->app_id, "%s", app_id ? app_id : "");
}

static void
handle_output_enter(void *data, struct zwlr_foreign_toplevel_handle_v1 *h,
                    struct wl_output *output)
{
	(void)data; (void)h; (void)output;
}

static void
handle_output_leave(void *data, struct zwlr_foreign_toplevel_handle_v1 *h,
                    struct wl_output *output)
{
	(void)data; (void)h; (void)output;
}

static void
handle_state(void *data, struct zwlr_foreign_toplevel_handle_v1 *h,
             struct wl_array *state)
{
	(void)data; (void)h; (void)state;
}

static void
handle_done(void *data, struct zwlr_foreign_toplevel_handle_v1 *h)
{
	(void)data; (void)h;
}

static void
handle_closed(void *data, struct zwlr_foreign_toplevel_handle_v1 *h)
{
	Toplevel *t = find_toplevel(h);

	(void)data;
	if (!t)
		return;
	zwlr_foreign_toplevel_handle_v1_destroy(h);
	*t = toplevels[--ntoplevels];
}

static void
handle_parent(void *data, struct zwlr_foreign_toplevel_handle_v1 *h,
              struct zwlr_foreign_toplevel_handle_v1 *parent)
{
	(void)data; (void)h; (void)parent;
}

static void
handle_pid(void *data, struct zwlr_foreign_toplevel_handle_v1 *h, int32_t pid)
{
	(void)data; (void)h; (void)pid;
}

static const struct zwlr_foreign_toplevel_handle_v1_listener handle_listener = {
	.title = handle_title,
	.app_id = handle_app_id,
	.output_enter = handle_output_enter,
	.output_leave = handle_output_leave,
	.state = handle_state,
	.done = handle_done,
	.closed = handle_closed,
	.parent = handle_parent,
	.pid = handle_pid,
};

static void
manager_toplevel(void *data, struct zwlr_foreign_toplevel_manager_v1 *mgr,
                 struct zwlr_foreign_toplevel_handle_v1 *h)
{
	(void)data; (void)mgr;
	if (!h)
		return;
	if (ntoplevels >= MAX_TOPLEVELS) {
		/* The compositor handed us a handle we cannot track: destroy it
		 * rather than leaking both the client proxy and the server
		 * object. */
		zwlr_foreign_toplevel_handle_v1_destroy(h);
		return;
	}
	memset(&toplevels[ntoplevels], 0, sizeof toplevels[0]);
	toplevels[ntoplevels].handle = h;
	zwlr_foreign_toplevel_handle_v1_add_listener(h, &handle_listener, NULL);
	ntoplevels++;
}

static void
manager_finished(void *data, struct zwlr_foreign_toplevel_manager_v1 *mgr)
{
	(void)data;
	for (size_t i = 0; i < ntoplevels; i++)
		if (toplevels[i].handle)
			zwlr_foreign_toplevel_handle_v1_destroy(
			    toplevels[i].handle);
	ntoplevels = 0;
	zwlr_foreign_toplevel_manager_v1_destroy(mgr);
	if (mgr == toplevel_mgr)
		toplevel_mgr = NULL;
}

static const struct zwlr_foreign_toplevel_manager_v1_listener
manager_listener = {
	.toplevel = manager_toplevel,
	.finished = manager_finished,
};

bool
toplevel_registry_global(struct wl_registry *reg, uint32_t name,
                         const char *iface, uint32_t version)
{
	if (strcmp(iface, zwlr_foreign_toplevel_manager_v1_interface.name))
		return false;
	if (toplevel_mgr)
		return true;
	toplevel_mgr = wl_registry_bind(reg, name,
	    &zwlr_foreign_toplevel_manager_v1_interface,
	    version < 4 ? version : 4);
	if (toplevel_mgr)
		zwlr_foreign_toplevel_manager_v1_add_listener(toplevel_mgr,
		    &manager_listener, NULL);
	return true;
}

void
toplevel_set_seat(struct wl_seat *seat)
{
	toplevel_seat = seat;
}

bool
toplevel_focus(const char *app_id)
{
	if (!app_id)
		return false;
	for (size_t i = 0; i < ntoplevels; i++) {
		if (!toplevels[i].handle || !toplevels[i].app_id[0] ||
		    strcasecmp(toplevels[i].app_id, app_id))
			continue;
		if (toplevel_seat)
			zwlr_foreign_toplevel_handle_v1_activate(
			    toplevels[i].handle, toplevel_seat);
		return true;
	}
	return false;
}
