/*
 * Blit and scaled blit with fuzzed geometry and clip window (hagl_blit_xy, hagl_blit_xywh).
 *
 * Input: src w,h (u8, 1..64: a bitmap has pixels) | dst w,h (u8, 1..128) | x,y (i16) | w,h (u16) | shift (u8) | clip flag (u8)
 *        | clip x0,y0,x1,y1 (i16) | source pixels (rest of the input, zero padded).
 * The source buffer is exactly width*height*2 bytes, as hagl_bitmap_init requires.
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "common.h"
#include "hagl.h"
#include "hagl/bitmap.h"
#include "hagl/blit.h"
#include "hagl/clip.h"

static hagl_bitmap_t dst;
static uint8_t dst_buf[128 * 128 * 2];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    reader_t r = {data, size};
    uint8_t sw = 1 + (rd_u8(&r) & 63);
    uint8_t sh = 1 + (rd_u8(&r) & 63);
    uint8_t dw = 1 + (rd_u8(&r) & 127);
    uint8_t dh = 1 + (rd_u8(&r) & 127);
    int16_t x = rd_i16(&r);
    int16_t y = rd_i16(&r);
    uint16_t w = rd_u16(&r);
    uint16_t h = rd_u16(&r);
    uint8_t shift = rd_u8(&r);
    w >>= shift & 7;   /* sizes span 16 bits but small ones are likely: the blit loops w*h pixels */
    h >>= (shift >> 4) & 7;
    uint8_t clip = rd_u8(&r);
    int16_t cx0 = rd_i16(&r), cy0 = rd_i16(&r), cx1 = rd_i16(&r), cy1 = rd_i16(&r);

    size_t nbytes = (size_t)sw * sh * 2;
    uint8_t *pixels = calloc(nbytes ? nbytes : 1, 1);
    memcpy(pixels, r.p, r.n < nbytes ? r.n : nbytes);
    hagl_bitmap_t src;
    hagl_bitmap_init(&src, sw, sh, 16, pixels);

    memset(dst_buf, 0, sizeof(dst_buf));
    hagl_bitmap_init(&dst, dw, dh, 16, dst_buf);
    if (clip & 1) {
        hagl_set_clip(&dst, cx0, cy0, cx1, cy1);
    }

    hagl_blit_xy(&dst, x, y, &src);
    hagl_blit_xywh(&dst, x, y, w, h, &src);

    free(pixels);
    return 0;
}
