/* toplevel.h - track foreign toplevels so the hub can raise an app window
 * that is already open instead of launching a second copy. */
#ifndef JTHUB_TOPLEVEL_H
#define JTHUB_TOPLEVEL_H

#include <stdbool.h>
#include <stdint.h>
#include <wayland-client.h>

/* Bind the foreign-toplevel manager when this registry global is it.
 * Returns true when the global was consumed. */
bool toplevel_registry_global(struct wl_registry *reg, uint32_t name,
                             const char *iface, uint32_t version);

/* The seat used to activate windows.  It may arrive before or after the
 * manager, so hud.c hands it over whenever it is bound. */
void toplevel_set_seat(struct wl_seat *seat);

/* Raise the first toplevel owned by app_id.  Returns false when the app has
 * no window yet, so the caller can launch it. */
bool toplevel_focus(const char *app_id);

#endif
