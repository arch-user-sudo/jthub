/* data.h - everything the hub reads from the live system. */
#ifndef DATA_H
#define DATA_H

#include "hub.h"

void data_init(void);
void data_fini(void);

/* Transport control for the current MPRIS player. */
enum { MEDIA_PREV, MEDIA_PLAYPAUSE, MEDIA_NEXT };
void data_media_action(int action);

/* Refresh every datum according to its own cadence.  Call once per tick. */
void data_update(HubState *s, unsigned long long now_ms);

#endif
