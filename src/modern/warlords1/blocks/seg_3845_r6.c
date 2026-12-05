#include <stdint.h>

#include "block_io.h"
#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r6_g3.h"

/* Planar picture storage (segment 3845). A picture descriptor: +0 the rectangle (x, y, width, height words), +8 the
   row stride in words, +0xa four plane segments, +0x12 and +0x14 words, +0x16 and +0x17 bytes, +0x18 plane count,
   +0x1a flags (bit 1 shared storage, bit 2 may use the shared pool), +0x1c word. */

static uint16_t get16(const uint8_t *p, uint16_t at)
{
    return (uint16_t)((uint16_t)p[at] | ((uint16_t)p[at + 1u] << 8));
}

static void put16(uint8_t *p, uint16_t at, uint16_t value)
{
    p[at] = (uint8_t)value;
    p[at + 1u] = (uint8_t)(value >> 8);
}

/* The width rounded up to the display's alignment mask and shifted right (arithmetically, count masked to 5 bits)
   to a word stride. */
static int16_t stride_of(int16_t width, const uint8_t *shift, const uint8_t *alignment)
{
    const uint16_t mask = get16(alignment, 0);
    const int16_t rounded = (int16_t)(uint16_t)((uint16_t)(width + mask) & (uint16_t)~mask);
    const unsigned count = shift[0] & 0x1fu;

    if (count >= 16u) {
        return (int16_t)(rounded < 0 ? -1 : 0);
    }
    return (int16_t)(rounded >> count);
}

/* 3845:029e. Allocate a picture (the result is the prepare routine's: 1 or 0) of `width` pixels and `height` rows with the display's plane count (the word at +0xe
   of the mode record whose near offset is at ds:8916). `shift` is ds:a91e, `alignment` ds:af02. */
uint16_t w1_allocate_planar_picture(uint8_t *picture, int16_t width, uint16_t height, const uint8_t *mode_cell,
                                    const uint8_t *shift, const uint8_t *alignment)
{
    const uint8_t *mode = (const uint8_t *)w1_near_pointer(get16(mode_cell, 0));

    return W1C_CALL(w1c_prepare_planar_picture_g3)(picture, stride_of(width, shift, alignment), height,
                                                    get16(mode, 0xeu));
}

/* 3845:02ce. The same with the caller's plane count (a one-plane mask, say). */
uint16_t w1_allocate_planar_picture_with_plane_count(uint8_t *picture, int16_t width, uint16_t height,
                                                     uint16_t plane_count, const uint8_t *shift,
                                                     const uint8_t *alignment)
{
    return W1C_CALL(w1c_prepare_planar_picture_g3)(picture, stride_of(width, shift, alignment), height, plane_count);
}

/* 3845:094e. Release a picture's planes: shared storage (flag 2) goes back to the picture storage allocator
   (36c6:00e0, by the first plane word); otherwise each plane's DOS segment is freed (3947:0048) and the first refusal
   ends the call with 0. The plane count is cleared; returns 1. */
int16_t w1_release_picture_planes(uint8_t *picture)
{
    if ((picture[0x1a] & 2u) == 0) {
        const uint8_t count = picture[0x18];
        uint16_t plane;

        for (plane = 0; plane < count; ++plane) {
            if (W1C_CALL(w1c_dos_free_segment_g3)(get16(picture, (uint16_t)(0xau + plane * 2u))) == 0) {
                return 0;
            }
        }
    } else {
        (void)W1C_CALL(w1c_free_picture_storage_g3)(get16(picture, 0xau));
    }
    picture[0x18] = 0;
    return 1;
}

/* 3845:0a06. Make a picture hold `stride` words by `height` rows in `planes` planes. Unchanged dimensions return 1.
   Otherwise: drop the shared flag, release the old planes (a refusal returns 0), try the shared pool when the
   display mode (ds:8712) and the picture's flag 4 allow (one block shared by every plane), else take a DOS segment
   per plane (a failure releases and returns 0); then store the plane count, clear +0x12, bound the rectangle to
   stride << shift by height when the plane count is the mode's (word at +0xe of the record at ds:8916) or 1, and
   reset the other fields. */
uint16_t w1_prepare_planar_picture_storage(uint8_t *picture, int16_t stride, uint16_t height, uint16_t planes,
                                           const uint8_t *shared_enabled, const uint8_t *mode_cell,
                                           const uint8_t *shift)
{
    uint16_t shared = 0;
    uint16_t area;

    if (get16(picture, 8) == (uint16_t)stride && get16(picture, 6) == height && (uint16_t)picture[0x18] == planes) {
        return 1;
    }
    picture[0x1a] = (uint8_t)(picture[0x1a] & 0xfdu);
    if (W1C_CALL(w1c_release_picture_planes_g3)(picture) == 0) {
        return 0;
    }
    area = (uint16_t)((uint16_t)stride * height);
    if (get16(shared_enabled, 0) != 0 && (picture[0x1a] & 4u) != 0) {
        shared = (uint16_t)W1C_CALL(w1c_allocate_picture_storage_g3)(area);
        if (shared != 0) {
            picture[0x1a] = (uint8_t)(picture[0x1a] | 2u);
            if ((int16_t)planes > 0) {
                uint16_t plane;

                for (plane = 0; plane < planes; ++plane) {
                    put16(picture, (uint16_t)(0xau + plane * 2u), shared);
                }
            }
        }
    }
    if (shared == 0 && (int16_t)planes > 0) {
        int16_t plane;

        for (plane = 0; plane < (int16_t)planes; ++plane) {
            const uint16_t segment = W1C_CALL(w1c_allocate_plane_words_g3)(area);

            put16(picture, (uint16_t)(0xau + (uint16_t)plane * 2u), segment);
            if (segment == 0) {
                (void)W1C_CALL(w1c_release_picture_planes_g3)(picture);
                return 0;
            }
        }
    }
    picture[0x18] = (uint8_t)planes;
    put16(picture, 0x12, 0);
    {
        const uint8_t *mode = (const uint8_t *)w1_near_pointer(get16(mode_cell, 0));

        if (get16(mode, 0xeu) == planes || planes == 1u) {
            uint64_t *rectangle = (uint64_t *)picture;
            const unsigned count = shift[0] & 0x1fu;

            (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(rectangle, 0, 0,
                (uint16_t)(count >= 16u ? 0u : ((uint32_t)(uint16_t)stride << count)), height);
        }
    }
    put16(picture, 8, (uint16_t)stride);
    put16(picture, 0x14, 0);
    picture[0x16] = 0;
    picture[0x17] = 0;
    put16(picture, 0x1a, 0);
    put16(picture, 0x1c, 0);
    return 1;
}
