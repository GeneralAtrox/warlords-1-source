#include <stdint.h>

#include "block_words.h"

/* 16e8:09b4. The setup key poll's mixer: bump three DGROUP words (2494h, 9efah, 2492h), fold them into each
   other with the ordinary key code at b260h, and return the argument masked by the new 9efah word (the
   decompiler lost the argument and the result; the callers pass 3). */
uint16_t w1_mix_setup_poll_state(uint16_t mask, uint8_t *w2492, uint8_t *w2494, uint8_t *w9efa,
                                 const uint8_t *ordinary_key)
{
    w1b_put(w2494, 0, 0, (uint16_t)(w1b_word(w2494, 0, 0) + 1u));
    w1b_put(w9efa, 0, 0, (uint16_t)(w1b_word(w9efa, 0, 0) + 1u));
    w1b_put(w2492, 0, 0, (uint16_t)(w1b_word(w2492, 0, 0) + 1u));
    w1b_put(w2494, 0, 0, (uint16_t)(w1b_word(w2494, 0, 0) + w1b_word(w9efa, 0, 0) + w1b_word(w2492, 0, 0)));
    w1b_put(w9efa, 0, 0, (uint16_t)(w1b_word(w9efa, 0, 0) + w1b_word(ordinary_key, 0, 0) +
                                    w1b_word(w2494, 0, 0)));
    return (uint16_t)(mask & w1b_word(w9efa, 0, 0));
}

/* 16e8:1086. The stored mouse-availability word at 24b4h. */
uint16_t w1_get_board_mouse_available(const uint8_t *mouse_available)
{
    return w1b_word(mouse_available, 0, 0);
}
