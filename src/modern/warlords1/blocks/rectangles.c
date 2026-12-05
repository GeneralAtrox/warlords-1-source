#include <stdint.h>

#include "block_hooks.h"
#include "block_words.h"

/* Rectangle tests: four words x, y, width, height. */

int16_t w1_rectangles_equal(const uint8_t *a, const uint8_t *b)
{
    for (uint16_t offset = 0; offset < 8u; offset += 2u) {
        uint16_t a_word = (uint16_t)((uint16_t)a[offset] |
                                    ((uint16_t)a[offset + 1u] << 8));
        uint16_t b_word = (uint16_t)((uint16_t)b[offset] |
                                    ((uint16_t)b[offset + 1u] << 8));
        if (a_word != b_word) {
            return 0;
        }
    }
    return 1;
}

int16_t w1_rectangle_contains_coordinates(const uint8_t *rectangle, int16_t x, int16_t y)
{
    uint16_t left_bits = (uint16_t)((uint16_t)rectangle[0] |
                                   ((uint16_t)rectangle[1] << 8));
    int32_t left = (int32_t)(left_bits ^ 0x8000u) - INT32_C(32768);
    if (x < left) {
        return 0;
    }

    uint16_t width_bits = (uint16_t)((uint16_t)rectangle[4] |
                                    ((uint16_t)rectangle[5] << 8));
    uint16_t right_bits = (uint16_t)((uint32_t)left_bits + width_bits);
    int32_t right = (int32_t)(right_bits ^ 0x8000u) - INT32_C(32768);
    if (x >= right) {
        return 0;
    }

    uint16_t top_bits = (uint16_t)((uint16_t)rectangle[2] |
                                  ((uint16_t)rectangle[3] << 8));
    int32_t top = (int32_t)(top_bits ^ 0x8000u) - INT32_C(32768);
    if (y < top) {
        return 0;
    }

    uint16_t height_bits = (uint16_t)((uint16_t)rectangle[6] |
                                     ((uint16_t)rectangle[7] << 8));
    uint16_t bottom_bits = (uint16_t)((uint32_t)top_bits + height_bits);
    int32_t bottom = (int32_t)(bottom_bits ^ 0x8000u) - INT32_C(32768);
    return (int16_t)(y < bottom);
}
