/* avnc_proto_version.h - version check between ApolloVNCClient and ApolloVNCServer
 *
 * The connection header has two words that the clients never used (mx, my:
 * the server's mouse position). Since 27.01 A17 the server sends there
 *   mx = AVNC_VERSION_MAGIC
 *   my = its version, coded in 16 bits by AvncVersionCode()
 * A client finds out like this whether the server has the same version
 * (an older server sends a mouse position, never the magic value). Older
 * clients ignore both words.
 */
#ifndef AVNC_PROTO_VERSION_H
#define AVNC_PROTO_VERSION_H

#include <stdio.h>
#include "version.h"

#define AVNC_VERSION_MAGIC	0xA5C3		/* no mouse position: > 32767 */

/* "27.01 A16" -> year - 26 (4 bits), month (4), type A/B/R (2), number (6) */
static inline unsigned short AvncVersionCode(void)
{
	const char *v = APOLLOVNC_VERSION;
	unsigned yy = (v[0] - '0') * 10 + (v[1] - '0');
	unsigned mm = (v[3] - '0') * 10 + (v[4] - '0');
	unsigned t = (v[6] == 'A') ? 0 : (v[6] == 'B') ? 1 : 2;
	unsigned n = 0;
	const char *p;

	for (p = v + 7; (*p >= '0') && (*p <= '9'); p++) n = n * 10 + (*p - '0');
	return (unsigned short)((((yy - 26) & 15) << 12) | ((mm & 15) << 8) | (t << 6) | (n & 63));
}

/* the code back as text ("27.01 A16"), out: at least 16 bytes */
static inline void AvncVersionText(unsigned short c, char *out)
{
	sprintf(out, "%02u.%02u %c%u", 26 + (c >> 12), (c >> 8) & 15, "ABR?"[(c >> 6) & 3], c & 63);
}

#endif
