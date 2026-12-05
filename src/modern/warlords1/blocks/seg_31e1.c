#include <stdint.h>

#include "block_words.h"

/* 31e1:003e. The board cursor shape word at 8326h. */
uint16_t w1_get_board_cursor_shape(const uint8_t *cursor_shape)
{
    return w1b_word(cursor_shape, 0, 0);
}

/* 31e1:04b0. Fallback attack direction from the cursor shape: shapes 0..10 index the word table at 8400h,
   shape 12 indexes it with the attack sector word (the first word of the segment held at 93a4h), any other
   shape gives 8. The index doubles in 16 bits, so the table address wraps. `table` is the DGROUP bytes
   from 8400h. */
uint16_t w1_get_attack_direction_from_cursor(const uint8_t *cursor_shape, const uint8_t *attack_sector,
                                             const uint8_t *table)
{
    int16_t shape = (int16_t)w1b_word(cursor_shape, 0, 0);
    uint16_t index;

    if (shape == 12) {
        index = w1b_word(attack_sector, 0, 0);
    } else if (shape < 0 || shape > 10) {
        return 8;
    } else {
        index = (uint16_t)shape;
    }
    return w1b_word(table, 0x8400u, (uint16_t)(0x8400u + (uint16_t)(index * 2u)));
}

/* 31e1:051a. The cursor shape word, saved by the war notice. */
uint16_t w1_get_board_notice_cursor_shape(const uint8_t *cursor_shape)
{
    return w1b_word(cursor_shape, 0, 0);
}
