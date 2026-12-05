#include <stdint.h>

#include "block_words.h"
#include "hooks_r7_g4.h"

/* Board pointer areas (segment 1312), round 7 group 4. The area table descriptor is the word at ds:9e74 (see
   seg_1312.c): +2 the records, +6 the address of the count word; a record is 14 bytes: id, enabled, x, y, width,
   height words. */

/* 1312:1f84. Walks the pointer areas from the last to the first. For an enabled one (word +2 = 1) it builds the
   window rectangle (3435:0020) at the function's frame (ds:dfdc with one word argument), moves it to the screen
   (34b7:033c) and, when the pointer is inside it (17f0:051e) and the area's id is 2, orders the tactical player
   pixel with the event word (3232:000e, original). Answers 0. `board` is the block from ds:9e74. */
uint16_t w1_dispatch_held_tactical_pointer(uint16_t event_word, const uint8_t *board)
{
    uint16_t descriptor = w1b_word(board, 0x9e74u, 0x9e74u);
    uint16_t count = w1b_word(board, 0x9e74u, w1b_word(board, 0x9e74u, (uint16_t)(descriptor + 6u)));

    while (count != 0) {
        uint16_t record;

        --count;
        record = (uint16_t)(count * 14u + w1b_word(board, 0x9e74u, (uint16_t)(descriptor + 2u)));
        if (w1b_word(board, 0x9e74u, (uint16_t)(record + 2u)) != 1) {
            continue;
        }
        W1C_CALL(w1c_set_rectangle_word_g4)(0xdfdcu, w1b_word(board, 0x9e74u, (uint16_t)(record + 4u)),
                                            w1b_word(board, 0x9e74u, (uint16_t)(record + 6u)),
                                            w1b_word(board, 0x9e74u, (uint16_t)(record + 8u)),
                                            w1b_word(board, 0x9e74u, (uint16_t)(record + 10u)));
        W1C_CALL(w1c_rectangle_to_screen_word_g4)(0xdfdcu);
        if (W1C_CALL(w1c_pointer_in_rectangle_word_g4)(0xdfdcu) != 0 && w1b_word(board, 0x9e74u, record) == 2) {
            W1C_CALL(w1c_order_player_pixel_g4)(event_word);
        }
    }
    return 0;
}
