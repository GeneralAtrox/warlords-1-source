#include <stdint.h>
#include "block_edition.h"

#include "block_hooks.h"

/* 36f1:02d8. Copies a rectangle between two byte-packed pictures. When x, width and destination x are all multiples
   of 8 it copies whole bytes (after the across-section routines 3845:03ce and 3845:045e, run as the original, take
   over a split picture's cutoff crossing); otherwise it calls 36f1:09e2 when the display page's first word is 8,
   else 36f1:075e (both run as the original). Pictures and blocks as for the unaligned copies (seg_36f1_r5b.c). */
W1C_CALLEE_HOOK(int16_t, w1c_across_source_cut_g3, (uint16_t source, int16_t source_x, int16_t source_y, uint16_t width, int16_t height, uint16_t destination, uint16_t destination_x, int16_t destination_y))
W1C_CALLEE_HOOK(int16_t, w1c_across_destination_cut_g3, (uint16_t source, int16_t source_x, int16_t source_y, uint16_t width, int16_t height, uint16_t destination, uint16_t destination_x, int16_t destination_y))
W1C_CALLEE_HOOK(void, w1c_unaligned_default_g3, (uint16_t source, int16_t source_x, int16_t source_y, uint16_t width, int16_t height, uint16_t destination, uint16_t destination_x, int16_t destination_y))
W1C_CALLEE_HOOK(void, w1c_unaligned_type8_g3, (uint16_t source, int16_t source_x, int16_t source_y, uint16_t width, int16_t height, uint16_t destination, uint16_t destination_x, int16_t destination_y))

static uint16_t cp_word(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static uint16_t cp_sar(uint16_t value, uint8_t count)
{
    return (uint16_t)((int32_t)(int16_t)value >> (count & 0x1fu));
}

typedef struct CopyView {
    const uint8_t *pictures;
    uint16_t base;
    uint8_t *pixels;
    uint16_t pixel_base;
} CopyView;

static uint8_t *cp_cell(const CopyView *v, uint16_t segment, uint16_t offset)
{
    return v->pixels + (((((uint32_t)segment << 4) + offset) - ((uint32_t)v->pixel_base << 4)) & 0xfffffu);
}

static void cp_bytes(const CopyView *v, uint16_t to_segment, uint16_t to, uint16_t from_segment, uint16_t from, uint16_t count)
{
    while (count != 0) {
        *cp_cell(v, to_segment, to) = *cp_cell(v, from_segment, from);
        ++to;
        ++from;
        --count;
    }
}

/* Segment and offset of the first byte of row `row` (a memory picture; split pictures take the lower section
   once the row reaches the cutoff). */
static uint16_t cp_memory_row(const CopyView *v, uint16_t picture, uint16_t x, uint16_t row, uint8_t shift, uint16_t *offset)
{
    const uint8_t *part = v->pictures + (uint16_t)(picture - v->base);

    if ((part[0x1a] & 1u) != 0 && (int16_t)row >= (int16_t)cp_word(part + 6)) {
        row = (uint16_t)(row - cp_word(part + 6));
        part = v->pictures + (uint16_t)(cp_word(part + 0x1c) - v->base);
    }
    *offset = (uint16_t)(cp_word(part + 8) * row * 2u + cp_sar(x, shift));
    return cp_word(part + 10);
}

void w1_copy_packed_picture_rectangle(uint16_t source, int16_t source_x, int16_t source_y, uint16_t width, int16_t height,
                                      uint16_t destination, uint16_t destination_x, int16_t destination_y,
                                      const uint8_t *pictures, uint16_t picture_base, const uint8_t *screen,
                                      const uint8_t *rows, const uint8_t *shift_byte, uint8_t *pixels, uint16_t pixel_base)
{
    CopyView v = {pictures, picture_base, pixels, pixel_base};
    const uint8_t *src = pictures + (uint16_t)(source - picture_base);
    const uint8_t *dst = pictures + (uint16_t)(destination - picture_base);
    const uint8_t *page = pictures + (uint16_t)(cp_word(screen) - picture_base);
    uint8_t shift = *shift_byte;
    uint16_t bytes = cp_sar(width, shift);
    int16_t end = (int16_t)(source_y + height);

    if (((uint16_t)source_x & 7u) != 0 || (width & 7u) != 0 || (destination_x & 7u) != 0) {
        if (cp_word(page) == 8) {
            W1C_CALL(w1c_unaligned_type8_g3)(source, source_x, source_y, width, height, destination, destination_x, destination_y);
        } else {
            W1C_CALL(w1c_unaligned_default_g3)(source, source_x, source_y, width, height, destination, destination_x, destination_y);
        }
        return;
    }
    if ((src[0x1a] & 1u) == 0) {
        if ((dst[0x1a] & 1u) != 0 && W1C_CALL(w1c_across_destination_cut_g3)(source, source_x, source_y, width, height, destination, destination_x, destination_y) != 0) {
            return;
        }
    } else if (W1C_CALL(w1c_across_source_cut_g3)(source, source_x, source_y, width, height, destination, destination_x, destination_y) != 0) {
        return;
    }
    if (destination == W1C_SCREEN && source == W1C_SCREEN) {
        for (int16_t i = 0; source_y < end && i < height; ++i) {
            cp_bytes(&v, cp_word(page + 0x18),
                     (uint16_t)(cp_word(rows + (uint16_t)((uint16_t)(destination_y + i) * 2u)) + cp_word(page + 0x16) + cp_sar((uint16_t)destination_x, shift)),
                     cp_word(page + 0x18),
                     (uint16_t)(cp_word(rows + (uint16_t)((uint16_t)(source_y + i) * 2u)) + cp_word(page + 0x16) + cp_sar((uint16_t)source_x, shift)),
                     bytes);
        }
    } else if (destination == W1C_SCREEN) {
        for (int16_t row = source_y, i = 0; row < end; ++row, ++i) {
            uint16_t from, segment = cp_memory_row(&v, source, (uint16_t)source_x, (uint16_t)row, shift, &from);

            cp_bytes(&v, cp_word(page + 0x18),
                     (uint16_t)(cp_word(rows + (uint16_t)((uint16_t)(destination_y + i) * 2u)) + cp_word(page + 0x16) + cp_sar(destination_x, shift)),
                     segment, from, bytes);
        }
    } else if (source == W1C_SCREEN) {
        for (int16_t i = 0; source_y < end && i < height; ++i) {
            uint16_t to, segment = cp_memory_row(&v, destination, destination_x, (uint16_t)(destination_y + i), shift, &to);

            cp_bytes(&v, segment, to, cp_word(page + 0x18),
                     (uint16_t)(cp_word(rows + (uint16_t)((uint16_t)(source_y + i) * 2u)) + cp_word(page + 0x16) + cp_sar((uint16_t)source_x, shift)),
                     bytes);
        }
    } else {
        uint16_t from, to, rows_left;
        uint16_t from_segment = cp_memory_row(&v, source, (uint16_t)source_x, (uint16_t)source_y, shift, &from);
        uint16_t to_segment = cp_memory_row(&v, destination, destination_x, (uint16_t)destination_y, shift, &to);

        for (rows_left = (uint16_t)height; rows_left != 0; --rows_left) {
            cp_bytes(&v, to_segment, to, from_segment, from, bytes);
            to = (uint16_t)(to + cp_word(dst + 8) * 2u);
            from = (uint16_t)(from + cp_word(src + 8) * 2u);
        }
    }
}
