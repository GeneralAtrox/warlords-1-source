#include <stdint.h>
#include "block_edition.h"

#include "block_words.h"
#include "hooks_r5_g2.h"
#include "hooks_group2.h"
#include "hooks_r5g1.h"
#include "hooks_r6_g2.h"
#include "hooks_r6_g3.h"
#include "hooks_r6g1.h"
#include "hooks_r7_g5.h"
#include "menu_r7.h"

/* Board pull-down menu keys and run loop (segment 1583); the blocks are those of menu_r7.h. `bar` is the menu bar
   (the descriptor at 1f50h, a pointer into `desc`): heading table +0, action table +2, heading count +4, action
   count +6, and the shared state +8. */

#define BARAD ((uint16_t)((bar) - desc + W1C_ADDR(0x1f50u, 0x1688u)))
#define BAR(offset) MW(BARAD + (offset))

/* The index of the last heading record whose id is the stored heading (state +26); -1 when none or no records. */
static int16_t stored_heading_index(const W1Menu *m, uint16_t bar)
{
    uint16_t count = w1m_word(m, (uint16_t)(bar + 4u));

    for (uint16_t i = count; i != 0;) {
        --i;
        if (w1m_word(m, (uint16_t)(i * 0x26u + w1m_word(m, bar))) == w1m_word(m, (uint16_t)(w1m_word(m, 0x9e78u) + 0x26u))) {
            return (int16_t)i;
        }
    }
    return -1;
}

/* 1583:0308. A key in the open menu. Enter (0dh) enters the shown heading and row (state +2a, +2c) and ends the
   menu (mode +24 = 3); Escape ends it and sets the cancel word at ds:1ab4; Up (148h) and Down (150h) move the
   keyboard row (+28) to the previous or next row whose top is not ff; Left (14bh) and Right (14dh) switch to the
   neighbouring heading, taking its first available row. A move that cannot happen sounds the feedback tone. */
void w1_dispatch_open_board_menu_key(int16_t key, const uint8_t *bar, MENU_BLOCKS, uint8_t *cancel)
{
    MENU_OF(m);
    uint16_t state = MSTATE;
    int moved = 0;
    int16_t index;

    if (key == 0xd) {
        MP(state + 0x24u, 3);
        MP(state + 0x2au, MW(state + 0x26u));
        MP(state + 0x2cu, MW(state + 0x28u));
        return;
    }
    if (key == 0x1b) {
        MP(state + 0x24u, 3);
        w1b_put(cancel, 0x1ab4u, 0x1ab4u, 1);
        return;
    }
    if (key == 0x148) {
        if (MW(state + 0x28u) != 0xff) {
            int16_t at = (int16_t)MW(state + 0x28u);

            while (at != 0) {
                int16_t previous = (int16_t)(at - 1);

                at = previous;
                if (MW(state + 0x32u + 2u * (uint16_t)previous) != 0xff) {
                    MP(state + 0x28u, previous);
                    moved = 1;
                    break;
                }
            }
        }
    } else if (key == 0x14b) {
        index = stored_heading_index(&m, BARAD);
        if (index != 0) {
            MP(MSTATE + 0x28u, W1C_CALL(w1c_first_available_menu_row_g5)((uint16_t)(index - 1)));
            W1C_CALL(w1c_switch_menu_heading_g5)(MW(MW(BARAD) + (uint16_t)(index * 0x26) - 0x26u));
            return;
        }
    } else if (key == 0x14d) {
        index = stored_heading_index(&m, BARAD);
        if ((uint16_t)(index + 1) < BAR(4)) {
            MP(MSTATE + 0x28u, W1C_CALL(w1c_first_available_menu_row_g5)((uint16_t)(index + 1)));
            W1C_CALL(w1c_switch_menu_heading_g5)(MW(MW(BARAD) + (uint16_t)(index * 0x26) + 0x26u));
            return;
        }
    } else if (key == 0x150) {
        if (MW(state + 0x28u) != 0xff) {
            int16_t at = (int16_t)(MW(state + 0x28u) + 1);

            if (at < 0x1f) {
                do {
                    if (MW(state + 0x32u + 2u * (uint16_t)at) != 0xff) {
                        MP(state + 0x28u, at);
                        moved = 1;
                        break;
                    }
                    ++at;
                } while (at < 0x1f);
            }
        }
    } else {
        return;
    }
    if (!moved) {
        W1C_CALL(w1c_play_feedback_tone_g1)();
    }
}

/* 1583:04e2 is in seg_1583_r7.c. 1583:012a. Run the pull-down menu of `bar` in `mode` (2 = keys, 1 = pointer):
   take the heading under the pointer (ff ends it), draw its pull-down and highlight its heading, then follow keys
   and pointer events until the mode leaves the loops (event kinds 1 to 4 change the mode to 1, kind 7 is a key for
   the dispatcher above; in the pointer loop kinds 2 and 4 end it with mode 3), take the highlights off and put
   the background back. Unless cancelled, the result is the action-table entry (record of 8 bytes: heading +2, row
   +4, result +6) whose heading and row are the chosen ones; else 0. The same value ends a cancelled or empty run. */
