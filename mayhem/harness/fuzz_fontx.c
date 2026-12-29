/*
 * FONTX font parser and glyph renderer: fontx_meta, fontx_glyph, hagl_get_glyph,
 * hagl_put_char and hagl_put_text over a font supplied by the fuzzer.
 *
 * Input layout: code (u32 LE) | x (i16) | y (i16) | FONTX font image.
 *
 * fontx_meta/fontx_glyph take no length: the contract (ChaN's FONTX spec, fontx.h) is that the
 * pointer addresses a complete font image, whose size the header determines. So an input that is
 * shorter than its own header says is not a font and is rejected with -1; everything the parser
 * does with a complete image is fuzzed. The font sits in an exactly sized heap block so ASan
 * sees any read past it. hagl.h says fonts bigger than 6x9 need HAGL_CHAR_BUFFER_SIZE defined;
 * build.sh defines it for the largest FONTX glyph (255x255 at 16 bit).
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "common.h"
#include "fontx.h"
#include "hagl.h"
#include "hagl/bitmap.h"
#include "hagl/char.h"

#define PREFIX 8
#define SURF_W 64
#define SURF_H 64

static hagl_bitmap_t surface;
static uint8_t surface_buf[SURF_W * SURF_H * 2];
static uint8_t glyph_buf[255 * 255 * 2];

/* Bytes a FONTX image occupies, per its own header; 0 if the header is inconsistent. */
static uint64_t fontx_image_size(const uint8_t *f, size_t n) {
    if (n < FONTX_BLOCK_TABLE_START) {
        return 0;
    }
    uint64_t pitch = (f[FONTX_WIDTH] + 7u) / 8u;
    uint64_t glyph = pitch * f[FONTX_HEIGHT];
    if (FONTX_TYPE_SBCS == f[FONTX_TYPE]) {
        return FONTX_GLYPH_DATA_START + 256u * glyph;
    }
    uint64_t bc = f[FONTX_BLOCK_TABLE_SIZE];
    uint64_t total = FONTX_BLOCK_TABLE_START + 4u * bc;
    if (n < total) {
        return 0;
    }
    uint64_t codes = 0;
    for (uint64_t i = 0; i < bc; i++) {
        const uint8_t *b = f + FONTX_BLOCK_TABLE_START + 4 * i;
        uint32_t sb = b[0] + b[1] * 0x100u;
        uint32_t eb = b[2] + b[3] * 0x100u;
        if (eb < sb) {
            return 0;
        }
        codes += eb - sb + 1u;
    }
    return total + codes * glyph;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < PREFIX + FONTX_BLOCK_TABLE_START) {
        return -1;
    }
    reader_t r = {data, size};
    /* hagl_put_char documents `code` as a unicode code point: map the 32 input bits into 0..0x10FFFF
     * (a negative wchar_t is not a code point; fontx_glyph's SBCS path would index before the font). */
    uint32_t code = (rd_u16(&r) | ((uint32_t)rd_u16(&r) << 16)) % 0x110000u;
    int16_t x = rd_i16(&r);
    int16_t y = rd_i16(&r);

    if (fontx_image_size(r.p, r.n) > r.n || 0 == fontx_image_size(r.p, r.n)) {
        return -1;
    }
    uint8_t *font = malloc(r.n);
    memcpy(font, r.p, r.n);

    memset(surface_buf, 0, sizeof(surface_buf));
    hagl_bitmap_init(&surface, SURF_W, SURF_H, 16, surface_buf);

    fontx_meta_t meta;
    fontx_meta(&meta, font);
    fontx_glyph_t glyph;
    fontx_glyph(&glyph, (wchar_t)code, font);

    hagl_put_char(&surface, (wchar_t)code, x, y, 0xFFFF, font);

    hagl_bitmap_t bmp;
    memset(&bmp, 0, sizeof(bmp));
    bmp.buffer = glyph_buf;
    hagl_get_glyph(&surface, (wchar_t)code, 0xFFFF, &bmp, font);

    wchar_t text[4] = {(wchar_t)code, L'\n', (wchar_t)(code >> 8), 0};
    hagl_put_text(&surface, text, x, y, 0xFFFF, font);

    free(font);
    return 0;
}
