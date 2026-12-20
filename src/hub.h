/* hub.h - the overview's shared scene state. */
#ifndef HUB_H
#define HUB_H

#include "core.h"

#define HUB_WX_DAYS 5

typedef struct {
	char name[8];      /* day abbreviation, from JTLab's forecast */
	char cond[16];     /* condition key: clear, partly, rain, ... */
	double tmax, tmin;
	int rain;          /* precipitation probability, -1 when unknown */
} HubWxDay;

typedef struct {
	/* clock / date */
	int  hour, minute;
	char weekday[24];
	char date_short[24];

	/* identity (profile card) */
	char user[64];
	char full_name[96];
	char host[64];
	char avatar[512];

	/* meters */
	int cpu, ram, disk;

	/* weather, read from JTLab's shared cache */
	int  wvalid;
	int  wtemp, whigh, wlow, whum, wwind;
	char wcond[48];              /* display label */
	char wicon[24];              /* condition key */
	char wcity[64];
	char wunits[2];              /* "C" or "F" */
	int  wxndays;
	HubWxDay wxday[HUB_WX_DAYS];

	/* now playing (MPRIS) */
	int  has_player, playing, has_track;
	char mtitle[256];
	char martist[256];
	char malbum[256];
	char marturl[512];
	double mpos_us, mlen_us, mrate;
	unsigned long long mpos_ms;

	/* volume / brightness */
	int vol, vol_avail, muted;
	int bright, bright_avail;
} HubState;

Module *hub_new(void);

#endif