uint16_t w1_run_board_pull_down_menu(const uint8_t *bar, int16_t mode, MENU_BLOCKS, uint8_t *cancel)
{
    MENU_OF(m);
    uint8_t event[16] = {0};
    uint16_t heading;

    w1b_put(cancel, 0x1ab4u, 0x1ab4u, 0);
    MP(MSTATE + 0x24u, mode);
    MP(MSTATE + 0x30u, 0xff);
    MP(MSTATE + 0x2eu, 0xff);
    heading = W1C_CALL(w1c_find_menu_heading_g5)();
    MP(MSTATE + 0x26u, heading);
    if (heading == 0xff) {
        return 0;
    }
    W1C_CALL(w1c_hide_pointer_g2)();
    W1C_CALL(w1c_draw_pull_down_g5)(MW(MSTATE + 0x26u));
    W1C_CALL(w1c_update_menu_heading_highlight_g5)(BARAD, MW(MSTATE + 0x26u));
    W1C_CALL(w1c_restore_pointer_g2)();
    while (MW(MSTATE + 0x24u) == 2) {
        int16_t kind;

        MP(MSTATE + 0x28u, W1C_CALL(w1c_keyboard_menu_row_g5)(MW(MSTATE + 0x26u)));
        W1C_CALL(w1c_refresh_input_cursor_g3)();
        W1C_CALL(w1c_dequeue_window_event_g5)(0xffff, 0xffff, event);
        kind = (int16_t)w1b_word(event, 0, 0);
        if (kind != 0 && kind > 0) {
            if (kind < 5) {
                MP(MSTATE + 0x24u, 1);
            } else if (kind == 7) {
                W1C_CALL(w1c_open_menu_key_g5)(w1b_word(event, 0, 2), BARAD);
            }
        }
        W1C_CALL(w1c_update_menu_row_highlight_g5)(MW(MSTATE + 0x26u), MW(MSTATE + 0x28u));
    }
    while (MW(MSTATE + 0x24u) == 1) {
        uint16_t kind;

        W1C_CALL(w1c_refresh_input_cursor_g3)();
        W1C_CALL(w1c_dequeue_window_event_g5)(0xffff, 0xffff, event);
        kind = w1b_word(event, 0, 0);
        if (kind == 2 || kind == 4) {
            MP(MSTATE + 0x24u, 3);
        }
        W1C_CALL(w1c_find_menu_pointer_selection_g5)();
    }
    W1C_CALL(w1c_hide_pointer_g2)();
    W1C_CALL(w1c_update_menu_heading_highlight_g5)(BARAD, 0xff);
    W1C_CALL(w1c_restore_pull_down_background_g5)(MW(MSTATE + 0x26u), 1);
    W1C_CALL(w1c_restore_pointer_g2)();
    if (w1b_word(cancel, 0x1ab4u, 0x1ab4u) == 0 && MW(MSTATE + 0x26u) != 0xff && MW(MSTATE + 0x28u) != 0xff) {
        for (uint16_t at = BAR(6); at != 0;) {
            uint16_t record = (uint16_t)(BAR(2) + (uint16_t)(--at * 8u));

            if (MW(record + 2u) == MW(MSTATE + 0x26u) && MW(record + 4u) == MW(MSTATE + 0x28u)) {
                return MW(record + 6u);
            }
        }
    }
    return 0;
}

/* 1583:0054. A shortcut key (`key` is a word cell, 13bh and 152h are skipped): the heading whose hot key (record
   +2) equals it, from the last record down, becomes the open one (when it is the entered heading, its entered row
   is kept, else its first available row) and the pull-down runs in mode 2; the cell takes the chosen action (0 for
   none). A key that no heading owns goes to the unused key hook. */
void w1_dispatch_board_menu_key(const uint8_t *bar, uint8_t *key, MENU_BLOCKS, uint8_t *cancel)
{
    MENU_OF(m);
    uint16_t code = w1b_word(key, 0, 0);
    (void)cancel;

    if (code != 0x13b && code != 0x152) {
        uint16_t found = 0xff;
        uint16_t state, row;

        for (uint16_t at = BAR(4); at != 0;) {
            uint16_t record = (uint16_t)(--at * 0x26u + BAR(0));

            if (MW(record + 2u) == code) {
                found = MW(record);
                break;
            }
        }
        if (found == 0xff) {
            W1C_CALL(w1c_unused_menu_key_hook_g5)(code);
            return;
        }
        state = MSTATE;
        if (MW(state + 0x2au) == found) {
            MP(state + 0x26u, MW(state + 0x2au));
            row = MW(state + 0x2cu);
        } else {
            MP(state + 0x26u, found);
            row = W1C_CALL(w1c_first_available_menu_row_g5)(MW(MSTATE + 0x26u));
        }
        MP(MSTATE + 0x28u, row);
    }
    w1b_put(key, 0, 0, W1C_CALL(w1c_run_pull_down_g5)(BARAD, 2));
}
