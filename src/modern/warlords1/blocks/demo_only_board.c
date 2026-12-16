#include <stdint.h>

#include "block_hooks.h"
#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r5g1.h"
#include "hooks_r6g1.h"
#include "hooks_r6_g3.h"
#include "hooks_r7_g4.h"
#include "hooks_r7_g5.h"
#include "hooks_r7_g7.h"

/* Warlords I Demo 1.02 board controls (segment 1000). DGROUP 9330 holds a near pointer D to the current control
   descriptor (the Demo's control-table getters 1000:4514.. fill one at 1282 and return it): D+0 the button table
   (0x16-byte records: id, variant, state, visible, x, y, w, h, focus x, focus y, label), D+2 the pointer-area
   table (0x0c-byte records: id, enabled, x, y, w, h; Retail 2.10 uses 0x0e-byte records), D+4 and D+6 the
   addresses of the two count words. `board` is the block that starts at 9330 and holds all of those. The mouse
   flag (1bae), the pointer (1ba2/1ba4) and the window origin ([a0c6]+2/+4) are read by the original callees. */

W1C_CALLEE_HOOK(uint16_t, w1c_find_board_button_index_d3b, (int16_t id))
W1C_CALLEE_HOOK(void, w1c_pointer_tile_d3b, (int16_t *x, int16_t *y))
W1C_CALLEE_HOOK(int16_t, w1c_center_board_focus_d3b, (int16_t x, int16_t y))
W1C_CALLEE_HOOK(int16_t, w1c_board_cursor_shape_d3b, (void))
W1C_CALLEE_HOOK(int16_t, w1c_run_board_pull_down_d3b, (uint16_t menu, int16_t mode))
W1C_CALLEE_HOOK(uint16_t, w1c_wait_for_second_press_d3b, (void))
W1C_CALLEE_HOOK(void, w1c_choose_city_unit_d3b, (int16_t row, uint16_t second))

#define BOARD(address) w1b_word(board, 0x9330u, (uint16_t)(address))
#define BOARD_PUT(address, value) w1b_put(board, 0x9330u, (uint16_t)(address), (uint16_t)(value))
#define DESCRIPTOR BOARD(0x9330u)
#define BUTTON_COUNT BOARD(BOARD(DESCRIPTOR + 4u))
#define AREA_COUNT BOARD(BOARD(DESCRIPTOR + 6u))

/* 1000:2dc0 (37 bytes). While a modal board dialog is up (DGROUP 0960 nonzero) every key is swallowed: 1 is
   returned and, unless the key is Escape (1bh) or Delete (153h), the feedback tone sounds. 0 otherwise. Retail
   2.10 also routes the function keys to the production slot picker; the Demo has no such branch. */
uint16_t w1_demo_filter_modal_board_key(int16_t key, const uint8_t *modal)
{
    if (w1b_word(modal, 0x960u, 0x960u) == 0) {
        return 0;
    }
    if (key != 0x1b && key != 0x153) {
        W1C_CALL(w1c_play_feedback_tone_g1)();
    }
    return 1;
}

/* 1000:3286 (91 bytes). Puts the pointer inside a board button: the button's bounds (words +8..+0e) and its
   focus point (+10, +12, used as stored; Retail 2.10 fills a zero point with the middle) are moved to screen
   coordinates (1fb6:e352, 1fb6:e31e) and the pointer moves to the point unless it is already inside
   (1000:7364). */
void w1_demo_focus_pointer_on_board_button(const uint8_t *button)
{
    uint64_t rectangle = 0;
    uint8_t point[4];

    W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, w1b_word(button, 0, 8), w1b_word(button, 0, 10),
                                          w1b_word(button, 0, 12), w1b_word(button, 0, 14));
    point[0] = button[0x10];
    point[1] = button[0x11];
    point[2] = button[0x12];
    point[3] = button[0x13];
    W1C_CALL(w1c_window_rectangle_to_screen_g2)(&rectangle);
    W1C_CALL(w1c_window_point_to_screen_g1)(point);
    W1C_CALL(w1c_move_pointer_into_rectangle_g1)((uint8_t *)&rectangle, w1b_word(point, 0, 0),
                                                 w1b_word(point, 0, 2));
}

