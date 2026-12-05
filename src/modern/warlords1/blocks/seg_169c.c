#include <stdint.h>

#include "block_words.h"

/* 169c:026e. A board button record (offsets in bytes): left 8, top 10, width 12, height 14, focus x 16,
   focus y 18. While both focus words are zero the focus is set to the button's centre. Returns focus x. */
uint16_t w1_cache_default_board_button_focus(uint8_t *button)
{
    if (w1b_word(button, 0, 0x10) == 0 && w1b_word(button, 0, 0x12) == 0) {
        w1b_put(button, 0, 0x10, (uint16_t)((w1b_word(button, 0, 0x0c) >> 1) + w1b_word(button, 0, 0x08)));
        w1b_put(button, 0, 0x12, (uint16_t)((w1b_word(button, 0, 0x0e) >> 1) + w1b_word(button, 0, 0x0a)));
    }
    return w1b_word(button, 0, 0x10);
}
