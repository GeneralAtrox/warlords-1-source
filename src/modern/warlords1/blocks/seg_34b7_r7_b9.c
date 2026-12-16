#include <stdint.h>
#include "block_edition.h"

#include "block_io.h"
#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r5_g2.h"
#include "hooks_r5g1.h"
#include "hooks_r6_g2.h"
#include "hooks_r6_g3.h"

/* Drawing contexts (segment 34b7): 64 bytes; +0 the picture (near offset), +2 and +0x0a two copies of the window
   rectangle, +0x12 the flags (1 owns a saved picture, 2 and 4 own storage), +0x14 the saved picture descriptor
   (30 bytes), +0x32 the saved rectangle, +0x3a the ink (0fh), +0x3c zero. */

static uint16_t get16(const uint8_t *p, uint16_t at)
{
    return (uint16_t)((uint16_t)p[at] | ((uint16_t)p[at + 1u] << 8));
}

static void put16(uint8_t *p, uint16_t at, uint16_t value)
{
    p[at] = (uint8_t)value;
    p[at + 1u] = (uint8_t)(value >> 8);
}

/* 34b7:0194. Release a context (near offset `context_offset`, bytes in `context`; none when 0). Flag 1: the saved
   picture is blitted back over the context's picture (the call through ds:a6b0: source +0x14, 0, 0, width +0x36,
   height +0x38, destination the picture word, x +0x32, y +0x34) and its planes are released (3845:094e). Flags 2
   and 4, each read again after the earlier steps: the context's storage is freed (39e5:1d0a). */
void w1_release_drawing_context(const uint8_t *context, uint16_t context_offset)
{
    if (context_offset == 0) {
        return;
    }
    if ((context[0x12] & 1u) != 0) {
        W1C_CALL(w1c_pin_blit8_g1)((uint16_t)(context_offset + 0x14u), 0, 0, get16(context, 0x36),
                                   get16(context, 0x38), get16(context, 0), get16(context, 0x32),
                                   get16(context, 0x34));
        (void)W1C_CALL(w1c_release_picture_planes_g2)((uint8_t *)context + 0x14);
    }
    if ((context[0x12] & 2u) != 0) {
        W1C_CALL(w1c_free_near_heap_block)(context_offset);
    }
    if ((context[0x12] & 4u) != 0) {
        W1C_CALL(w1c_free_near_heap_block)(context_offset);
    }
}

/* 34b7:006a. Initialise a context in caller storage (cleared; `storage_offset` non-zero) or in a new calloc'd one
   (39e5:1ec6; failure reports 85eeh and returns 0; flags word 4): the rectangle (near, 8 bytes) is copied to +2 and
   +0x0a, the picture word is `picture_offset` or, when 0, the default picture word (ds:acce), the ink is 0fh and
   +0x3c 0. With `flags` bit 0 the pointer is hidden (17f0:04c6) and the rectangle widened to 8-pixel columns is
   stored at +0x32 (3435:0020: x aligned down, width plus the x remainder rounded up); the saved picture at +0x14
   is allocated for that size (3845:029e): refused it reports 8606h, otherwise flag 1 is set and the picture is
   blitted into it (ds:a6b0); the pointer is restored (17f0:0486). Returns the near offset. */
uint16_t w1_initialize_drawing_context(uint8_t *storage, uint16_t storage_offset, uint16_t picture_offset,
                                       const uint8_t *rectangle, uint8_t flags, const uint8_t *default_picture)
{
    uint8_t *context = storage;
    uint16_t i;

    if (storage_offset == 0) {
        storage_offset = W1C_CALL(w1c_calloc_g3)(1, 0x40);
        if (storage_offset == 0) {
            W1C_CALL(w1c_diagnostic_g3)(W1C_ADDR(0x85eeu, 0x7abcu));
            return 0;
        }
        context = (uint8_t *)w1_near_pointer(storage_offset);
        put16(context, 0x12, 4);
    } else {
        for (i = 0; i < 0x40u; ++i) {
            context[i] = 0;
        }
    }
    for (i = 0; i < 8u; ++i) {
        context[2u + i] = rectangle[i];
    }
    for (i = 0; i < 8u; ++i) {
        context[0x0au + i] = rectangle[i];
    }
    if (picture_offset == 0) {
        picture_offset = get16(default_picture, 0);
    }
    put16(context, 0, picture_offset);
    put16(context, 0x3a, 0x0f);
    put16(context, 0x3c, 0);
    if ((flags & 1u) != 0) {
        const uint16_t x = get16(rectangle, 0);

        W1C_CALL(w1c_hide_pointer_g2)();
        (void)W1C_CALL(w1c_set_rectangle_bounds_g2)((uint64_t *)(context + 0x32), (uint16_t)(x & 0xfff8u),
                                                    get16(rectangle, 2),
                                                    (uint16_t)((get16(rectangle, 4) + (x & 7u) + 7u) & 0xfff8u),
                                                    get16(rectangle, 6));
        if (W1C_CALL(w1c_allocate_planar_picture_g2)(context + 0x14, get16(context, 0x36), get16(context, 0x38)) ==
            0) {
            W1C_CALL(w1c_diagnostic_g3)(W1C_ADDR(0x8606u, 0x7ad4u));
        } else {
            context[0x12] |= 1u;
            W1C_CALL(w1c_pin_blit8_g1)(get16(context, 0), get16(context, 0x32), get16(context, 0x34),
                                       get16(context, 0x36), get16(context, 0x38),
                                       (uint16_t)(storage_offset + 0x14u), 0, 0);
        }
        W1C_CALL(w1c_restore_pointer_g2)();
    }
    return storage_offset;
}
