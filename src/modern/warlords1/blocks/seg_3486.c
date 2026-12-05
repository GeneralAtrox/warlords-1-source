#include <stdint.h>

#include "block_words.h"

/* 3486:016c. Exchange two words; both are read before either is written, then the first is stored first
   (the same order as the original when the words overlap). */
void w1_swap_words(uint8_t *first, uint8_t *second)
{
    uint16_t a = w1b_word(first, 0, 0);
    uint16_t b = w1b_word(second, 0, 0);

    w1b_put(first, 0, 0, b);
    w1b_put(second, 0, 0, a);
}
