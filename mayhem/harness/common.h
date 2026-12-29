/* Shared helpers for the hagl harnesses: a bounds-checked little-endian reader over the fuzz input. */
#ifndef MAYHEM_COMMON_H
#define MAYHEM_COMMON_H
#include <stddef.h>
#include <stdint.h>

typedef struct {
    const uint8_t *p;
    size_t n;
} reader_t;

static inline uint8_t rd_u8(reader_t *r) {
    uint8_t v = 0;
    if (r->n) {
        v = *r->p++;
        r->n--;
    }
    return v;
}

static inline uint16_t rd_u16(reader_t *r) {
    uint16_t lo = rd_u8(r);
    uint16_t hi = rd_u8(r);
    return (uint16_t)(lo | (hi << 8));
}

static inline int16_t rd_i16(reader_t *r) { return (int16_t)rd_u16(r); }

#endif