/* 1000:33fa (111 bytes). Clears the state and visible words of every button and the enabled word of every
   pointer area. */
void w1_demo_clear_board_controls(uint8_t *board)
{
    for (uint16_t count = BUTTON_COUNT; count != 0; --count) {
        uint16_t record = (uint16_t)(BOARD(DESCRIPTOR) + (uint16_t)(count - 1u) * 0x16u);
        BOARD_PUT(record + 6u, 0);
        BOARD_PUT(record + 4u, 0);
    }
    for (uint16_t count = AREA_COUNT; count != 0; --count) {
        uint16_t record = (uint16_t)(BOARD(DESCRIPTOR + 2u) + (uint16_t)(count - 1u) * 0x0cu);
        BOARD_PUT(record + 2u, 0);
    }
}

/* A record's rectangle (four words from `at`) in screen coordinates, and whether it holds the pointer. */
static uint16_t board_rectangle_hit(const uint8_t *board, uint16_t at)
{
    uint64_t rectangle = 0;

    W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, BOARD(at), BOARD(at + 2u), BOARD(at + 4u), BOARD(at + 6u));
    W1C_CALL(w1c_window_rectangle_to_screen_g2)(&rectangle);
    return (uint16_t)W1C_CALL(w1c_board_pointer_in_rectangle_g2)(&rectangle);
}

/* 1000:3d78 (166 bytes). With the mouse available, finds the last visible button (reverse table order) whose
   rectangle holds the pointer. A hit stores its id at 09ae and the highlight colour 0fh at 09b0; no hit leaves
   09ae and stores colour 3. Returns the table index of the id (1000:3ad2; id 0 for no hit), or 0 without a
   mouse. `selection` starts at 09ae. */
uint16_t w1_demo_find_board_button_under_pointer(const uint8_t *board, uint8_t *selection)
{
    if (W1C_CALL(w1c_board_mouse_available_g7)() == 0) {
        return 0;
    }
    uint16_t id = 0, colour = 3;
    for (uint16_t count = BUTTON_COUNT; count != 0;) {
        --count;
        uint16_t record = (uint16_t)(BOARD(DESCRIPTOR) + count * 0x16u);
        if (BOARD(record + 6u) == 0) {
            continue;
        }
        if (board_rectangle_hit(board, (uint16_t)(record + 8u)) != 0) {
            colour = 0x0fu;
            id = BOARD(record);
            w1b_put(selection, 0x09aeu, 0x09aeu, id);
            break;
        }
    }
    w1b_put(selection, 0x09aeu, 0x09b0u, colour);
    return W1C_CALL(w1c_find_board_button_index_d3b)((int16_t)id);
}

/* 1000:3e20 (146 bytes). The id of the last enabled pointer area (reverse table order) whose rectangle (words
   +4..+0a) holds the pointer; 0 when none or the mouse is unavailable. */
uint16_t w1_demo_find_board_area_under_pointer(const uint8_t *board)
{
    if (W1C_CALL(w1c_board_mouse_available_g7)() == 0) {
        return 0;
    }
    for (uint16_t count = AREA_COUNT; count != 0;) {
        --count;
        uint16_t record = (uint16_t)(BOARD(DESCRIPTOR + 2u) + count * 0x0cu);
        if (BOARD(record + 2u) != 0 && board_rectangle_hit(board, (uint16_t)(record + 4u)) != 0) {
            return BOARD(record);
        }
    }
    return 0;
}

/* 1000:3f44 (295 bytes). Unless a board dialog is busy (DGROUP 0962) or no mouse button is down (1000:72b0),
   tries the current descriptor's pointer areas last to first. An area enabled with exactly 1 whose rectangle holds
   the pointer runs its id (jump table 1000:4070): 1 centres the board on the pointer's map cell ((x - 19bh) / 2,
   y - 7 from 1fb6:b3ce; 1000:a8d4) and redraws the tactical view when that moved it, 2 gives the button state to
   the order handler (1fb6:b8e8), 3 opens the pull-down menu 1688h when the board cursor shape (1fb6:b408) is 0
   and returns its result, 4..9 pick production row id - 4 after the double-press wait (1000:446a, 1fb6:8ee8).
   The scan goes on after every action. Returns 0 otherwise. */
