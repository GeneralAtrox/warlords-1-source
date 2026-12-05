#include <stdint.h>

#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r5g1.h"
#include "hooks_r5_g2.h"
#include "hooks_r6g1.h"
#include "hooks_r7_g5.h"
#include "hooks_r8d.h"

/* Board key dispatch (segment 1312). `ctl` is the block from DGROUP 9e70 (the current button index, the control
   descriptor address at 9e74 and the descriptor and button table behind it), `modal` the block from 0b94 (the
   modal flag at 0b94, the saved index at 0b9a, the mode word at 0b9c), `keypad` the words at b2e2 and b2e4. A
   button record is 0x16 bytes: visible word 1 at +6, left +8, top +10, width +12, height +14. */

#define CW(at) w1b_word(ctl, 0x9e70u, (uint16_t)(at))
#define BEST_NONE 0x7fffu

static uint16_t magnitude(uint16_t difference)
{
    const uint16_t sign = (uint16_t)((int16_t)difference >> 15);

    return (uint16_t)((difference ^ sign) - sign);
}

/* 1312:0a56. A key at the board: unless a dialog is modal, the map navigation keys (or, with a keypad order
   pending in b2e2/b2e4, the keypad army orders) take it first. Then Left/Shift+Tab, Right/Tab, Up and Down move
   the pointer and the current index to the nearest visible button in that direction (same row for sideways,
   nearest row and then nearest column for vertical); with no button found the feedback tone sounds. Up and Down
   also store the new index at 0b9a when the mode word (0b9c) is set. Enter presses the current button when the
   pointer is inside it, else moves the pointer into it. Returns 1 for a handled key, 0 for another. */
uint16_t w1_dispatch_board_key(int16_t key, uint8_t *ctl, uint8_t *modal, const uint8_t *keypad)
{
    const uint16_t descriptor = CW(0x9e74);
    const uint16_t base = CW(descriptor);
    const uint16_t current = (uint16_t)(CW(0x9e70) * 0x16u + base);
    const int16_t count = (int16_t)CW(CW((uint16_t)(descriptor + 4u)));
    uint16_t found = 0xffu;
    uint16_t best_row = BEST_NONE;
    uint16_t best_column = BEST_NONE;
    int16_t i;

    if (w1b_word(modal, 0x0b94u, 0x0b94u) == 0) {
        if (w1b_word(keypad, 0xb2e2u, 0xb2e2u) == 0 && w1b_word(keypad, 0xb2e2u, 0xb2e4u) == 0) {
            if (W1C_CALL(w1c_map_navigation_key_g13)(key) != 0) {
                return 1;
            }
        } else if (W1C_CALL(w1c_keypad_army_order_g13)(key) != 0) {
            return 1;
        }
    }
    if (key == 0x10f || key == 0x14b) {
        for (i = (int16_t)(count - 1); count != 0 && i >= 0; --i) {
            const uint16_t record = (uint16_t)(i * 0x16u + base);

            if (CW(record + 6u) == 1 && CW(record + 10u) == CW(current + 10u) && CW(record + 8u) < CW(current + 8u) &&
                (uint16_t)(CW(current + 8u) - CW(record + 8u)) < best_column) {
                best_column = (uint16_t)(CW(current + 8u) - CW(record + 8u));
                found = (uint16_t)i;
            }
        }
    } else if (key == 9 || key == 0x14d) {
        for (i = count; count != 0 && i > 0;) {
            const uint16_t record = (uint16_t)(--i * 0x16u + base);

            if (CW(record + 6u) == 1 && CW(record + 10u) == CW(current + 10u) && CW(current + 8u) < CW(record + 8u) &&
                (uint16_t)(CW(record + 8u) - CW(current + 8u)) < best_column) {
                best_column = (uint16_t)(CW(record + 8u) - CW(current + 8u));
                found = (uint16_t)i;
            }
        }
    } else if (key == 0x148 || key == 0x150) {
        for (i = count; count != 0 && i > 0;) {
            const uint16_t record = (uint16_t)(--i * 0x16u + base);
            uint16_t distance;
            uint16_t column;

            if (CW(record + 6u) != 1) {
                continue;
            }
            if (key == 0x148) {
                if (!(CW(record + 10u) < CW(current + 10u))) {
                    continue;
                }
                distance = (uint16_t)(CW(current + 10u) - CW(record + 10u));
            } else {
                if (!(CW(current + 10u) < CW(record + 10u))) {
                    continue;
                }
                distance = (uint16_t)(CW(record + 10u) - CW(current + 10u));
            }
            if (distance > best_row) {
                continue;
            }
            column = magnitude((uint16_t)(CW(current + 8u) - CW(record + 8u)));
            if (distance == best_row) {
                if ((int16_t)column < (int16_t)best_column) {
                    best_column = column;
                    found = (uint16_t)i;
                }
            } else {
                best_row = distance;
                best_column = column;
                found = (uint16_t)i;
            }
        }
    } else if (key == 0xd) {
        uint64_t rectangle = 0;
        uint8_t point[4];

        W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, CW(current + 8u), CW(current + 10u), CW(current + 12u),
                                              CW(current + 14u));
        W1C_CALL(w1c_window_rectangle_to_screen_g2)(&rectangle);
        if (W1C_CALL(w1c_board_pointer_in_rectangle_g2)(&rectangle) == 0) {
            const uint32_t focus = W1C_CALL(w1c_default_button_focus_g1)(ctl + (current - 0x9e70u));

            point[0] = (uint8_t)focus;
            point[1] = (uint8_t)(focus >> 8);
            point[2] = (uint8_t)(focus >> 16);
            point[3] = (uint8_t)(focus >> 24);
            W1C_CALL(w1c_window_point_to_screen_g1)(point);
            W1C_CALL(w1c_move_pointer_into_rectangle_g1)((uint8_t *)&rectangle,
                                                         (uint16_t)(point[0] | ((uint16_t)point[1] << 8)),
                                                         (uint16_t)(point[2] | ((uint16_t)point[3] << 8)));
        } else {
            W1C_CALL(w1c_activate_board_button_g13)(0);
        }
        return 1;
    } else {
        return 0;
    }
    if (found != 0xffu) {
        w1b_put(ctl, 0x9e70u, 0x9e70u, found);
        W1C_CALL(w1c_focus_pointer_on_board_button_g5)(ctl + ((uint16_t)(found * 0x16u + CW(CW(0x9e74))) - 0x9e70u));
        if ((key == 0x148 || key == 0x150) && w1b_word(modal, 0x0b94u, 0x0b9cu) != 0) {
            w1b_put(modal, 0x0b94u, 0x0b9au, found);
        }
        return 1;
    }
    W1C_CALL(w1c_play_feedback_tone_g1)();
    return 1;
}
