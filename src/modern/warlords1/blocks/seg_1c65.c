#include <stdint.h>

#include "block_words.h"
#include "hooks_group2.h"

/* The 1c65 board report helpers each start by asking the runtime for a checked stack frame
   (39e5:0264); that has no effect on game state. */

/* 1c65:000c. Frame set-up and tear-down only. */
void w1_sync_report_drawing(void)
{
}

/* 1c65:013c. Two arguments; the compiled body copies the second over the first and leaves. */
void w1_set_report_drawing_mode(int16_t first, int16_t second)
{
    first = second;
    (void)first;
}

/* 1c65:0158. Set the report ink: with the display mode word (8716h) zero the requested ink is first mapped
   through the word table at 375ch. The first argument is unused. */
void w1_set_report_palette_ink(int16_t unused, int16_t ink, const uint8_t *display_mode, const uint8_t *table)
{
    int16_t value = ink;

    (void)unused;
    if (w1b_word(display_mode, 0, 0) == 0) {
        value = (int16_t)w1b_word(table, 0x375cu, (uint16_t)(0x375cu + (uint16_t)(ink * 2)));
    }
    W1C_CALL(w1c_set_active_drawing_ink_g2)(value);
}

/* 1c65:018d. Measure a text with the bitmap font; returns its width (the callee also reports the height,
   which this function discards). The first and third arguments are unused. */
int16_t w1_measure_board_text(int16_t unused_first, const uint8_t *text, int16_t unused_third)
{
    int16_t width = 0, height = 0;

    (void)unused_first;
    (void)unused_third;
    W1C_CALL(w1c_measure_bitmap_text_g2)(text, &width, &height);
    return width;
}
