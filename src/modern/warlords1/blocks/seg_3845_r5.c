#include <stdint.h>
#include "block_edition.h"

#include "block_hooks.h"
#include "block_io.h"

/* Picture rectangle, fill and span routines of segment 3845. A picture descriptor's words: +6 the first
   section's height, +8 the row stride in words, +0ah up to four plane segments, +18h the plane count, +1ah bit 0
   split, +1ch the lower section's descriptor offset. Segment words are given as offsets into the `pixels`
   video block (A000h) where the code addresses them. Callees that run as the original code are hooks defined
   here (w1c_select_display_plane is defined in seg_37bd.c). */
W1C_CALLEE_HOOK(void, w1c_rect_copy_g3, (uint8_t *source, int16_t source_x, int16_t source_y, int16_t width, int16_t height, uint8_t *destination, int16_t destination_x, int16_t destination_y))
W1C_CALLEE_HOOK(uint8_t, w1c_pack_span_color_g3, (uint16_t color))
W1C_CALLEE_HOOK(uint16_t, w1c_replicate_color_g3, (uint16_t color))
W1C_CALLEE(uint16_t, w1c_select_display_plane, (uint16_t plane));


static uint16_t src_load_word(const uint8_t *bytes)
{
    return (uint16_t)((uint16_t)bytes[0] | ((uint16_t)bytes[1] << 8));
}

static int16_t src_signed_word(uint16_t word)
{
    return word < 0x8000u ? (int16_t)word : (int16_t)((int32_t)word - 65536L);
}

int16_t w1_copy_rectangle_across_source_sections(
    uint8_t *source, int16_t source_x, int16_t source_y, int16_t width,
    int16_t height, uint8_t *destination, int16_t destination_x,
    int16_t destination_y, uint8_t *linked_sections, uint16_t linked_base)
{
    int16_t section_height = src_signed_word(src_load_word(source + 6));
    uint16_t linked_offset;

    if (source_y < section_height) {
        int16_t bottom = src_signed_word((uint16_t)((int32_t)source_y + height));
        int16_t first_height;

        if (bottom <= section_height) {
            return 0;
        }
        first_height = src_signed_word((uint16_t)((int32_t)section_height - source_y));
        W1C_CALL(w1c_rect_copy_g3)(source, source_x, source_y, width,
                                          first_height, destination, destination_x,
                                          destination_y);
        destination_y = src_signed_word((uint16_t)((int32_t)destination_y + first_height));
        height = src_signed_word((uint16_t)((int32_t)height - first_height));
        source_y = 0;
    } else {
        source_y = src_signed_word((uint16_t)((int32_t)source_y - section_height));
    }

    linked_offset = src_load_word(source + 0x1c);
    source = linked_sections + (uint16_t)((int32_t)linked_offset - linked_base);
    W1C_CALL(w1c_rect_copy_g3)(source, source_x, source_y, width, height,
                                      destination, destination_x, destination_y);
    return 1;
}


static uint16_t dst_load_word(const uint8_t *bytes)
{
    return (uint16_t)((uint16_t)bytes[0] | ((uint16_t)bytes[1] << 8));
}

static int16_t dst_signed_word(uint16_t word)
{
    return word < 0x8000u ? (int16_t)word : (int16_t)((int32_t)word - 65536L);
}

int16_t w1_copy_rectangle_across_destination_sections(
    uint8_t *source, int16_t source_x, int16_t source_y, int16_t width,
    int16_t height, uint8_t *destination, int16_t destination_x,
    int16_t destination_y, uint8_t *linked_sections, uint16_t linked_base)
{
    int16_t section_height = dst_signed_word(dst_load_word(destination + 6));
    uint16_t linked_offset;

    if (destination_y < section_height) {
        int16_t bottom = dst_signed_word((uint16_t)((int32_t)destination_y + height));
        int16_t first_height;

        if (bottom <= section_height) {
            return 0;
        }
        first_height = dst_signed_word((uint16_t)((int32_t)section_height - destination_y));
        W1C_CALL(w1c_rect_copy_g3)(source, source_x, source_y, width,
                                          first_height, destination, destination_x,
                                          destination_y);
        source_y = first_height;
        destination_y = 0;
        linked_offset = dst_load_word(destination + 0x1c);
        height = dst_signed_word((uint16_t)((int32_t)height - first_height));
    } else {
        destination_y = dst_signed_word((uint16_t)((int32_t)destination_y - section_height));
        linked_offset = dst_load_word(destination + 0x1c);
    }

    destination = linked_sections + (uint16_t)((int32_t)linked_offset - linked_base);
    W1C_CALL(w1c_rect_copy_g3)(source, source_x, source_y, width, height,
                                      destination, destination_x, destination_y);
    return 1;
}


