#include <stdint.h>

#include "block_hooks.h"
#include "block_io.h"
#include "demo_iff.h"

/* Demo 1.02 LBM pictures on screen (segment 2fac): planar pictures copied plane by plane on EGA modes, or
   repacked into one interleaved plane (2 or 4 bits a pixel) for the packed modes; and their release. The
   picture: +6 rows, +8 words a row, +0Ah plane segments, +18h plane count (byte), +1Ah flags. */

W1C_CALLEE_HOOK(void, w1c_demo_select_write_plane, (int16_t plane))
W1C_CALLEE_HOOK(void, w1c_demo_copy_words_to_display, (uint16_t segment, uint16_t offset, uint16_t stride,
                                                      uint16_t target_segment, uint16_t target, uint16_t row,
                                                      uint16_t width, uint16_t rows))
W1C_CALLEE_HOOK(int16_t, w1c_demo_iff_repack, (uint8_t *picture, uint16_t width, uint16_t rows, uint16_t planes))
W1C_CALLEE_HOOK(int16_t, w1c_demo_release_picture_planes, (uint8_t *picture))
W1C_CALLEE_HOOK(int16_t, w1c_demo_free_dos_segment, (uint16_t segment))
W1C_CALLEE_HOOK(uint16_t, w1c_demo_allocate_picture_plane, (int16_t width, int16_t height))
W1C_CALLEE_HOOK(void, w1c_demo_pack_plane_row, (void))

static uint16_t smaller(uint16_t a, uint16_t b)
{
    return a < b ? a : b;
}

/* 2fac:295e (263 bytes): shows `picture` through the screen descriptor (ds:[7ddc]: +0 mode, +2 words, +6 rows,
   +8 display segment, +10h packed plane count). Modes 0-2 copy each plane, last first, after selecting it;
   modes 3-5 repack the planes and copy the one packed plane; other modes do nothing. */
void w1_demo_show_lbm_picture(uint8_t *picture, const uint8_t *screen)
{
    uint16_t width = smaller(w1_iff_word(picture, 8), w1_iff_word(screen, 2));
    uint16_t rows = smaller(w1_iff_word(picture, 6), w1_iff_word(screen, 6));
    uint16_t mode = w1_iff_word(screen, 0);

    if (mode <= 2) {
        uint16_t plane = picture[0x18];

        while (plane-- != 0) {
            W1C_CALL(w1c_demo_select_write_plane)((int16_t)plane);
            W1C_CALL(w1c_demo_copy_words_to_display)(w1_iff_word(picture, 0xa + 2 * plane), 0, w1_iff_word(picture, 8),
                                                     w1_iff_word(screen, 8), 0, 0, width, rows);
        }
        return;
    }
    if (mode > 5) {
        return;
    }
    W1C_CALL(w1c_demo_iff_repack)(picture, w1_iff_word(screen, 2), w1_iff_word(screen, 6), w1_iff_word(screen, 0x10));
    width = smaller(w1_iff_word(picture, 8), w1_iff_word(screen, 2));
    W1C_CALL(w1c_demo_copy_words_to_display)(w1_iff_word(picture, 0xa), 0, w1_iff_word(picture, 8),
                                             w1_iff_word(screen, 8), 0, 0, width, rows);
}

/* 2fac:2a68 (35 bytes): releases the picture's planes, then the spare DOS segment (ds:a8d4) when there is one.
   Returns the last callee's AX. */
int16_t w1_demo_release_lbm_picture(uint8_t *picture, const uint8_t *spare_segment)
{
    int16_t result = W1C_CALL(w1c_demo_release_picture_planes)(picture);

    if (w1_iff_word(spare_segment, 0) != 0) {
        result = W1C_CALL(w1c_demo_free_dos_segment)(w1_iff_word(spare_segment, 0));
    }
    return result;
}

/* 16-bit SHL by CL as the CPU does it: the count masked to five bits, 16 and more clear the word. */
static uint16_t shift_left(uint16_t value, uint8_t count)
{
    count &= 0x1f;
    return count >= 16 ? 0 : (uint16_t)(value << count);
}

/* One output word of 2fac:3bd4: `bits` source bits (from the top of *value, which shifts on) spread `planes`
   apart, moved up by the plane number, byte-swapped for memory. */
static uint16_t spread_bits(uint16_t *value, uint8_t plane, uint8_t planes, uint8_t bits)
{
    uint16_t spread = 0;
    uint8_t step = bits;

    do {
        spread = shift_left(spread, planes);
        if (*value & 0x8000u) {
            spread |= 1;
        }
        *value = (uint16_t)(*value << 1);
    } while (--step != 0);
    spread = shift_left(spread, plane);
    return (uint16_t)((spread >> 8) | (spread << 8));
}

/* 2fac:3bd4 (52 bytes, near, registers): ORs one source word (AX, byte-swapped by the caller) of plane BL into
   `planes` (ds:a2ee) words at ES:DI, `bits` (ds:aa10) bits each. `target` is ES:DI, `target_offset` DI; returns
   DI after the words. */
uint16_t w1_demo_spread_plane_word(uint16_t value, uint16_t plane, uint8_t *target, uint16_t target_offset,
                                   const uint8_t *planes, const uint8_t *bits)
{
    uint16_t count = planes[0], at = 0;

    do {
        uint16_t word = spread_bits(&value, (uint8_t)plane, planes[0], bits[0]);

        target[at] |= (uint8_t)word;
        target[at + 1] |= (uint8_t)(word >> 8);
        at = (uint16_t)(at + 2u);
    } while (--count != 0);
    return (uint16_t)(target_offset + at);
}

