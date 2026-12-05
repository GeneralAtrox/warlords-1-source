#include <stdint.h>

#include "block_hooks.h"
#include "block_io.h"

/* Picture rectangle copy of segment 37bd (EGA planar pictures). w1c_select_display_plane is the plane select
   (366c:0014) defined in seg_37bd.c. */
W1C_CALLEE(uint16_t, w1c_select_display_plane, (uint16_t plane));
W1C_CALLEE_HOOK(void, w1c_ega_write_mode_g3, (int16_t mode))
W1C_CALLEE_HOOK(void, w1c_ega_latch_g3, (void))
W1C_CALLEE_HOOK(void, w1c_unaligned_copy_g3, (uint8_t *source, int16_t source_x, int16_t source_y, uint16_t width, int16_t height, uint8_t *destination, uint16_t destination_x, int16_t destination_y))


static uint16_t rectcopy_word(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint16_t rectcopy_shift(uint16_t value, uint8_t count)
{
    uint32_t bits = value;
    count &= 31u;
    if ((value & 0x8000u) != 0)
        return (uint16_t)~((UINT32_C(0xffff) ^ bits) >> count);
    return (uint16_t)(bits >> count);
}

static uint16_t rectcopy_signed_byte(uint8_t value)
{
    return (uint16_t)((value & 0x80u) != 0 ? 0xff00u | value : value);
}

static uint8_t *rectcopy_pixel(uint8_t *pixels, uint16_t base, uint16_t segment, uint16_t offset)
{
    uint32_t linear = ((uint32_t)segment << 4) + offset;
    return pixels + ((linear - ((uint32_t)base << 4)) & UINT32_C(0xfffff));
}

static const uint8_t *rectcopy_part(const uint8_t *picture, const uint8_t *children, uint16_t child_base, uint16_t *row)
{
    uint16_t split = rectcopy_word(picture + 6);
    if ((picture[0x1a] & 1u) != 0 && (*row ^ 0x8000u) >= (split ^ 0x8000u)) {
        *row = (uint16_t)(*row - split);
        return children + (uint16_t)(rectcopy_word(picture + 0x1c) - child_base);
    }
    return picture;
}

void w1_copy_picture_rectangle_unaligned(const uint8_t *source, int16_t source_x, int16_t source_y, uint16_t width, int16_t height, const uint8_t *destination, uint16_t destination_x, int16_t destination_y, const uint8_t *tables, const uint8_t *alignment, const uint8_t *byte_pixels, const uint8_t *shift, const uint8_t *children, uint16_t child_base, uint8_t *pixels, uint16_t pixel_base)
{
    uint16_t destination_bits = (uint16_t)(destination_x & rectcopy_word(alignment));
    uint16_t width_bits = (uint16_t)(width & rectcopy_word(alignment));
    uint16_t byte_count = rectcopy_shift(width, *shift);

    for (uint16_t plane = 0; plane < source[0x18]; ++plane) {
        W1C_CALL(w1c_select_display_plane)(plane);

        uint16_t source_row = (uint16_t)source_y;
        const uint8_t *source_part = rectcopy_part(source, children, child_base, &source_row);
        uint16_t source_segment = rectcopy_word(source_part + 10u + plane * 2u);
        uint16_t source_offset = (uint16_t)((uint32_t)rectcopy_word(source_part + 8) * source_row * 2u +
            rectcopy_shift((uint16_t)source_x, *shift));

        uint16_t destination_row = (uint16_t)destination_y;
        const uint8_t *destination_part = rectcopy_part(destination, children, child_base, &destination_row);
        uint16_t destination_segment = rectcopy_word(destination_part + 10u + plane * 2u);
        uint16_t destination_offset = (uint16_t)((uint32_t)rectcopy_word(destination_part + 8) * destination_row * 2u +
            rectcopy_shift(destination_x, *shift));

        uint16_t source_stride = (uint16_t)(rectcopy_word(source + 8) * 2u);
        uint16_t destination_stride = (uint16_t)(rectcopy_word(destination + 8) * 2u);
        if (height != 0) {
            uint8_t width_mask = tables[(uint16_t)(0x08u + width_bits)];
            uint8_t destination_shift = (uint8_t)destination_bits;
            uint8_t tail = (uint8_t)((uint8_t)width_bits + destination_shift);
            uint16_t rows = (uint16_t)height;

            do {
                uint16_t src_offset = source_offset;
                uint16_t dst_offset = destination_offset;
                uint16_t count = byte_count;
                uint8_t *dst = rectcopy_pixel(pixels, pixel_base, destination_segment, dst_offset);
                uint8_t carry = (uint8_t)(tables[(uint16_t)(0x08u + destination_bits)] & *dst);

                while (count != 0) {
                    uint8_t value = *rectcopy_pixel(pixels, pixel_base, source_segment, src_offset);
                    uint8_t carry_mask = tables[destination_bits];
                    uint8_t carry_shift = tables[(uint16_t)(0x18u + destination_bits)];
                    dst = rectcopy_pixel(pixels, pixel_base, destination_segment, dst_offset);
                    *dst = (uint8_t)((rectcopy_shift(rectcopy_signed_byte(value), destination_shift) &
                        tables[(uint16_t)(0x10u + destination_bits)]) | carry);
                    ++src_offset;
                    ++dst_offset;
                    --count;
                    carry = (uint8_t)((uint32_t)(value & carry_mask) << (carry_shift & 31u));
                }

                if (rectcopy_word(alignment) < tail) {
                    uint16_t index = (uint16_t)(tail - rectcopy_word(byte_pixels));
                    uint8_t value = *rectcopy_pixel(pixels, pixel_base, source_segment, src_offset);
                    uint8_t carry_mask = tables[destination_bits];
                    uint8_t carry_shift = tables[(uint16_t)(0x18u + destination_bits)];
                    uint8_t edge_mask = tables[(uint16_t)(0x08u + index)];
                    dst = rectcopy_pixel(pixels, pixel_base, destination_segment, dst_offset);
                    *dst = (uint8_t)((rectcopy_shift(rectcopy_signed_byte(value), destination_shift) &
                        tables[(uint16_t)(0x10u + destination_bits)]) | carry);
                    dst = rectcopy_pixel(pixels, pixel_base, destination_segment, (uint16_t)(dst_offset + 1u));
                    uint8_t edge = (uint8_t)((uint32_t)(value & carry_mask) << (carry_shift & 31u));
                    *dst = (uint8_t)((*dst & tables[(uint16_t)(0x10u + index)]) | (edge & edge_mask));
                } else if (tail != 0) {
                    if (width_bits != 0) {
                        uint8_t value = *rectcopy_pixel(pixels, pixel_base, source_segment, src_offset);
                        carry = (uint8_t)(carry | rectcopy_shift((uint16_t)(rectcopy_signed_byte(value) & width_mask), destination_shift));
                    }
                    dst = rectcopy_pixel(pixels, pixel_base, destination_segment, dst_offset);
                    *dst = (uint8_t)((*dst & tables[0x10u + tail]) | carry);
                }

                source_offset = (uint16_t)(source_offset + source_stride);
                destination_offset = (uint16_t)(destination_offset + destination_stride);
                --rows;
            } while (rows != 0);
        }
    }
}

/* 37bd:01ba. Copies a rectangle between planar pictures. Byte-aligned rectangles (x and width multiples of 8)
   are copied byte by byte, either through one segment per picture (EGA write mode and latch set up by
   366c:0043 and 366c:0036, both run as the original) when each picture's first two plane segments are equal, or
   plane by plane; anything else goes to the unaligned copy (37bd:04ce, run as the original). The blocks are as
   for w1_copy_picture_rectangle_unaligned: `shift` is the byte at DGROUP b8a2h, `children` the lower picture
   sections from `child_base`, `pixels` video memory from segment `pixel_base`. */
void w1_copy_picture_rectangle(uint8_t *source, int16_t source_x, int16_t source_y, uint16_t width, int16_t height, uint8_t *destination, uint16_t destination_x, int16_t destination_y, const uint8_t *shift, const uint8_t *children, uint16_t child_base, uint8_t *pixels, uint16_t pixel_base)
{
    uint16_t bytes, row_source, row_destination;
    const uint8_t *source_part, *destination_part;

    if (((uint16_t)source_x & 7u) != 0 || (width & 7u) != 0 || (destination_x & 7u) != 0) {
        W1C_CALL(w1c_unaligned_copy_g3)(source, source_x, source_y, width, height, destination, destination_x, destination_y);
        return;
    }
    bytes = rectcopy_shift(width, *shift);
    row_source = (uint16_t)source_y;
    row_destination = (uint16_t)destination_y;
    if (rectcopy_word(source + 10) == rectcopy_word(source + 12) && rectcopy_word(destination + 10) == rectcopy_word(destination + 12)) {
        uint16_t segment_source, segment_destination, from, to, rows;

        W1C_CALL(w1c_ega_write_mode_g3)(1);
        W1C_CALL(w1c_ega_latch_g3)();
        source_part = rectcopy_part(source, children, child_base, &row_source);
        segment_source = rectcopy_word(source_part + 10);
        from = (uint16_t)((uint32_t)rectcopy_word(source_part + 8) * row_source * 2u + rectcopy_shift((uint16_t)source_x, *shift));
        destination_part = rectcopy_part(destination, children, child_base, &row_destination);
        segment_destination = rectcopy_word(destination_part + 10);
        to = (uint16_t)((uint32_t)rectcopy_word(destination_part + 8) * row_destination * 2u + rectcopy_shift(destination_x, *shift));
        for (rows = (uint16_t)height; rows != 0; --rows) {
            uint16_t count;

            for (count = bytes; count != 0; --count) {
                *rectcopy_pixel(pixels, pixel_base, segment_destination, to) = *rectcopy_pixel(pixels, pixel_base, segment_source, from);
                ++from;
                ++to;
            }
            to = (uint16_t)(to + rectcopy_word(destination + 8) * 2u - bytes);
            from = (uint16_t)(from + rectcopy_word(source + 8) * 2u - bytes);
        }
        W1C_CALL(w1c_ega_write_mode_g3)(0);
        return;
    }
    for (uint16_t plane = 0; plane < source[0x18]; ++plane) {
        uint16_t segment_source, segment_destination, from, to, rows;

        row_source = (uint16_t)source_y;
        row_destination = (uint16_t)destination_y;
        W1C_CALL(w1c_select_display_plane)(plane);
        source_part = rectcopy_part(source, children, child_base, &row_source);
        segment_source = rectcopy_word(source_part + 10u + plane * 2u);
        from = (uint16_t)((uint32_t)rectcopy_word(source_part + 8) * row_source * 2u + rectcopy_shift((uint16_t)source_x, *shift));
        destination_part = rectcopy_part(destination, children, child_base, &row_destination);
        segment_destination = rectcopy_word(destination_part + 10u + plane * 2u);
        to = (uint16_t)((uint32_t)rectcopy_word(destination_part + 8) * row_destination * 2u + rectcopy_shift(destination_x, *shift));
        for (rows = (uint16_t)height; rows != 0; --rows) {
            uint16_t count;

            for (count = bytes; count != 0; --count) {
                *rectcopy_pixel(pixels, pixel_base, segment_destination, to) = *rectcopy_pixel(pixels, pixel_base, segment_source, from);
                ++from;
                ++to;
            }
            to = (uint16_t)(to + rectcopy_word(destination + 8) * 2u - bytes);
            from = (uint16_t)(from + rectcopy_word(source + 8) * 2u - bytes);
        }
    }
}
