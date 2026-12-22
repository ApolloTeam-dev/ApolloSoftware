
#ifndef NRLE_H
#define NRLE_H

#include <stdint.h>

uint32_t onsrle(uint8_t *s1, uint8_t *s2, uint8_t *m3, uint8_t *d4, int n);

uint32_t encode_value(unsigned char* d, int value);
uint32_t decode_value(unsigned char *s, uint32_t *v);
uint32_t nsrle(char *s1, char *s2, char *m3, char *d4, int n);
uint32_t nsrld(char *s1, char *d2, int n, int max);

/* Range of the decoded data that a compressed frame changes (everything
 * that is not a "skip" run), folded into planes of plane bytes.
 * Returns 0 and *lo = *hi = 0 if nothing changed, else 1 with
 * [*lo, *hi) = changed range inside a plane (a run that crosses the
 * end of a plane gives the whole plane). */
uint32_t nrle_dirty(const char *s1, int n, uint32_t max, uint32_t plane, uint32_t *lo, uint32_t *hi);

/* 1 = the compressed frame changes something (= the result of nrle_dirty(), but
 * much faster: it stops at the first change) */
uint32_t nrle_changed(const char *s1, int n, uint32_t max);

#endif /* NRLE_H */