static void far_or_word(uint16_t segment, uint16_t offset, uint16_t word)
{
    uint8_t *low = (uint8_t *)w1_dos_pointer(segment, offset);
    uint8_t *high = (uint8_t *)w1_dos_pointer(segment, (uint16_t)(offset + 1u));

    *low |= (uint8_t)word;
    *high |= (uint8_t)(word >> 8);
}

/* 2fac:3c08 (81 bytes): one packed row at ds:[c3a2]:[c39e]: clears (low byte of aa0a) * a2ee words, then for
   each plane 0 .. aad8-1 spreads aa0a source words (big-endian) from segment a924[p] offset a8f8[p] into it. */
void w1_demo_pack_plane_row(const uint8_t *target_segment, const uint8_t *target_offset, const uint8_t *row_words,
                            const uint8_t *planes, const uint8_t *bits, const uint8_t *plane_count,
                            const uint8_t *offsets, const uint8_t *segments)
{
    uint16_t segment = w1_iff_word(target_segment, 0), start = w1_iff_word(target_offset, 0);
    uint16_t clear = (uint16_t)(row_words[0] * planes[0]), at = start, plane = 0;

    while (clear-- != 0) {
        *(uint8_t *)w1_dos_pointer(segment, at) = 0;
        *(uint8_t *)w1_dos_pointer(segment, (uint16_t)(at + 1u)) = 0;
        at = (uint16_t)(at + 2u);
    }
    do {
        uint16_t from_segment = w1_iff_word(segments, 2 * plane), from = w1_iff_word(offsets, 2 * plane);
        uint16_t n = w1_iff_word(row_words, 0);

        at = start;
        do {
            const uint8_t *word = (const uint8_t *)w1_dos_pointer(from_segment, from);
            uint16_t value = (uint16_t)(((uint16_t)word[0] << 8) | *(const uint8_t *)w1_dos_pointer(
                from_segment, (uint16_t)(from + 1u)));
            uint16_t count = planes[0];

            from = (uint16_t)(from + 2u);
            do {
                far_or_word(segment, at, spread_bits(&value, (uint8_t)plane, planes[0], bits[0]));
                at = (uint16_t)(at + 2u);
            } while (--count != 0);
        } while (--n != 0);
        plane++;
    } while (plane != w1_iff_word(plane_count, 0));
}

/* 2fac:3a48 (395 bytes): repacks a picture of two or more planes into one plane of `planes` (byte) planes
   interleaved, at most `width_limit` words by `row_limit` rows: allocates it, fills the row globals (aad8 plane
   count, a2ee planes, aa0a source words, aa10 bits, a924 segments, a8f8 offsets, c3a2:c39e target), packs every
   row, frees the old planes and makes the picture one plane. 1 when repacked, 0 when not needed or no memory. */
int16_t w1_demo_repack_picture_planes(uint8_t *picture, uint16_t width_limit, uint16_t row_limit, uint16_t planes_arg,
                                      uint8_t *plane_count, uint8_t *planes, uint8_t *row_words, uint8_t *bits,
                                      uint8_t *segments, uint8_t *offsets, uint8_t *target_segment,
                                      uint8_t *target_offset)
{
    uint8_t wanted = (uint8_t)planes_arg;
    uint16_t words, rows, segment, n, source_stride;

    if (wanted <= 1 || picture[0x18] < 2) {
        return 0;
    }
    words = smaller((uint16_t)(w1_iff_word(picture, 8) * wanted), width_limit);
    rows = smaller(w1_iff_word(picture, 6), row_limit);
    segment = W1C_CALL(w1c_demo_allocate_picture_plane)((int16_t)words, (int16_t)rows);
    if (segment == 0) {
        return 0;
    }
    w1_iff_put_word(plane_count, 0, (uint16_t)(picture[0x18] < wanted ? picture[0x18] : wanted));
    planes[0] = wanted;
    w1_iff_put_word(row_words, 0, (uint16_t)(words / wanted));
    bits[0] = (uint8_t)(16u / wanted);
    if (w1_iff_word(plane_count, 0) != 0) {
        uint16_t copy = (uint16_t)(int16_t)(int8_t)plane_count[0], i;

        for (i = 0; i < copy; i++) {
            w1_iff_put_word(segments, 2 * i, w1_iff_word(picture, 0xa + 2 * i));
        }
        for (i = 0; i < copy; i++) {
            w1_iff_put_word(offsets, 2 * i, 0);
        }
    }
    w1_iff_put_word(target_segment, 0, segment);
    w1_iff_put_word(target_offset, 0, 0);
    source_stride = (uint16_t)(w1_iff_word(picture, 8) << 1);
    for (n = rows; n != 0; n--) {
        uint8_t plane = 0;

        W1C_CALL(w1c_demo_pack_plane_row)();
        w1_iff_put_word(target_offset, 0, (uint16_t)(w1_iff_word(target_offset, 0) + 2u * words));
        if (w1_iff_word(plane_count, 0) != 0) {
            do {
                w1_iff_put_word(offsets, 2 * plane, (uint16_t)(w1_iff_word(offsets, 2 * plane) + source_stride));
                plane++;
            } while (plane < w1_iff_word(plane_count, 0));
        }
    }
    W1C_CALL(w1c_demo_release_picture_planes)(picture);
    w1_iff_put_word(picture, 0xa, segment);
    picture[0x18] = 1;
    w1_iff_put_word(picture, 8, words);
    w1_iff_put_word(picture, 6, rows);
    return 1;
}