static uint16_t fill_planar_read_word(const uint8_t *bytes)
{
    return (uint16_t)(bytes[0] | ((uint16_t)bytes[1] << 8));
}

static void fill_planar_write_words(uint8_t *segment, uint16_t count, uint16_t value)
{
    uint16_t offset = 0;

    while (count != 0) {
        segment[offset] = (uint8_t)value;
        segment[(uint16_t)(offset + 1u)] = (uint8_t)(value >> 8);
        offset = (uint16_t)(offset + 2u);
        --count;
    }
}

void w1_fill_planar_picture(const uint8_t *picture, uint16_t color,
                           const uint8_t *mode_word, const uint8_t *plane_count,
                           uint8_t *plane0, uint8_t *plane1,
                           uint8_t *plane2, uint8_t *plane3)
{
    uint8_t *planes[4] = {plane0, plane1, plane2, plane3};
    uint16_t packed_color = W1C_CALL(w1c_replicate_color_g3)(color);
    uint16_t mode = fill_planar_read_word(mode_word);
    uint16_t count;

    if (mode <= 2u) {
        uint16_t count_planes = *plane_count;
        uint16_t plane;
        uint16_t color_bit = 1;

        if (count_planes == 0)
            return;

        count = (uint16_t)((uint32_t)fill_planar_read_word(picture + 6) *
                           fill_planar_read_word(picture + 8));
        for (plane = 0; plane < count_planes; ++plane) {
            uint8_t *segment = planes[plane];
            uint16_t value;

            W1C_CALL(w1c_select_display_plane)(plane);
            value = (color & color_bit) != 0 ? UINT16_MAX : 0;
            fill_planar_write_words(segment, count, value);
            color_bit = (uint16_t)(color_bit << 1);
        }
    } else {
        count = (uint16_t)((uint32_t)fill_planar_read_word(picture + 6) *
                           fill_planar_read_word(picture + 8));
        fill_planar_write_words(plane0, count, packed_color);
    }
}


