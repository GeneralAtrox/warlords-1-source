#include <stdint.h>

#include "block_words.h"
#include "hooks_group2.h"

/* 26d5:050c. Faction setup menu hit test with the board pointer: Start (216,137,108x18) gives 15, Continue
   (48,137,108x18) gives 16 when the saved-game word (b28ch) is nonzero, otherwise the first of the eight
   rows (x 30, y from the word table at 3ee0h, 314x15, moved to the screen by the window origin) holding
   the pointer gives its index; no hit gives -1. The pointer test and the window conversion run as the
   original callees, so they reach the pointer and window globals themselves. */
int16_t w1_hit_test_faction_setup_menu(const uint8_t *row_y, const uint8_t *saved_game)
{
    uint64_t rectangle = 0;

    W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0xd8, 0x89, 0x6c, 0x12);
    if (W1C_CALL(w1c_board_pointer_in_rectangle_g2)(&rectangle) != 0) {
        return 0x0f;
    }
    if (w1b_word(saved_game, 0, 0) != 0) {
        W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0x30, 0x89, 0x6c, 0x12);
        if (W1C_CALL(w1c_board_pointer_in_rectangle_g2)(&rectangle) != 0) {
            return 0x10;
        }
    }
    for (int16_t row = 0; row < 8; ++row) {
        W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0x1e, w1b_word(row_y, 0, (uint16_t)(2 * row)),
                                              0x13a, 0x0f);
        W1C_CALL(w1c_window_rectangle_to_screen_g2)(&rectangle);
        if (W1C_CALL(w1c_board_pointer_in_rectangle_g2)(&rectangle) != 0) {
            return row;
        }
    }
    return -1;
}
