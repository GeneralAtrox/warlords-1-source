#include <stdint.h>

#include "block_words.h"

/* 34ef:0000. Sets the active drawing context's ink (+0x3a) and returns the old one. `dgroup` is the block
   from 0xae2e, which holds the active-context cell and the context. */
uint16_t w1_set_active_drawing_ink(uint16_t ink, uint8_t *dgroup)
{
    const uint16_t cell = 0xae2eu;
    const uint16_t address = (uint16_t)(w1b_word(dgroup, cell, cell) + 0x3au);
    const uint16_t previous = w1b_word(dgroup, cell, address);

    w1b_put(dgroup, cell, address, ink);
    return previous;
}
