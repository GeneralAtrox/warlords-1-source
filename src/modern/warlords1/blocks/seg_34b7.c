#include <stdint.h>
#include "block_edition.h"

#include "block_words.h"

/* Drawing contexts (segment 34b7). The active context is a near pointer at DGROUP 0xae2e. Where a function
   reads through it, its block is the DGROUP bytes from 0xae2e on, so the cell and the context it points at
   are both in the block. A context's words: +2 and +4 the window origin, +0xa four bounds words, +0x3a the
   ink, +0x3c the default ink word, +0x3e the font. */
#define W1_ACTIVE_CONTEXT 0xae2eu

static uint16_t active_context(const uint8_t *cell)
{
    return w1b_word(cell, W1_ACTIVE_CONTEXT, W1_ACTIVE_CONTEXT);
}

/* 34b7:000e. The default context sits at DGROUP 0xacce; its picture reference and two bounds copies come from
   the eight bytes at 0x880e. `context` is the 0x3e bytes from 0xacce. */
void w1_initialize_default_drawing_context(const uint8_t *picture, uint8_t *context, uint8_t *active)
{
    const uint16_t anchor = W1C_ADDR(0xacceu, 0x9f6cu);
    w1b_put(context, anchor, W1C_ADDR(0xacceu, 0x9f6cu), W1C_SCREEN);
    for (uint16_t i = 0; i < 8u; ++i) {
        context[0x02u + i] = picture[i];
    }
    for (uint16_t i = 0; i < 8u; ++i) {
        context[0x0au + i] = picture[i];
    }
    w1b_put(context, anchor, W1C_ADDR(0xace0u, 0x9f7eu), 8u);
    w1b_put(context, anchor, W1C_ADDR(0xad08u, 0x9fa6u), 0u);
    w1b_put(context, anchor, W1C_ADDR(0xad0au, 0x9fa8u), 0xfu);
    w1b_put(active, W1_ACTIVE_CONTEXT, W1_ACTIVE_CONTEXT, W1C_ADDR(0xacceu, 0x9f6cu));
}

/* 34b7:01fa. Makes `context` active and returns the previous one. */
uint16_t w1_set_current_drawing_context(uint16_t context, uint8_t *current)
{
    const uint16_t previous = active_context(current);
    w1b_put(current, W1_ACTIVE_CONTEXT, W1_ACTIVE_CONTEXT, context);
    return previous;
}

/* 34b7:0214 */
uint16_t w1_get_current_drawing_context(const uint8_t *current)
{
    return active_context(current);
}

/* 34b7:0252. The context stack: DGROUP 0x85ec holds a near pointer into the stack; a pop steps it back one
   word and makes the saved context current. `stack` is the DGROUP bytes from 0x85ec up past the slots. */
uint16_t w1_set_current_drawing_context(uint16_t context, uint8_t *current);

void w1_pop_drawing_context(uint8_t *stack, uint8_t *current)
{
    const uint16_t anchor = W1C_ADDR(0x85ecu, 0x7abau);
    const uint16_t position = (uint16_t)(w1b_word(stack, anchor, anchor) - 2u);

    w1b_put(stack, anchor, anchor, position);
    (void)w1_set_current_drawing_context(w1b_word(stack, anchor, position), current);
}

/* 34b7:02b8. With a destination (a near pointer, 0 for none), copies the four words at +0xa of `context` (0
   for the active one) there and returns the destination; without one, returns +0xa of the active context.
   `dgroup` is the block from 0xae2e. */
uint16_t w1_get_drawing_context_field_block(uint16_t context, uint16_t destination, uint8_t *dgroup)
{
    const uint16_t active = active_context(dgroup);

    if (destination == 0) {
        return (uint16_t)(active + 10u);
    }
    const uint16_t source = (uint16_t)((context == 0 ? active : context) + 10u);
    for (uint16_t i = 0; i < 8u; i += 2u) {
        const uint16_t word = w1b_word(dgroup, W1_ACTIVE_CONTEXT, (uint16_t)(source + i));
        w1b_put(dgroup, W1_ACTIVE_CONTEXT, (uint16_t)(destination + i), word);
    }
    return destination;
}

static void translate_origin(uint8_t *point, const uint8_t *dgroup, int sign)
{
    const uint16_t window = active_context(dgroup);
    const uint16_t origin_x = w1b_word(dgroup, W1_ACTIVE_CONTEXT, (uint16_t)(window + 2u));
    const uint16_t origin_y = w1b_word(dgroup, W1_ACTIVE_CONTEXT, (uint16_t)(window + 4u));
    const uint16_t x = (uint16_t)(point[0] | (point[1] << 8));
    const uint16_t y = (uint16_t)(point[2] | (point[3] << 8));
    const uint16_t new_x = (uint16_t)(sign > 0 ? x + origin_x : x - origin_x);
    const uint16_t new_y = (uint16_t)(sign > 0 ? y + origin_y : y - origin_y);

    point[0] = (uint8_t)new_x;
    point[1] = (uint8_t)(new_x >> 8);
    point[2] = (uint8_t)new_y;
    point[3] = (uint8_t)(new_y >> 8);
}

/* 34b7:0308. A point (x, y words) from window to screen coordinates, in place. */
void w1_window_point_to_screen(uint8_t *point, const uint8_t *dgroup)
{
    translate_origin(point, dgroup, 1);
}

/* 34b7:0322. A point from screen to window coordinates. */
void w1_screen_point_to_window(uint8_t *point, const uint8_t *dgroup)
{
    translate_origin(point, dgroup, -1);
}

/* 34b7:033c. A rectangle (left, top, ...) moved to screen coordinates; the other two words stay. */
void w1_window_rectangle_to_screen(uint8_t *rectangle, const uint8_t *dgroup)
{
    translate_origin(rectangle, dgroup, 1);
}

/* 34b7:0356 */
void w1_screen_rectangle_to_window(uint8_t *rectangle, const uint8_t *dgroup)
{
    translate_origin(rectangle, dgroup, -1);
}

/* 34b7:0370. Stores the font pointer in the active context. */
void w1_set_active_bitmap_font(uint16_t font, uint8_t *dgroup)
{
    w1b_put(dgroup, W1_ACTIVE_CONTEXT, (uint16_t)(active_context(dgroup) + 0x3eu), font);
}
