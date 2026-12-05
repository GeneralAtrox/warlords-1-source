#ifndef WARLORDS1_SEG_HIT_H
#define WARLORDS1_SEG_HIT_H
#include <stdint.h>

#include "block_words.h"

/* 17f0:051e: the board pointer (DGROUP words 24a8 x, 24aa y) lies inside the rectangle x y w h. The sums wrap at
   16 bits and every comparison is signed. `pointer` is the block that starts at 24a8. */
static inline int w1b_pointer_in_rectangle(const uint8_t *pointer, int16_t x, int16_t y, int16_t w, int16_t h)
{
    int16_t px = (int16_t)w1b_word(pointer, 0x24a8u, 0x24a8u);
    int16_t py = (int16_t)w1b_word(pointer, 0x24a8u, 0x24aau);
    return y <= py && py < (int16_t)(uint16_t)(y + h) && x <= px && px < (int16_t)(uint16_t)(w + x);
}

#endif
