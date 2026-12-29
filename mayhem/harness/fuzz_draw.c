/*
 * Drawing primitives and clipping on a 320x240 RGB565 bitmap. The input is a sequence of
 * operations: an opcode byte followed by int16 arguments (zero and negative radii and
 * off-screen coordinates included). Polygons take at most 8 vertices.
 */
#include <stdint.h>
#include <string.h>

#include "common.h"
#include "hagl.h"
#include "hagl/bitmap.h"
#include "hagl/circle.h"
#include "hagl/clip.h"
#include "hagl/ellipse.h"
#include "hagl/hline.h"
#include "hagl/line.h"
#include "hagl/pixel.h"
#include "hagl/polygon.h"
#include "hagl/rectangle.h"
#include "hagl/triangle.h"
#include "hagl/vline.h"

#define SURF_W 320
#define SURF_H 240
#define MAX_OPS 32

static hagl_bitmap_t surface;
static uint8_t surface_buf[SURF_W * SURF_H * 2];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    reader_t r = {data, size};
    int16_t v[16];

    memset(surface_buf, 0, sizeof(surface_buf));
    hagl_bitmap_init(&surface, SURF_W, SURF_H, 16, surface_buf);

    for (int ops = 0; r.n > 0 && ops < MAX_OPS; ops++) {
        uint8_t op = rd_u8(&r) % 18;
        hagl_color_t color = rd_u16(&r);
        for (int i = 0; i < 8; i++) {
            v[i] = rd_i16(&r);
        }
        switch (op) {
        case 0: hagl_draw_ellipse(&surface, v[0], v[1], v[2], v[3], color); break;
        case 1: hagl_fill_ellipse(&surface, v[0], v[1], v[2], v[3], color); break;
        case 2: hagl_draw_circle(&surface, v[0], v[1], v[2], color); break;
        case 3: hagl_fill_circle(&surface, v[0], v[1], v[2], color); break;
        case 4: hagl_draw_line(&surface, v[0], v[1], v[2], v[3], color); break;
        case 5: hagl_draw_hline_xyw(&surface, v[0], v[1], (uint16_t)v[2], color); break;
        case 6: hagl_draw_vline_xyh(&surface, v[0], v[1], (uint16_t)v[2], color); break;
        case 7: hagl_draw_rectangle_xyxy(&surface, v[0], v[1], v[2], v[3], color); break;
        case 8: hagl_fill_rectangle_xyxy(&surface, v[0], v[1], v[2], v[3], color); break;
        case 9: hagl_draw_triangle(&surface, v[0], v[1], v[2], v[3], v[4], v[5], color); break;
        case 10: hagl_fill_triangle(&surface, v[0], v[1], v[2], v[3], v[4], v[5], color); break;
        case 11:
        case 12: {
            int16_t amount = (uint16_t)v[0] % 9;
            int16_t pts[16];
            for (int i = 0; i < 16; i++) {
                pts[i] = rd_i16(&r);
            }
            if (11 == op) {
                hagl_draw_polygon(&surface, amount, pts, color);
            } else {
                hagl_fill_polygon(&surface, amount, pts, color);
            }
            break;
        }
        case 13: hagl_set_clip(&surface, v[0], v[1], v[2], v[3]); break;
        case 14: hagl_draw_rounded_rectangle_xyxy(&surface, v[0], v[1], v[2], v[3], v[4], color); break;
        case 15: hagl_fill_rounded_rectangle_xyxy(&surface, v[0], v[1], v[2], v[3], v[4], color); break;
        case 16: hagl_put_pixel(&surface, v[0], v[1], color); break;
        default: (void)hagl_get_pixel(&surface, v[0], v[1]); break;
        }
    }
    return 0;
}