int16_t w1_demo_dispatch_pointer_board_area(const uint8_t *board, const uint8_t *busy)
{
    if (w1b_word(busy, 0x0962u, 0x0962u) != 0) {
        return 0;
    }
    uint16_t buttons = W1C_CALL(w1c_mouse_buttons_g3)();
    if (buttons == 0) {
        return 0;
    }
    for (uint16_t count = AREA_COUNT; count != 0;) {
        --count;
        uint16_t record = (uint16_t)(BOARD(DESCRIPTOR + 2u) + count * 0x0cu);
        if (BOARD(record + 2u) != 1u || board_rectangle_hit(board, (uint16_t)(record + 4u)) == 0) {
            continue;
        }
        uint16_t id = BOARD(record);
        if (id == 1) {
            int16_t x, y;
            W1C_CALL(w1c_pointer_tile_d3b)(&x, &y);
            x = (int16_t)((int16_t)(x - 0x19b) / 2);
            y = (int16_t)(y - 7);
            if (W1C_CALL(w1c_center_board_focus_d3b)(x, y) != 0) {
                (void)W1C_CALL(w1c_redraw_tactical_view_g5)();
            }
        } else if (id == 2) {
            W1C_CALL(w1c_order_player_pixel_g4)(buttons);
        } else if (id == 3) {
            if (W1C_CALL(w1c_board_cursor_shape_d3b)() == 0) {
                return W1C_CALL(w1c_run_board_pull_down_d3b)(0x1688u, 1);
            }
        } else if (id >= 4 && id <= 9) {
            uint16_t second = W1C_CALL(w1c_wait_for_second_press_d3b)();
            W1C_CALL(w1c_choose_city_unit_d3b)((int16_t)(BOARD(record) - 4u), second);
        }
    }
    return 0;
}

/* 1000:3eb4 and 1000:3efc (72 bytes each). Set or clear the enabled word of the last pointer area, in reverse
   table order, with this id. */
static void set_board_area_enabled(uint8_t *board, int16_t id, uint16_t enabled)
{
    for (uint16_t count = AREA_COUNT; count != 0;) {
        --count;
        uint16_t record = (uint16_t)(BOARD(DESCRIPTOR + 2u) + count * 0x0cu);
        if (BOARD(record) == (uint16_t)id) {
            BOARD_PUT(record + 2u, enabled);
            return;
        }
    }
}

void w1_demo_enable_board_pointer_area(uint8_t *board, int16_t id)
{
    set_board_area_enabled(board, id, 1);
}

void w1_demo_disable_board_pointer_area(uint8_t *board, int16_t id)
{
    set_board_area_enabled(board, id, 0);
}

/* 1000:470c (77 bytes). Binds a pull-down menu descriptor. A descriptor whose state pointer (+8) is clear first
   receives the shared navigation state at 933a and its defaults (heading and row ff, 0, 1, 5, 1, timer 344h;
   Retail 2.10: 6 and 900 at 9e7e). Then 9334 takes the stored state pointer from 9338 and 9336 the descriptor.
   `menu` is the block that starts at 9334 and holds the descriptor. */
void w1_demo_bind_board_menu_state(uint8_t *menu, uint8_t *descriptor)
{
    uint16_t at = (uint16_t)(0x9334u + (uint16_t)(descriptor - menu));

    if (w1b_word(menu, 0x9334u, (uint16_t)(at + 8u)) == 0) {
        w1b_put(menu, 0x9334u, (uint16_t)(at + 8u), 0x933au);
        w1b_put(menu, 0x9334u, 0x9338u, 0x933au);
        w1b_put(menu, 0x9334u, 0x935au, 0xffu);
        w1b_put(menu, 0x9334u, 0x935cu, 0xffu);
        w1b_put(menu, 0x9334u, 0x9360u, 0);
        w1b_put(menu, 0x9334u, 0x9362u, 1);
        w1b_put(menu, 0x9334u, 0x9364u, 5);
        w1b_put(menu, 0x9334u, 0x9366u, 1);
        w1b_put(menu, 0x9334u, 0x9358u, 0x344u);
    }
    w1b_put(menu, 0x9334u, 0x9334u, w1b_word(menu, 0x9334u, 0x9338u));
    w1b_put(menu, 0x9334u, 0x9336u, at);
}
