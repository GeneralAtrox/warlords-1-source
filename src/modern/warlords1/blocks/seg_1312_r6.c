#include <stdint.h>
#include "block_edition.h"

#include "block_words.h"
#include "hooks_r5g1.h"
#include "hooks_r6g1.h"

/* Board control tables (segment 1312), continued: the ones that repaint a button. The layout is that of
   seg_1312.c: DGROUP 9e74 holds a near pointer D to the current control descriptor, D+0 the button table
   (0x16-byte records: id, variant, state, visible, x, y, w, h, ...), D+4 the address of the button count word.
   `board` is the block that starts at 9e74. A button is drawn by 169c:004c, run as the original. */

#define BOARD(address) w1b_word(board, 0x9e74u, (uint16_t)(address))
#define BOARD_PUT(address, value) w1b_put(board, 0x9e74u, (uint16_t)(address), (uint16_t)(value))
#define DESCRIPTOR BOARD(0x9e74u)
#define BUTTON_COUNT BOARD(BOARD(DESCRIPTOR + 4u))
#define AREA_COUNT BOARD(BOARD(DESCRIPTOR + 6u))

void w1_clear_board_controls(uint8_t *board);
void w1_enable_board_pointer_area(uint8_t *board, int16_t id);

static void draw_button(uint8_t *board, uint16_t record)
{
    W1C_CALL(w1c_draw_board_button_g1)(board + ((int32_t)record - 0x9e74));
}

/* 1312:1b0e. Set the state word of the first button with this id, mark it visible and repaint it; nothing
   happens when the state is already that one and the button is already visible. */
void w1_set_board_button_state(uint8_t *board, int16_t id, int16_t state)
{
    if (BUTTON_COUNT == 0) {
        return;
    }
    uint16_t record = BOARD(DESCRIPTOR);
    for (uint16_t index = 0; index < BUTTON_COUNT; ++index, record = (uint16_t)(record + 0x16u)) {
        if (BOARD(record) == (uint16_t)id) {
            if (BOARD(record + 4u) == (uint16_t)state && BOARD(record + 6u) == 1) {
                return;
            }
            BOARD_PUT(record + 4u, state);
            BOARD_PUT(record + 6u, 1);
            draw_button(board, record);
            return;
        }
    }
}

/* 1312:1b9c. Repaint the first button with this id. */
void w1_redraw_board_button_by_id(uint8_t *board, int16_t id)
{
    if (BUTTON_COUNT == 0) {
        return;
    }
    uint16_t record = BOARD(DESCRIPTOR);
    for (uint16_t index = 0; index < BUTTON_COUNT; ++index, record = (uint16_t)(record + 0x16u)) {
        if (BOARD(record) == (uint16_t)id) {
            draw_button(board, record);
            return;
        }
    }
}

/* 1312:110e. Repaint every visible button, from the last record down to the first. */
void w1_draw_visible_board_buttons(uint8_t *board)
{
    for (uint16_t count = BUTTON_COUNT; count != 0;) {
        --count;
        uint16_t record = (uint16_t)(BOARD(DESCRIPTOR) + count * 0x16u);
        if (BOARD(record + 6u) != 0) {
            draw_button(board, record);
        }
    }
}

/* 1312:1154. The tactical board's controls start afresh: every button and area cleared (1312:104e), pointer
   areas 1 to 3 enabled (1312:1d36), buttons 1 to 7 set to state 1 and drawn (1312:1b0e). */
void w1_reset_tactical_board_controls(uint8_t *board)
{
    w1_clear_board_controls(board);
    w1_enable_board_pointer_area(board, 1);
    w1_enable_board_pointer_area(board, 2);
    w1_enable_board_pointer_area(board, 3);
    for (int16_t id = 1; id <= 7; ++id) {
        w1_set_board_button_state(board, id, 1);
    }
}

/* 1312:0fc0. While a button is held (its index is the word at ds:9e72) the pointer is tracked: when the button
   under the pointer (1312:1bf8, original) is the held one it shows pressed (state 0) and the answer is 1, else
   it shows released (state 1) and the answer is 0. `held` is the word at 9e72. */
