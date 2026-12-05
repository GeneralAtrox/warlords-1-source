#include <stdint.h>

#include "block_words.h"
#include "hooks_group2.h"

/* Rectangles: four words left, top, width, height. Functions that return the rectangle pointer take its
   near address as `rectangle_offset` and return it (a C host pointer cannot stand for the DOS offset). */

/* 3435:0020 */
uint16_t w1_set_rectangle_bounds(uint8_t *rectangle, uint16_t rectangle_offset, uint16_t x, uint16_t y,
                                 uint16_t width, uint16_t height)
{
    w1b_put(rectangle, 0, 0, x);
    w1b_put(rectangle, 0, 2, y);
    w1b_put(rectangle, 0, 4, width);
    w1b_put(rectangle, 0, 6, height);
    return rectangle_offset;
}

/* 3435:0042. Move the origin by (dx, dy). */
uint16_t w1_translate_rectangle(uint8_t *rectangle, uint16_t rectangle_offset, int16_t dx, int16_t dy)
{
    w1b_put(rectangle, 0, 0, (uint16_t)(w1b_word(rectangle, 0, 0) + (uint16_t)dx));
    w1b_put(rectangle, 0, 2, (uint16_t)(w1b_word(rectangle, 0, 2) + (uint16_t)dy));
    return rectangle_offset;
}

/* 3435:0058. Move the origin by the margins and take twice each margin off the size. */
uint16_t w1_inset_rectangle(uint8_t *rectangle, uint16_t rectangle_offset, int16_t horizontal, int16_t vertical)
{
    w1b_put(rectangle, 0, 0, (uint16_t)(w1b_word(rectangle, 0, 0) + (uint16_t)horizontal));
    w1b_put(rectangle, 0, 2, (uint16_t)(w1b_word(rectangle, 0, 2) + (uint16_t)vertical));
    w1b_put(rectangle, 0, 4, (uint16_t)(w1b_word(rectangle, 0, 4) + (uint16_t)(-2 * horizontal)));
    w1b_put(rectangle, 0, 6, (uint16_t)(w1b_word(rectangle, 0, 6) + (uint16_t)(-2 * vertical)));
    return rectangle_offset;
}

/* 3435:007e. Whether the rectangle holds the point record (x, y): the coordinate test (3435:0156) runs
   as the original and its result is returned. */
int16_t w1_test_rectangle_contains_point(uint8_t *rectangle, const uint8_t *point)
{
    return W1C_CALL(w1c_rectangle_contains_point_g2)(rectangle, (int16_t)w1b_word(point, 0, 0),
                                                     (int16_t)w1b_word(point, 0, 2));
}

/* 3435:0096. The bounding box of two points, through set_rectangle_bounds in the order min x, min y,
   max x, max y (signed comparisons; equal x takes the second point as the minimum). */
void w1_store_point_coordinate_extents(const uint8_t *first, const uint8_t *second, uint8_t *rectangle)
{
    int16_t min_x = (int16_t)w1b_word(first, 0, 0), max_x = (int16_t)w1b_word(second, 0, 0);
    int16_t min_y, max_y;

    if (max_x <= min_x) {
        min_x = (int16_t)w1b_word(second, 0, 0);
        max_x = (int16_t)w1b_word(first, 0, 0);
    }
    if ((int16_t)w1b_word(first, 0, 2) < (int16_t)w1b_word(second, 0, 2)) {
        min_y = (int16_t)w1b_word(first, 0, 2);
        max_y = (int16_t)w1b_word(second, 0, 2);
    } else {
        min_y = (int16_t)w1b_word(second, 0, 2);
        max_y = (int16_t)w1b_word(first, 0, 2);
    }
    W1C_CALL(w1c_set_rectangle_bounds_g2)((uint64_t *)(void *)rectangle, (uint16_t)min_x, (uint16_t)min_y,
                                          (uint16_t)max_x, (uint16_t)max_y);
}

/* 3435:013a. 1 when the width or the height (signed words at +4 and +6) is zero or negative. */
int16_t w1_rectangle_is_empty(const uint8_t *rectangle)
{
    return (int16_t)((int16_t)w1b_word(rectangle, 0, 4) <= 0 || (int16_t)w1b_word(rectangle, 0, 6) <= 0);
}
