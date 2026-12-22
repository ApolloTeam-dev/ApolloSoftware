/* scale.h - downscaling of 32 bit X11 frames (SCALEWIDTH / SCALEHEIGHT)
 *
 * Two modes (sent by the client in byte 242 of the first message):
 * SCALE_SMOOTH (0, default): area average (box filter): every output pixel
 *                            is the weighted average of exactly the source
 *                            area it covers => all source pixels count, thin
 *                            lines and text stay visible (slightly soft)
 * SCALE_RAW    (1):          nearest neighbour: sharp, only colors of the
 *                            source, fastest (best for 2:1 and RGB8/RGB9)
 *
 * Integer only, tables are built once per connection (ScalerInit).
 * Pixels are 4 bytes (X11 ZPixmap, 24/32 bit depth): bytes 0-2 are filtered,
 * byte 3 is written as 0.
 */
#ifndef SCALE_H
#define SCALE_H

#include <stdint.h>
#include <stddef.h>

#define SCALE_SMOOTH	0
#define SCALE_RAW		1

struct ScaleAxis {
	uint16_t *start;	/* first source index of each output index */
	uint16_t *weight;	/* taps weights for each output index (they add up to one) */
	uint16_t taps;		/* source pixels per output pixel (same for all) */
};

struct Scaler {
	uint16_t sw, sh, dw, dh;
	uint8_t mode;
	struct ScaleAxis x, y;
	uint32_t *hline;	/* SMOOTH: one source line filtered horizontally (dw * 3) */
	uint32_t *acc;		/* SMOOTH: vertical accumulator (dw * 3) */
};

/* build the tables for sw x sh => dw x dh (dw <= sw, dh <= sh not required)
 * returns 0 on success, -1 (out of memory / invalid size) */
int ScalerInit(struct Scaler *s, uint16_t sw, uint16_t sh, uint16_t dw, uint16_t dh, uint8_t mode);
void ScalerFree(struct Scaler *s);

/* scale src (sstride bytes per line) into dst (dstride bytes per line,
 * only the first dw pixels of each line are written) */
void ScaleFrame(struct Scaler *s, const uint8_t *src, size_t sstride, uint8_t *dst, size_t dstride);

#endif