uint16_t w1_update_pressed_board_button(uint8_t *board, const uint8_t *held)
{
    uint16_t record = (uint16_t)(w1b_word(held, 0x9e72u, 0x9e72u) * 0x16u + BOARD(DESCRIPTOR));
    uint16_t under = W1C_CALL(w1c_find_board_button_under_pointer_g1)();

    if (under == w1b_word(held, 0x9e72u, 0x9e72u)) {
        w1_set_board_button_state(board, (int16_t)BOARD(record), 0);
        return 1;
    }
    w1_set_board_button_state(board, (int16_t)BOARD(record), 1);
    return 0;
}

/* 1312:0f36. Press the current button (index in the word at ds:9e70). A button whose state is 2 or 0 (or
   whose state is neither: the same word is read three times) only sounds the feedback tone; otherwise it shows
   pressed (state 0) and, when `hold` is nonzero, the press is held (b96 = 1, the held index at 9e72 becomes the
   current one); else a button with a nonzero id carries out its action (1312:11e0, original). */
void w1_activate_board_button(uint8_t *board, const uint8_t *current, uint8_t *held, uint8_t *held_flag, int16_t hold)
{
    uint16_t record = (uint16_t)(w1b_word(current, 0x9e70u, 0x9e70u) * 0x16u + BOARD(DESCRIPTOR));
    int16_t id = (int16_t)BOARD(record);

    /* Each ask for the state is a call of its own (2, then zero twice), as the original makes them. */
    if (W1C_CALL(w1c_get_board_button_state_g1)(id) != 2 && W1C_CALL(w1c_get_board_button_state_g1)(id) != 0
        && W1C_CALL(w1c_get_board_button_state_g1)(id) != 0) {
        w1_set_board_button_state(board, (int16_t)BOARD(record), 0);
        if (hold != 0) {
            w1b_put(held_flag, 0x0b96u, 0x0b96u, 1);
            w1b_put(held, 0x9e72u, 0x9e72u, w1b_word(current, 0x9e70u, 0x9e70u));
            return;
        }
        if (BOARD(record) != 0) {
            W1C_CALL(w1c_handle_hero_input_g1)((int16_t)BOARD(record), 0);
        }
        return;
    }
    W1C_CALL(w1c_play_feedback_tone_g1)();
}

/* 1312:09f6. Filter a key while a modal board dialog is up (the word at ds:0b94 nonzero): every key is
   swallowed. Escape (1Bh) and the delete key (153h) just return 1; the four function keys 13fh..142h pick
   production slot 0..3 (200c:1072, original); any other key sounds the feedback tone (1224:0004, original).
   With no modal dialog the key is not taken (0). */
uint16_t w1_filter_modal_board_key(int16_t key, const uint8_t *modal)
{
    if (w1b_word(modal, 0x0b94u, 0x0b94u) == 0) {
        return 0;
    }
    if (key == 0x1b) {
        return 1;
    }
    if (key > 0x13e) {
        if (key < 0x143) {
            W1C_CALL(w1c_select_vector_production_slot_g1)((int16_t)(key - 0x13f));
            return 1;
        }
        if (key == 0x153) {
            return 1;
        }
    }
    W1C_CALL(w1c_play_feedback_tone_g1)();
    return 1;
}

/* 1312:100e. Switch the board's control mode (the words at ds:0b8c, the mode in force, and ds:0b8a). When it
   changes: hide the pointer (17f0:04c6, original); coming from mode 0 the pull-down menu is set up (1583:10cc on
   the descriptor at 1f50h, original); going to mode 1 the tactical controls are reset (1312:1154); both words
   take the new mode and the pointer is restored (17f0:0486, original). `modes` starts at 0b8a (0b8a, 0b8c). */
void w1_switch_board_control_mode(int16_t mode, uint8_t *board, uint8_t *modes)
{
    if (mode == (int16_t)w1b_word(modes, 0x0b8au, 0x0b8cu)) {
        return;
    }
    W1C_CALL(w1c_hide_pointer_g1)();
    if (w1b_word(modes, 0x0b8au, 0x0b8cu) == 0) {
        W1C_CALL(w1c_initialize_board_menu_g1)(W1C_ADDR(0x1f50, 0x1688));
    }
    if (mode == 1) {
        w1_reset_tactical_board_controls(board);
    }
    w1b_put(modes, 0x0b8au, 0x0b8cu, (uint16_t)mode);
    w1b_put(modes, 0x0b8au, 0x0b8au, (uint16_t)mode);
    W1C_CALL(w1c_restore_pointer_g1)();
}
