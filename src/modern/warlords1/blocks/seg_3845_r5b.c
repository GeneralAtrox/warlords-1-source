#include <stdint.h>
#include "block_edition.h"

#include "block_hooks.h"
#include "block_io.h"

/* Horizontal and vertical picture spans of segment 3845 (see seg_3845_r5.c for the descriptor layout). */
W1C_CALLEE(uint8_t, w1c_pack_span_color_g3, (uint16_t color));
W1C_CALLEE(uint16_t, w1c_select_display_plane, (uint16_t plane));

static uint16_t hspan_word(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint16_t hspan_shift(uint16_t value, uint8_t count)
{
    uint32_t bits = value;
    count &= 31u;
    if ((value & 0x8000u) != 0)
        return (uint16_t)~((UINT32_C(0xffff) ^ bits) >> count);
    return (uint16_t)(bits >> count);
}

static uint8_t *hspan_pixel(uint8_t *pixels, uint16_t base, uint16_t segment, uint16_t offset)
{
    uint32_t linear = ((uint32_t)segment << 4) + offset;
    return pixels + ((linear - ((uint32_t)base << 4)) & UINT32_C(0xfffff));
}

static const uint8_t *hspan_part(const uint8_t *picture, const uint8_t *pictures, uint16_t base, uint16_t *row)
{
    uint16_t split = hspan_word(picture + 6);
    if ((picture[0x1a] & 1u) != 0 && (*row ^ 0x8000u) >= (split ^ 0x8000u)) {
        *row = (uint16_t)(*row - split);
        return pictures + (uint16_t)(hspan_word(picture + 0x1c) - base);
    }
    return picture;
}

static void hspan_line(uint8_t *pixels, uint16_t base, uint16_t segment, uint16_t offset, uint16_t middle, uint8_t left, uint8_t right, uint8_t ink, int single_byte)
{
    uint8_t *p = hspan_pixel(pixels, base, segment, offset);
    *p = (uint8_t)((*p & (uint8_t)~left) | (ink & left));
    ++offset;
    while (middle != 0) {
        *hspan_pixel(pixels, base, segment, offset) = ink;
        ++offset;
        --middle;
    }
    if (!single_byte) {
        p = hspan_pixel(pixels, base, segment, offset);
        *p = (uint8_t)((*p & (uint8_t)~right) | (ink & right));
    }
}

void w1_draw_picture_horizontal_span(const uint8_t *pictures, uint16_t picture_base, uint16_t picture_offset, uint16_t x, int16_t y, int16_t width, uint16_t color, const uint8_t *screen, const uint8_t *tables, const uint8_t *alignment, const uint8_t *rows, const uint8_t *shift, uint8_t *pixels, uint16_t pixel_base)
{
    const uint8_t *picture = pictures + (uint16_t)(picture_offset - picture_base);
    uint16_t mask = hspan_word(alignment);
    uint16_t left_index = (uint16_t)(x & mask);
    uint16_t length = (uint16_t)width;
    if (left_index != 0) {
        x = (uint16_t)(x & (uint16_t)~mask);
        length = (uint16_t)(length + left_index);
    }
    uint16_t middle = (uint16_t)(hspan_shift(length, *shift) - 1u);
    if ((middle & 0x8000u) != 0)
        middle = 0;
    uint16_t end = (uint16_t)(length + x);
    uint16_t right_index = (uint16_t)(end & hspan_word(alignment));

    if (picture[0x18] < 2u) {
        uint8_t left = tables[(uint16_t)(0x10u + left_index)];
        uint8_t right = tables[(uint16_t)(0x14u + right_index)];
        uint8_t ink = W1C_CALL(w1c_pack_span_color_g3)(color);
        uint16_t offset;
        uint16_t segment;
        if (picture_offset == W1C_SCREEN) {
            const uint8_t *page = pictures + (uint16_t)(hspan_word(screen) - picture_base);
            offset = (uint16_t)(hspan_shift(x, *shift) +
                hspan_word(rows + (uint16_t)((uint16_t)y * 2u)) + hspan_word(page + 0x16));
            segment = hspan_word(page + 0x18);
        } else {
            uint16_t row = (uint16_t)y;
            const uint8_t *part = hspan_part(picture, pictures, picture_base, &row);
            offset = (uint16_t)((uint32_t)hspan_word(part + 8) * row * 2u + hspan_shift(x, *shift));
            segment = hspan_word(part + 10);
        }
        hspan_line(pixels, pixel_base, segment, offset, middle, left, right, ink, 0);
    } else {
        uint8_t left = tables[left_index];
        uint8_t right = tables[(uint16_t)(0x08u + right_index)];
        int single_byte = hspan_shift(x, 3) == hspan_shift(end, 3) && middle == 0;
        if (single_byte)
            left = (uint8_t)(left & right);

        uint16_t color_bit = 1;
        uint8_t plane_count = picture[0x18];
        for (uint16_t plane = 0; plane < plane_count; ++plane) {
            W1C_CALL(w1c_select_display_plane)(plane);
            uint8_t ink = (color & color_bit) != 0 ? 0xffu : 0;
            uint16_t row = (uint16_t)y;
            const uint8_t *part = hspan_part(picture, pictures, picture_base, &row);
            uint16_t offset = (uint16_t)((uint32_t)hspan_word(part + 8) * row * 2u + hspan_shift(x, *shift));
            uint16_t segment = hspan_word(part + 10u + plane * 2u);
            hspan_line(pixels, pixel_base, segment, offset, middle, left, right, ink, single_byte);
            color_bit = (uint16_t)(color_bit << 1);
        }
    }
}


static uint16_t vspan_word(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static int vspan_less(uint16_t a, uint16_t b)
{
    return (a ^ 0x8000u) < (b ^ 0x8000u);
}

static uint16_t vspan_shift(uint16_t value, uint8_t count)
{
    uint32_t bits = value;
    count &= 31u;
    if ((value & 0x8000u) != 0)
        return (uint16_t)~((UINT32_C(0xffff) ^ bits) >> count);
    return (uint16_t)(bits >> count);
}

static uint8_t *vspan_pixel(uint8_t *pixels, uint16_t base, uint16_t segment, uint16_t offset)
{
    uint32_t linear = ((uint32_t)segment << 4) + offset;
    return pixels + ((linear - ((uint32_t)base << 4)) & UINT32_C(0xfffff));
}

void w1_draw_picture_vertical_span(const uint8_t *pictures, uint16_t picture_base, uint16_t picture_offset, uint16_t x, int16_t y, int16_t height, uint16_t color, const uint8_t *mode, const uint8_t *screen, const uint8_t *alignment, const uint8_t *masks, const uint8_t *rows, const uint8_t *shift, uint8_t *pixels, uint16_t pixel_base)
{
    const uint8_t *picture = pictures + (uint16_t)(picture_offset - picture_base);
    uint16_t first = (uint16_t)y;
    uint16_t end = (uint16_t)(first + (uint16_t)height);

    if (vspan_word(mode) == 0) {
        uint8_t mask = masks[x & vspan_word(alignment)];
        uint8_t ink = (uint8_t)(mask & W1C_CALL(w1c_pack_span_color_g3)(color));

        if (!vspan_less(first, end))
            return;

        if (picture_offset == W1C_SCREEN) {
            uint16_t column = vspan_shift(x, *shift);
            for (uint16_t row = first; vspan_less(row, end); ++row) {
                const uint8_t *page = pictures + (uint16_t)(vspan_word(screen) - picture_base);
                uint16_t offset = (uint16_t)(vspan_word(page + 0x16) +
                    vspan_word(rows + (uint16_t)(row * 2u)) + column);
                uint8_t *p = vspan_pixel(pixels, pixel_base, vspan_word(page + 0x18), offset);
                *p = (uint8_t)((*p & (uint8_t)~mask) | ink);
            }
        } else {
            for (uint16_t row = first; vspan_less(row, end); ++row) {
                const uint8_t *part = picture;
                uint16_t part_row = row;
                if ((picture[0x1a] & 1u) != 0 && !vspan_less(row, vspan_word(picture + 6))) {
                    part_row = (uint16_t)(row - vspan_word(picture + 6));
                    part = pictures + (uint16_t)(vspan_word(picture + 0x1c) - picture_base);
                }
                uint16_t offset = (uint16_t)((uint32_t)vspan_word(part + 8) * part_row * 2u +
                    vspan_shift(x, *shift));
                uint8_t *p = vspan_pixel(pixels, pixel_base, vspan_word(part + 10), offset);
                *p = (uint8_t)((*p & (uint8_t)~mask) | ink);
            }
        }
        return;
    }

    uint8_t plane_count = picture[0x18];
    if (plane_count != 0) {
        uint16_t stride = (uint16_t)(vspan_word(picture + 8) * 2u);
        uint16_t row_offset = (uint16_t)((uint32_t)stride * first);
        uint8_t mask = (uint8_t)(1u << (7u - (x & 7u)));
        uint8_t color_bit = 1;

        for (uint16_t plane = 0; plane < plane_count; ++plane) {
            W1C_CALL(w1c_select_display_plane)(plane);
            uint16_t segment = vspan_word(picture + 10u + plane * 2u);
            uint16_t offset = (uint16_t)(row_offset + vspan_shift(x, *shift));
            uint8_t ink = (color & color_bit) != 0 ? mask : 0;
            for (uint16_t row = first; vspan_less(row, end); ++row) {
                uint8_t *p = vspan_pixel(pixels, pixel_base, segment, offset);
                *p = (uint8_t)((*p & (uint8_t)~mask) | ink);
                offset = (uint16_t)(offset + stride);
            }
            color_bit = (uint8_t)(color_bit << 1);
        }
    }
}
