#include <stdint.h>
#include "block_edition.h"

#include "block_hooks.h"

/* 36f1:075e and 36f1:09e2. Copy a width x height rectangle between two byte-packed pictures at any bit offset,
   shifting each source byte into place and keeping the destination bits outside the rectangle. The two differ
   only in the mask and shift tables (DGROUP 87a2h.. and 87b6h..). A picture is the screen (descriptor 880eh: rows
   from the table at b392h plus the display page's offset and segment words, the page descriptor being the word
   at 8916h) or a memory picture (+6 first section height, +8 stride, +0ah segment, +1ah bit 0 split, +1ch lower
   section). `pictures` is the block of descriptors from `picture_base`, `tables` the table block from 87a2h and
   `pixels` video memory from segment `pixel_base`. A split picture first goes to the rectangle-across-sections
   routines (3845:03ce, 3845:045e, run as the original), which take the copy over when it crosses the cutoff. */
W1C_CALLEE_HOOK(int16_t, w1c_across_source_g3, (uint16_t source, int16_t source_x, int16_t source_y, uint16_t width, int16_t height, uint16_t destination, uint16_t destination_x, int16_t destination_y))
W1C_CALLEE_HOOK(int16_t, w1c_across_destination_g3, (uint16_t source, int16_t source_x, int16_t source_y, uint16_t width, int16_t height, uint16_t destination, uint16_t destination_x, int16_t destination_y))

typedef struct PackedTables {
    uint16_t spill, keep, mask, left_shift, right_shift;
} PackedTables;

typedef struct PackedView {
    const uint8_t *pictures;
    uint16_t base;
    const uint8_t *screen, *tables, *alignment, *byte_pixels, *rows, *shift;
    uint8_t *pixels;
    uint16_t pixel_base;
} PackedView;

