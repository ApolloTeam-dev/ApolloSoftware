/* scale.c - downscaling of 32 bit X11 frames (see scale.h)
 *
 * SMOOTH (area average): along one axis the source pixel i covers
 * [i*dn, (i+1)*dn) and the output pixel o covers [o*sn, (o+1)*sn) (sn/dn =
 * source/output length, both in the same units). The weight of a source
 * pixel is its overlap with the output pixel. The weights are rounded on the
 * running sum, so the taps of each output pixel add up to exactly
 * SCALE_ONE_X/Y (flat areas keep their exact color).
 * All output pixels of an axis use the same number of taps (unused ones have
 * weight 0): the inner loop has a fixed length (no branch mispredictions).
 * Separable: each source line is filtered horizontally once (hline), the
 * filtered lines are added up vertically (acc).
 *
 * Fixed point: horizontal weights 12 bit, vertical weights 14 bit,
 * hline = color * 2^8, acc = color * 2^22 (max 255 << 22 < 2^30 => uint32_t
 * is enough). The horizontal pass multiplies all 3 channels at once: they
 * sit in 21 bit lanes of one uint64_t (max 255 * 2^12 < 2^20, no carry).
 *
 * RAW (nearest neighbour): the source pixel under the center of the output
 * pixel.
 */
#include <stdlib.h>
#include <string.h>
#include "scale.h"

#define SCALE_ONE_X	(1 << 12)		/* sum of the horizontal weights */
#define SCALE_ONE_Y	(1 << 14)		/* sum of the vertical weights */
#define LANE_MASK	((1u << 21) - 1)

static void FreeAxis(struct ScaleAxis *a)
{
	free(a->start);
	free(a->weight);
	memset(a, 0, sizeof(*a));
}

/* sn source pixels => dn output pixels, weights add up to one */
static int InitAxis(struct ScaleAxis *a, uint32_t sn, uint32_t dn, uint8_t mode, uint32_t one)
{
	uint32_t o, i, taps = 1;

	if (mode == SCALE_SMOOTH)
		for (o = 0; o < dn; o++)
		{
			uint32_t n = (uint32_t)((((uint64_t)o + 1) * sn - 1) / dn - ((uint64_t)o * sn) / dn + 1);
			if (n > taps) taps = n;
		}
	a->taps = (uint16_t)taps;
	a->start = malloc(dn * sizeof(*a->start));
	a->weight = calloc((size_t)dn * taps, sizeof(*a->weight));
	if (!a->start || !a->weight) return -1;

	for (o = 0; o < dn; o++)
	{
		uint16_t *w = a->weight + (size_t)o * taps;
		if (mode == SCALE_RAW)
		{
			a->start[o] = (uint16_t)(((uint64_t)(2 * o + 1) * sn) / (2 * (uint64_t)dn));
			w[0] = (uint16_t)one;
			continue;
		}
		uint64_t b0 = (uint64_t)o * sn, b1 = b0 + sn;	/* covered area */
		uint32_t i0 = (uint32_t)(b0 / dn), i1 = (uint32_t)((b1 - 1) / dn);
		/* the taps must stay inside the line: at the end start earlier
		 * (the extra taps in front get weight 0) */
		uint32_t st = (i0 + taps > sn) ? sn - taps : i0;
		uint64_t cum = 0;
		uint32_t wsum = 0;
		a->start[o] = (uint16_t)st;
		for (i = i0; i <= i1; i++)
		{
			uint64_t p0 = (uint64_t)i * dn, p1 = p0 + dn;
			if (p0 < b0) p0 = b0;
			if (p1 > b1) p1 = b1;
			cum += p1 - p0;
			uint32_t v = (uint32_t)((cum * one + sn / 2) / sn);
			w[i - st] = (uint16_t)(v - wsum);
			wsum = v;
		}
	}
	return 0;
}

void ScalerFree(struct Scaler *s)
{
	FreeAxis(&s->x);
	FreeAxis(&s->y);
	free(s->hline);
	free(s->acc);
	s->hline = s->acc = NULL;
}

int ScalerInit(struct Scaler *s, uint16_t sw, uint16_t sh, uint16_t dw, uint16_t dh, uint8_t mode)
{
	ScalerFree(s);
	memset(s, 0, sizeof(*s));
	if (!sw || !sh || !dw || !dh) return -1;
	s->sw = sw; s->sh = sh; s->dw = dw; s->dh = dh;
	s->mode = (mode == SCALE_RAW) ? SCALE_RAW : SCALE_SMOOTH;
	if (InitAxis(&s->x, sw, dw, s->mode, SCALE_ONE_X) || InitAxis(&s->y, sh, dh, s->mode, SCALE_ONE_Y)) goto fail;
	if (s->mode == SCALE_SMOOTH)
	{
		s->hline = malloc((size_t)dw * 3 * sizeof(*s->hline));
		s->acc = malloc((size_t)dw * 3 * sizeof(*s->acc));
		if (!s->hline || !s->acc) goto fail;
	}
	return 0;
fail:
	ScalerFree(s);
	return -1;
}

