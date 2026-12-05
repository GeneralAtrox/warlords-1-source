#include <stdint.h>

#include "block_hooks.h"
#include "hooks_r6_g3.h"

/* 3587:016a. Format text (the format string and the stack words that follow it, here two) with 39e5:251c into a
   160-byte local and draw it at (x, y) with the bitmap font (3587:0138). */
void w1_draw_formatted_bitmap_text(int16_t x, int16_t y, const uint8_t *format, uint16_t first, uint16_t second)
{
    uint8_t text[160] = {0};
    uint8_t arguments[4];

    arguments[0] = (uint8_t)first;
    arguments[1] = (uint8_t)(first >> 8);
    arguments[2] = (uint8_t)second;
    arguments[3] = (uint8_t)(second >> 8);
    W1C_CALL(w1c_format_text_g3)(text, format, arguments);
    W1C_CALL(w1c_draw_bitmap_text_g3)(x, y, text);
}
