/* theme.h - jtsettings-derived palette, live accent / rainbow state,
 * control socket and interface font. */
#ifndef THEME_H
#define THEME_H

#include <stdbool.h>
#include <stdint.h>

/* Fixed jtsettings palette (its dark scheme).  Every other surface colour
 * in the hub is derived from these plus the live accent below. */
#define C_BG        0x030303
#define C_BG_TOP    0x070708
#define C_SIDEBAR   0x060607
#define C_FG        0xFFFFFF
#define C_DIM       0x8C8C8C
#define C_FAINT     0x5C5C5C
#define C_BORDER    0x404040
#define C_CARD      0x0F1011
#define C_CARD_TOP  0x131416
#define C_TRACK     0x1A1A1C
#define C_GREEN     0x66B366

/* The accent can be replaced at launch or live through the control socket.
 * These aliases keep the drawing code unchanged, exactly like jtsettings. */
extern unsigned accent_rgb;
extern unsigned accent_hi_rgb;
extern unsigned accent_lo_rgb;
extern unsigned on_accent_rgb;
extern int rainbow_mode;

#define C_ACCENT    accent_rgb
#define C_ACCENT_HI accent_hi_rgb
#define C_ACCENT_LO accent_lo_rgb
#define C_ON_ACCENT on_accent_rgb

/* Linear blend between two 0xRRGGBB colours. */
uint32_t theme_mix(uint32_t rgb, uint32_t toward, double amount);

/* Decorative tint roles.  Everything accent-ish follows the live accent so
 * "jthubctl accent" and rainbow mode recolour the whole hub; the success
 * green stays stable. */
enum {
	TINT_ACCENT,
	TINT_ACCENT_HI,
	TINT_ACCENT_LO,
	TINT_GREEN,
	TINT_NEUTRAL,
	TINT_FAINT,
	TINT_SOFT,
	TINT_COUNT
};
uint32_t theme_tint(int which);

/* Load /etc/jt/accent.conf, /etc/jt/rainbow.conf and /etc/jt/fonts.conf. */
void theme_init(void);

/* Open $XDG_RUNTIME_DIR/jthub-ctl.sock.  Returns false when the socket
 * cannot be created; the hub still runs without live updates. */
bool theme_ctl_start(void);

void theme_fini(void);

/* Advance the rainbow cycle and follow /etc/jt/accent.conf.  Returns true
 * when the palette changed and the caller should repaint. */
bool theme_tick(double now);

/* One-shot: a "quit" command arrived on the control socket. */
bool theme_quit_requested(void);

/* Flip rainbow mode from inside the hub (the profile theme button). */
void theme_rainbow_toggle(void);

const char *theme_font_family(void);

/* Live control socket, integrated into the HUD poll loop. */
int  theme_ctl_fd(void);
int  theme_ctl_client_fd(void);
void theme_ctl_accept(void);
bool theme_ctl_read(void);

#endif