static uint16_t pk_word(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static uint16_t pk_sar(uint16_t value, uint8_t count)
{
    return (uint16_t)((int32_t)(int16_t)value >> (count & 0x1fu));
}

static uint8_t *pk_cell(const PackedView *v, uint16_t segment, uint16_t offset)
{
    return v->pixels + (((((uint32_t)segment << 4) + offset) - ((uint32_t)v->pixel_base << 4)) & 0xfffffu);
}

/* The segment and offset of pixel (x, row) of a picture. */
static uint16_t pk_locate(const PackedView *v, uint16_t picture, uint16_t x, uint16_t row, uint16_t *offset)
{
    const uint8_t *part = v->pictures + (uint16_t)(picture - v->base);

    if (picture == W1C_SCREEN) {
        const uint8_t *page = v->pictures + (uint16_t)(pk_word(v->screen) - v->base);

        *offset = (uint16_t)(pk_sar(x, *v->shift) + pk_word(v->rows + row * 2u) + pk_word(page + 0x16));
        return pk_word(page + 0x18);
    }
    if ((part[0x1a] & 1u) != 0 && (int16_t)row >= (int16_t)pk_word(part + 6)) {
        row = (uint16_t)(row - pk_word(part + 6));
        part = v->pictures + (uint16_t)(pk_word(part + 0x1c) - v->base);
    }
    *offset = (uint16_t)(pk_word(part + 8) * row * 2u + pk_sar(x, *v->shift));
    return pk_word(part + 10);
}

static uint8_t table(const PackedView *v, uint16_t at)
{
    return v->tables[(uint16_t)(at - 0x87a2u)];
}

static void packed_copy(const PackedView *v, const PackedTables *t, uint16_t source, int16_t source_x, int16_t source_y,
                        uint16_t width, int16_t height, uint16_t destination, uint16_t destination_x, int16_t destination_y)
{
    const uint8_t *src = v->pictures + (uint16_t)(source - v->base);
    const uint8_t *dst = v->pictures + (uint16_t)(destination - v->base);
    uint16_t mask = pk_word(v->alignment);
    uint16_t x_rem = (uint16_t)(destination_x & mask);
    uint16_t w_rem = (uint16_t)(width & mask);
    uint8_t shift = *v->shift;
    int16_t end = (int16_t)(source_y + height);

    if ((src[0x1a] & 1u) == 0) {
        if ((dst[0x1a] & 1u) != 0 && W1C_CALL(w1c_across_destination_g3)(source, source_x, source_y, width, height, destination, destination_x, destination_y) != 0) {
            return;
        }
    } else if (W1C_CALL(w1c_across_source_g3)(source, source_x, source_y, width, height, destination, destination_x, destination_y) != 0) {
        return;
    }
    for (int16_t row = source_y; row < end; ++row, ++destination_y) {
        uint16_t from, to, count, total;
        uint8_t carry;
        uint16_t from_segment = pk_locate(v, source, (uint16_t)source_x, (uint16_t)row, &from);
        uint16_t to_segment = pk_locate(v, destination, destination_x, (uint16_t)destination_y, &to);

        count = pk_sar(width, shift);
        carry = (uint8_t)(table(v, (uint16_t)(t->keep + x_rem)) & *pk_cell(v, to_segment, to));
        while (count != 0) {
            uint8_t value = *pk_cell(v, from_segment, from);
            uint8_t spill = table(v, (uint16_t)(t->spill + x_rem));
            uint8_t left = table(v, (uint16_t)(t->left_shift + x_rem));

            *pk_cell(v, to_segment, to) = (uint8_t)(((uint8_t)(pk_sar((uint16_t)(int16_t)(int8_t)value, table(v, (uint16_t)(t->right_shift + x_rem)))) &
                                                     table(v, (uint16_t)(t->mask + x_rem))) | carry);
            ++from;
            ++to;
            --count;
            carry = (uint8_t)((uint32_t)(spill & value) << (left & 0x1fu));
        }
        total = (uint16_t)(w_rem + x_rem);
        if ((int16_t)mask < (int16_t)total) {
            uint16_t index = (uint16_t)(total - pk_word(v->byte_pixels));
            uint8_t value = *pk_cell(v, from_segment, from);
            uint8_t spill = table(v, (uint16_t)(t->spill + x_rem));
            uint8_t left = table(v, (uint16_t)(t->left_shift + x_rem));
            uint8_t edge = table(v, (uint16_t)(t->keep + index));

            *pk_cell(v, to_segment, to) = (uint8_t)(((uint8_t)(pk_sar((uint16_t)(int16_t)(int8_t)value, table(v, (uint16_t)(t->right_shift + x_rem)))) &
                                                     table(v, (uint16_t)(t->mask + x_rem))) | carry);
            *pk_cell(v, to_segment, (uint16_t)(to + 1u)) = (uint8_t)((*pk_cell(v, to_segment, (uint16_t)(to + 1u)) & table(v, (uint16_t)(t->mask + index))) |
                                                                      (((uint32_t)(spill & value) << (left & 0x1fu)) & edge));
        } else if (total != 0) {
            if (w_rem != 0) {
                uint8_t value = *pk_cell(v, from_segment, from);

                carry = (uint8_t)(carry | ((uint32_t)(table(v, (uint16_t)(t->keep + w_rem)) & (uint32_t)(uint8_t)value) >> (table(v, (uint16_t)(t->right_shift + x_rem)) & 0x1fu)));
            }
            *pk_cell(v, to_segment, to) = (uint8_t)((table(v, (uint16_t)(t->mask + total)) & *pk_cell(v, to_segment, to)) | carry);
        }
    }
}

#define PACKED_PARAMS uint16_t source, int16_t source_x, int16_t source_y, uint16_t width, int16_t height, \
    uint16_t destination, uint16_t destination_x, int16_t destination_y, const uint8_t *pictures, \
    uint16_t picture_base, const uint8_t *screen, const uint8_t *tables, const uint8_t *alignment, \
    const uint8_t *byte_pixels, const uint8_t *rows, const uint8_t *shift, uint8_t *pixels, uint16_t pixel_base
#define PACKED_VIEW {pictures, picture_base, screen, tables, alignment, byte_pixels, rows, shift, pixels, pixel_base}

void w1_copy_unaligned_packed_picture_rectangle_default(PACKED_PARAMS)
{
    static const PackedTables t = {0x87a2u, 0x87a6u, 0x87aau, 0x87aeu, 0x87b2u};
    PackedView v = PACKED_VIEW;

    packed_copy(&v, &t, source, source_x, source_y, width, height, destination, destination_x, destination_y);
}

void w1_copy_unaligned_packed_picture_rectangle_display_type_8(PACKED_PARAMS)
{
    static const PackedTables t = {0x87b6u, 0x87beu, 0x87c6u, 0x87ceu, 0x87d6u};
    PackedView v = PACKED_VIEW;

    packed_copy(&v, &t, source, source_x, source_y, width, height, destination, destination_x, destination_y);
}
