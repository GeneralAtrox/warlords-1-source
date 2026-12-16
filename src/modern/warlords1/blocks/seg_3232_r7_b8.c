#include <stdint.h>
#include "block_edition.h"

#include "hooks_r7_g8.h"

/* 3232:019a. Keyboard confirmation at the focused tile (words af00h and af04h). If board button 27 is not pressed
   the tile is handled first (2f0e:0002). With button 2 not pressed: a city of the active side (byte 7ea6h against
   the city record's owner byte at +19h; the records are 100 bytes from 4632h, found by 1b90:00b6) at the tile
   becomes the selected city (word 737eh) and its production review opens (1312:226a). With button 2 pressed the
   board mode (word bc2eh, far data segment) decides: 3 runs the tile command with the argument (2b32:036a) when
   the review flag (2a04h) is clear, 5 inspects the tile (2d3c:088e) under the same condition, 4 and others do
   nothing. `cities` is the block from 4632h (8000 bytes). */
void w1_dispatch_focused_tile_action(uint16_t argument, const uint8_t *focus_x, const uint8_t *focus_y,
                                     uint8_t *selected_city, const uint8_t *turn, const uint8_t *review,
                                     const uint8_t *mode, const uint8_t *cities)
{
    uint16_t x = w1b_word(focus_x, 0, 0);
    uint16_t y = w1b_word(focus_y, 0, 0);

    if (W1C_CALL(w1c_get_board_button_state_g1)(0x1b) == 0) {
        W1C_CALL(w1c_handle_tile_g8)(x, y);
    }
    if (W1C_CALL(w1c_get_board_button_state_g1)(2) == 0) {
        uint16_t city = W1C_CALL(w1c_city_at_tile_g8)(x, y);

        if (city != 0 && cities[(uint16_t)(city - W1C_ADDR(0x4632u, 0x3a90u)) + 0x19u] == *turn) {
            w1b_put(selected_city, 0, 0, city);
            W1C_CALL(w1c_open_review_g8)(city);
        }
        return;
    }
    switch (w1b_word(mode, 0, 0)) {
    case 3:
        if (w1b_word(review, 0, 0) == 0) {
            W1C_CALL(w1c_tile_command_g8)(argument);
        }
        break;
    case 5:
        if (w1b_word(review, 0, 0) == 0) {
            W1C_CALL(w1c_inspect_tile_g8)(x, y);
        }
        break;
    default:
        break;
    }
}