static uint16_t rectxor_word(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static int rectxor_less(uint16_t a, uint16_t b)
{
    return (a ^ 0x8000u) < (b ^ 0x8000u);
}

static uint16_t rectxor_shift(uint16_t value, uint8_t count)
{
    uint32_t bits = value;
    count &= 31u;
    if ((value & 0x8000u) != 0)
        return (uint16_t)~((UINT32_C(0xffff) ^ bits) >> count);
    return (uint16_t)(bits >> count);
}

static uint8_t *rectxor_pixel(uint8_t *pixels, uint16_t base, uint16_t segment, uint16_t offset)
{
    uint32_t linear = ((uint32_t)segment << 4) + offset;
    return pixels + ((linear - ((uint32_t)base << 4)) & UINT32_C(0xfffff));
}

static const uint8_t *rectxor_part(const uint8_t *picture, const uint8_t *pictures, uint16_t base, uint16_t *row)
{
    uint16_t split = rectxor_word(picture + 6);
    if ((picture[0x1a] & 1u) != 0 && !rectxor_less(*row, split)) {
        *row = (uint16_t)(*row - split);
        return pictures + (uint16_t)(rectxor_word(picture + 0x1c) - base);
    }
    return picture;
}

static void rectxor_line(uint8_t *pixels, uint16_t base, uint16_t segment, uint16_t offset, uint16_t middle, uint8_t left, uint8_t right, uint8_t ink)
{
    *rectxor_pixel(pixels, base, segment, offset) ^= (uint8_t)(ink & left);
    ++offset;
    while (middle != 0) {
        *rectxor_pixel(pixels, base, segment, offset) ^= ink;
        ++offset;
        --middle;
    }
    *rectxor_pixel(pixels, base, segment, offset) ^= (uint8_t)(ink & right);
}

void w1_xor_picture_rectangle(const uint8_t *pictures, uint16_t picture_base, uint16_t picture_offset, const uint8_t *rectangle, uint16_t color, const uint8_t *mode, const uint8_t *screen, const uint8_t *tables, const uint8_t *alignment, const uint8_t *rows, const uint8_t *shift, uint8_t *pixels, uint16_t pixel_base)
{
    const uint8_t *picture = pictures + (uint16_t)(picture_offset - picture_base);
    uint16_t x = rectxor_word(rectangle);
    uint16_t first = rectxor_word(rectangle + 2);
    uint16_t length = rectxor_word(rectangle + 4);
    uint16_t end = (uint16_t)(first + rectxor_word(rectangle + 6));
    uint16_t mask = rectxor_word(alignment);
    uint16_t left_index = (uint16_t)(x & mask);
    uint8_t left = 0xff;
    int packed = rectxor_word(mode) == 0;

    if (left_index != 0) {
        x = (uint16_t)(x & (uint16_t)~mask);
        length = (uint16_t)(length + left_index);
        uint16_t table_offset = packed ? 0x10u : 0;
        left = tables[(uint16_t)(table_offset + left_index)];
    }
    uint16_t middle = (uint16_t)(rectxor_shift(length, *shift) - 1u);
    uint16_t right_index = (uint16_t)((uint16_t)(length + x) & rectxor_word(alignment));
    uint16_t table_offset = packed ? 0x14u : 0x08u;
    uint8_t right = tables[(uint16_t)(table_offset + right_index)];

    if (packed) {
        uint8_t ink = W1C_CALL(w1c_pack_span_color_g3)(color);
        if (!rectxor_less(first, end))
            return;

        if (picture_offset == W1C_SCREEN) {
            uint16_t column = rectxor_shift(x, *shift);
            for (uint16_t row = first; rectxor_less(row, end); ++row) {
                const uint8_t *page = pictures + (uint16_t)(rectxor_word(screen) - picture_base);
                uint16_t segment = rectxor_word(page + 0x18);
                uint16_t offset = (uint16_t)(rectxor_word(rows + (uint16_t)(row * 2u)) +
                    rectxor_word(page + 0x16) + column);
                rectxor_line(pixels, pixel_base, segment, offset, middle, left, right, ink);
            }
        } else {
            for (uint16_t row = first; rectxor_less(row, end); ++row) {
                uint16_t part_row = row;
                const uint8_t *part = rectxor_part(picture, pictures, picture_base, &part_row);
                uint16_t segment = rectxor_word(part + 10);
                uint16_t offset = (uint16_t)((uint32_t)rectxor_word(part + 8) * part_row * 2u + rectxor_shift(x, *shift));
                rectxor_line(pixels, pixel_base, segment, offset, middle, left, right, ink);
            }
        }
    } else {
        uint16_t color_bit = 1;
        uint8_t plane_count = picture[0x18];
        for (uint16_t plane = 0; plane < plane_count; ++plane) {
            W1C_CALL(w1c_select_display_plane)(plane);
            uint8_t ink = (color & color_bit) != 0 ? 0xffu : 0;
            for (uint16_t row = first; rectxor_less(row, end); ++row) {
                uint16_t part_row = row;
                const uint8_t *part = rectxor_part(picture, pictures, picture_base, &part_row);
                uint16_t segment = rectxor_word(part + 10u + plane * 2u);
                uint16_t offset = (uint16_t)((uint32_t)rectxor_word(part + 8) * part_row * 2u + rectxor_shift(x, *shift));
                rectxor_line(pixels, pixel_base, segment, offset, middle, left, right, ink);
            }
            color_bit = (uint16_t)(color_bit << 1);
        }
    }
}
