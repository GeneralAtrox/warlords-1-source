#include <stdint.h>

#include "hooks_r7_g5.h"
#include "hooks_r8c.h"

/* Tactical focus keys (segment 1a12), round 8 batch c. The focus is the words ds:af04 (x, 0..155) and ds:af00
   (y, 0..108). */

static uint16_t w1_word(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static void w1_set_word(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

static void focus_less(uint8_t *coordinate)
{
    if (w1_word(coordinate) != 0) {
        w1_set_word(coordinate, (uint16_t)(w1_word(coordinate) - 1));
    }
}

static void focus_more(uint8_t *coordinate, uint16_t last)
{
    if (w1_word(coordinate) != last) {
        w1_set_word(coordinate, (uint16_t)(w1_word(coordinate) + 1));
    }
}

/* 1a12:0a84. Move the focus one square: 0 left, 1 right, 2 up, 3 down, 4 up-left, 5 down-left, 6 up-right,
   7 down-right (an edge holds that axis); any other direction (unsigned) moves nothing. Then redraw the tactical
   view (1a12:0214, original) and return 1. */
int16_t w1_step_tactical_focus_r8c(int16_t direction, uint8_t *focus_x, uint8_t *focus_y)
{
    switch ((uint16_t)direction) {
    case 0: focus_less(focus_x); break;
    case 1: focus_more(focus_x, 0x9b); break;
    case 2: focus_less(focus_y); break;
    case 3: focus_more(focus_y, 0x6c); break;
    case 4: focus_less(focus_x); focus_less(focus_y); break;
    case 5: focus_less(focus_x); focus_more(focus_y, 0x6c); break;
    case 6: focus_more(focus_x, 0x9b); focus_less(focus_y); break;
    case 7: focus_more(focus_x, 0x9b); focus_more(focus_y, 0x6c); break;
    default: break;
    }
    (void)W1C_CALL(w1c_redraw_tactical_view_g5)();
    return 1;
}

/* 1a12:0cb4. Keypad digits 1-4 and 6-9 step the focus (1a12:0a84) towards their compass point; Home, PgUp, End
   and PgDn (extended codes 147h 149h 14fh 151h) page the view (1a12:0b1c). Returns 1 for those keys, else 0. */
int16_t w1_dispatch_map_navigation_key_r8c(int16_t key)
{
    static const int8_t steps[10] = {-1, 6, 1, 7, 2, -1, 3, 4, 0, 5};

    if (key >= 0x31 && key <= 0x39 && steps[key - 0x30] >= 0) {
        (void)W1C_CALL(w1c_step_tactical_focus_r8c)(steps[key - 0x30]);
        return 1;
    }
    switch (key) {
    case 0x147: (void)W1C_CALL(w1c_page_tactical_view_r8c)(2); return 1;
    case 0x149: (void)W1C_CALL(w1c_page_tactical_view_r8c)(0); return 1;
    case 0x14f: (void)W1C_CALL(w1c_page_tactical_view_r8c)(3); return 1;
    case 0x151: (void)W1C_CALL(w1c_page_tactical_view_r8c)(1); return 1;
    default: return 0;
    }
}
