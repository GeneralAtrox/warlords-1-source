#include <stdint.h>

/* 3947:005f. Copies a rectangle of words from `source` to display rows: row n of the rectangle starts at
   destination_x plus word first_row + n of the scanline table (`rows`, DGROUP 0xb392). Segments are pointers to
   offset 0 of their buffers; the stride is in words and the offsets wrap at 16 bits. */
void w1_copy_words_to_display_scanlines(const uint8_t *source, uint16_t source_offset, int16_t source_stride,
                                        uint8_t *destination, uint16_t destination_x, int16_t first_row,
                                        int16_t width, int16_t height, const uint8_t *rows)
{
    uint16_t row = (uint16_t)first_row;
    uint16_t rows_left = (uint16_t)height;

    do {
        const uint8_t *entry = rows + (uint16_t)(row * 2u);
        uint16_t target = (uint16_t)(destination_x + (uint16_t)(entry[0] | (entry[1] << 8)));
        uint16_t from = source_offset;

        for (uint16_t words = (uint16_t)width; words != 0; --words) {
            destination[target] = source[from];
            destination[(uint16_t)(target + 1u)] = source[(uint16_t)(from + 1u)];
            target = (uint16_t)(target + 2u);
            from = (uint16_t)(from + 2u);
        }
        source_offset = (uint16_t)(source_offset + 2u * (uint16_t)source_stride);
        ++row;
    } while (--rows_left != 0);
}
