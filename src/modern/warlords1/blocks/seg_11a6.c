#include <stdint.h>

#include "block_words.h"

/* 11a6:047a. Remaps a four-plane picture in place through a 16-entry colour table (one byte per word entry).
   For each word position the 16 colour masks (pixels whose four plane bits equal that colour) come from the
   plane words as they were before the position was touched; each colour's pixels are then rewritten with the
   table's target colour, from colour 15 down to 0. Width and height are the picture's words at +6 and +8 (their
   16-bit product is the word count). Four planes only: the original reads stack garbage for fewer. */
void w1_remap_planar_picture_colors(const uint8_t *picture, const uint8_t *colors, uint8_t *plane0,
                                    uint8_t *plane1, uint8_t *plane2, uint8_t *plane3)
{
    uint8_t *const planes[4] = {plane0, plane1, plane2, plane3};
    uint16_t remaining = (uint16_t)(w1b_word(picture, 0, 6) * w1b_word(picture, 0, 8));
    uint16_t offset = 0;

    while (remaining != 0) {
        uint16_t source[4];
        for (unsigned plane = 0; plane < 4; ++plane) {
            source[plane] = w1b_word(planes[plane], 0, offset);
        }
        for (unsigned color = 16; color != 0;) {
            --color;
            uint16_t mask = 0xffffu;
            for (unsigned plane = 0; plane < 4; ++plane) {
                mask &= (color & (1u << plane)) != 0 ? source[plane] : (uint16_t)~source[plane];
            }
            uint8_t target = colors[2u * color];
            for (unsigned plane = 0; plane < 4; ++plane) {
                uint16_t old = w1b_word(planes[plane], 0, offset);
                w1b_put(planes[plane], 0, offset,
                        (uint16_t)((old & (uint16_t)~mask) | ((target & (1u << plane)) != 0 ? mask : 0u)));
            }
        }
        offset = (uint16_t)(offset + 2u);
        --remaining;
    }
}
