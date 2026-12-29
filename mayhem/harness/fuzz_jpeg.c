/*
 * JPEG decoder (tjpgd) through hagl's public image loader. hagl_load_image takes a file name,
 * so the input is written to a scratch file under $TMPDIR and decoded onto a 320x240 RGB565 bitmap.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "hagl.h"
#include "hagl/bitmap.h"
#include "hagl/image.h"

#define SURF_W 320
#define SURF_H 240

static hagl_bitmap_t surface;
static uint8_t surface_buf[SURF_W * SURF_H * 2];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const char *dir = getenv("TMPDIR");
    char path[4096];
    snprintf(path, sizeof(path), "%s/hagl-jpeg-XXXXXX", dir && *dir ? dir : "/tmp");
    int fd = mkstemp(path);
    if (fd < 0) {
        return 0;
    }
    size_t off = 0;
    while (off < size) {
        ssize_t w = write(fd, data + off, size - off);
        if (w <= 0) {
            break;
        }
        off += (size_t)w;
    }
    close(fd);

    memset(surface_buf, 0, sizeof(surface_buf));
    hagl_bitmap_init(&surface, SURF_W, SURF_H, 16, surface_buf);
    hagl_load_image(&surface, 0, 0, path);

    unlink(path);
    return 0;
}
