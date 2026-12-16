#include <stdint.h>
#include "block_edition.h"

#include "block_io.h"
#include "block_words.h"
#include "hooks_r6_g3.h"

/* Bitmap fonts (segment 3587). */

static void put16(uint8_t *p, uint16_t at, uint16_t value)
{
    p[at] = (uint8_t)value;
    p[at + 1u] = (uint8_t)(value >> 8);
}

/* 3587:000a. Fill in a 24-byte font descriptor in the caller's storage (cleared; `storage_offset` non-zero) or a new
   calloc'd one (flag 1 owned; failure reports 86ceh and returns 0): +0 the picture, +2 the source rectangle (4 words),
   +0xa and +0xc, +0xe, +0x10, +0x12 the metrics, +0x14 flags (or-ed with `flags`), +0x16. Returns its near offset. */
uint16_t w1_initialize_bitmap_font_descriptor(uint8_t *storage, uint16_t storage_offset, uint16_t picture,
                                              const uint8_t *rectangle, uint16_t value4, uint16_t value5,
                                              uint16_t value6, uint16_t value7, uint16_t value8, uint16_t flags,
                                              uint16_t value10)
{
    uint8_t *descriptor = storage;
    uint16_t i;

    if (storage_offset == 0) {
        storage_offset = W1C_CALL(w1c_calloc_g3)(1, 0x18);
        if (storage_offset == 0) {
            W1C_CALL(w1c_diagnostic_g3)(W1C_ADDR(0x86ceu, 0x7b9cu));
            return 0;
        }
        descriptor = (uint8_t *)w1_near_pointer(storage_offset);
        put16(descriptor, 0x14, 1);
    } else {
        for (i = 0; i < 0x18u; ++i) {
            descriptor[i] = 0;
        }
    }
    put16(descriptor, 0x14, (uint16_t)(((uint16_t)descriptor[0x14] | ((uint16_t)descriptor[0x15] << 8)) | flags));
    put16(descriptor, 0, picture);
    put16(descriptor, 0xe, value6);
    put16(descriptor, 0x10, value7);
    put16(descriptor, 0x12, value8);
    put16(descriptor, 0xa, value4);
    put16(descriptor, 0xc, value5);
    put16(descriptor, 0x16, value10);
    for (i = 0; i < 8u; ++i) {
        descriptor[2u + i] = rectangle[i];
    }
    return storage_offset;
}

