/* lowres.h - a lower resolution while an Amiga is connected (lowres.c) */
#ifndef LOWRES_H
#define LOWRES_H

void LowResSetup(const char *opt);	/* at the start: NULL/"ask", "no", "yes" or "WxH" */
int  LowResSwitch(void);			/* a client connects: 1 = switched, restart */
int  LowResPending(void);			/* switched, the client has not come back yet */
int  LowResWait(int socket, int secs);	/* 1 = no client came back: restored, restart */
void LowResRestore(void);			/* the session ended / the server stops */

#endif