/* one source line => hline (color * 2^8, 3 values per pixel)
 * inline with a constant taps: the compiler unrolls the inner loop */
static inline __attribute__((always_inline))
void FilterLineN(const struct Scaler *s, const uint8_t *line, uint32_t *hl, const uint32_t taps)
{
	const uint16_t *st = s->x.start;
	const uint16_t *w = s->x.weight;
	for (uint32_t o = 0; o < s->dw; o++, w += taps, hl += 3)
	{
		const uint8_t *p = line + (size_t)st[o] * 4;
		uint64_t c = 0;
		for (uint32_t t = 0; t < taps; t++, p += 4)
			c += ((uint64_t)p[0] | ((uint64_t)p[1] << 21) | ((uint64_t)p[2] << 42)) * w[t];
		/* color * 2^12 => color * 2^8 */
		hl[0] = (((uint32_t)c & LANE_MASK) + 8) >> 4;
		hl[1] = (((uint32_t)(c >> 21) & LANE_MASK) + 8) >> 4;
		hl[2] = (((uint32_t)(c >> 42) & LANE_MASK) + 8) >> 4;
	}
}

static void FilterLine(const struct Scaler *s, const uint8_t *line, uint32_t *hl)
{
	switch (s->x.taps)
	{
		case 1: FilterLineN(s, line, hl, 1); break;
		case 2: FilterLineN(s, line, hl, 2); break;
		case 3: FilterLineN(s, line, hl, 3); break;
		case 4: FilterLineN(s, line, hl, 4); break;
		case 5: FilterLineN(s, line, hl, 5); break;
		default: FilterLineN(s, line, hl, s->x.taps); break;
	}
}

static void ScaleRaw(const struct Scaler *s, const uint8_t *src, size_t sstride, uint8_t *dst, size_t dstride)
{
	const uint16_t *xs = s->x.start;
	for (uint32_t oy = 0; oy < s->dh; oy++)
	{
		const uint32_t *sl = (const uint32_t *)(src + (size_t)s->y.start[oy] * sstride);
		uint32_t *dl = (uint32_t *)(dst + (size_t)oy * dstride);
		for (uint32_t ox = 0; ox < s->dw; ox++) dl[ox] = sl[xs[ox]];
	}
}

static void ScaleSmooth(struct Scaler *s, const uint8_t *src, size_t sstride, uint8_t *dst, size_t dstride)
{
	const struct ScaleAxis *a = &s->y;
	const uint32_t n3 = (uint32_t)s->dw * 3;
	uint32_t *restrict ac = s->acc;
	const uint32_t *restrict hl = s->hline;
	int32_t cached = -1;		/* source line in hline */

	for (uint32_t oy = 0; oy < s->dh; oy++)
	{
		const uint16_t *w = a->weight + (size_t)oy * a->taps;
		uint32_t j = a->start[oy];
		memset(ac, 0, n3 * sizeof(*ac));
		for (uint32_t t = 0; t < a->taps; t++, j++)
		{
			const uint32_t wy = w[t];
			if (!wy) continue;
			if ((int32_t)j != cached)
			{
				FilterLine(s, src + (size_t)j * sstride, s->hline);
				cached = (int32_t)j;
			}
			for (uint32_t k = 0; k < n3; k++) ac[k] += hl[k] * wy;
		}
		uint8_t *d = dst + (size_t)oy * dstride;
		const uint32_t *c = ac;
		for (uint32_t ox = 0; ox < s->dw; ox++, c += 3, d += 4)
		{
			d[0] = (uint8_t)((c[0] + (1u << 21)) >> 22);
			d[1] = (uint8_t)((c[1] + (1u << 21)) >> 22);
			d[2] = (uint8_t)((c[2] + (1u << 21)) >> 22);
			d[3] = 0;
		}
	}
}

void ScaleFrame(struct Scaler *s, const uint8_t *src, size_t sstride, uint8_t *dst, size_t dstride)
{
	if (!s->x.start) return;			/* not initialised */
	if (s->mode == SCALE_RAW) ScaleRaw(s, src, sstride, dst, dstride);
	else ScaleSmooth(s, src, sstride, dst, dstride);
}
