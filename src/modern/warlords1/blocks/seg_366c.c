#include <stdint.h>

/* Masked word copies (segment 366c). Each pixel word is dest = (dest & mask) | (source & ~mask): set mask
   bits keep the destination, clear bits copy the source. A DOS segment argument is a pointer to the start of
   its buffer here (offset 0 of the segment); offsets and strides are words and wrap at 16 bits. Rows and
   words are counted do-while, so a count of zero would run 65536 times, as in the original. */

static void masked_words(const uint8_t *source, uint16_t source_offset, uint8_t *destination,
                         uint16_t destination_offset, const uint8_t *mask, uint16_t mask_offset, uint16_t width)
{
    uint16_t words = width;

    do {
        for (int byte = 0; byte < 2; ++byte) {
            const uint8_t keep = mask[(uint16_t)(mask_offset + byte)];
            destination[(uint16_t)(destination_offset + byte)] = (uint8_t)(
                (destination[(uint16_t)(destination_offset + byte)] & keep) |
                (source[(uint16_t)(source_offset + byte)] & (uint8_t)~keep));
        }
        source_offset = (uint16_t)(source_offset + 2u);
        destination_offset = (uint16_t)(destination_offset + 2u);
        mask_offset = (uint16_t)(mask_offset + 2u);
    } while (--words != 0);
}

/* 366c:0055. Destination rows come from the display scanline table (`rows`, DGROUP 0xb392): row n of the
   rectangle is at destination_x plus table word first_row + n. */
void w1_draw_masked_words_to_screen_plane(const uint8_t *source, uint16_t source_offset, int16_t source_stride,
                                          uint8_t *destination, uint16_t destination_x, int16_t first_row,
                                          int16_t width, int16_t height, const uint8_t *mask,
                                          uint16_t mask_offset, int16_t mask_stride, const uint8_t *rows)
{
    uint16_t row = (uint16_t)first_row;
    uint16_t rows_left = (uint16_t)height;

    do {
        const uint8_t *entry = rows + (uint16_t)(row * 2u);
        const uint16_t line = (uint16_t)(entry[0] | (entry[1] << 8));

        masked_words(source, source_offset, destination, (uint16_t)(destination_x + line), mask, mask_offset,
                     (uint16_t)width);
        source_offset = (uint16_t)(source_offset + 2u * (uint16_t)source_stride);
        mask_offset = (uint16_t)(mask_offset + 2u * (uint16_t)mask_stride);
        ++row;
    } while (--rows_left != 0);
}

/* 366c:00ea. Source, destination and mask each have their own segment, offset and stride. */
void w1_masked_copy_words_separate_segments(const uint8_t *source, uint16_t source_offset, int16_t source_stride,
                                            uint8_t *destination, uint16_t destination_offset,
                                            int16_t destination_stride, int16_t width, int16_t height,
                                            const uint8_t *mask, uint16_t mask_offset, int16_t mask_stride)
{
    uint16_t rows_left = (uint16_t)height;

    do {
        masked_words(source, source_offset, destination, destination_offset, mask, mask_offset, (uint16_t)width);
        source_offset = (uint16_t)(source_offset + 2u * (uint16_t)source_stride);
        destination_offset = (uint16_t)(destination_offset + 2u * (uint16_t)destination_stride);
        mask_offset = (uint16_t)(mask_offset + 2u * (uint16_t)mask_stride);
    } while (--rows_left != 0);
}

/* 366c:016b. The same with one shared segment. */
void w1_masked_copy_words_single_segment(uint8_t *segment, uint16_t source_offset, int16_t source_stride,
                                         uint16_t destination_offset, int16_t destination_stride, int16_t width,
                                         int16_t height, uint16_t mask_offset, int16_t mask_stride)
{
    uint16_t rows_left = (uint16_t)height;

    do {
        /* Each word is read whole, then written whole, as the original's one-word store does. */
        uint16_t source = source_offset, destination = destination_offset, mask = mask_offset;
        uint16_t words = (uint16_t)width;

        do {
            uint8_t result[2];
            for (int byte = 0; byte < 2; ++byte) {
                const uint8_t keep = segment[(uint16_t)(mask + byte)];
                result[byte] = (uint8_t)((segment[(uint16_t)(destination + byte)] & keep) |
                                         (segment[(uint16_t)(source + byte)] & (uint8_t)~keep));
            }
            segment[destination] = result[0];
            segment[(uint16_t)(destination + 1u)] = result[1];
            source = (uint16_t)(source + 2u);
            destination = (uint16_t)(destination + 2u);
            mask = (uint16_t)(mask + 2u);
        } while (--words != 0);
        source_offset = (uint16_t)(source_offset + 2u * (uint16_t)source_stride);
        destination_offset = (uint16_t)(destination_offset + 2u * (uint16_t)destination_stride);
        mask_offset = (uint16_t)(mask_offset + 2u * (uint16_t)mask_stride);
    } while (--rows_left != 0);
}
