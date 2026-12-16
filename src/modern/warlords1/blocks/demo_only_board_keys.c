#include <stdint.h>

#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r5g1.h"
#include "hooks_r6_g3.h"
#include "hooks_r6g1.h"
#include "hooks_r7_g4.h"
#include "hooks_r7_g5.h"
#include "hooks_r8d.h"

/* Warlords I Demo 1.02 board key dispatch (segment 1000). `ctl` is the block from DGROUP 932c (the focused button
   index at 932c, the current control descriptor address at 9330), `desc` the block from 1282 where the control-table
   getters build the descriptor (button table, area table and the two count addresses) and `buttons` the block from
   0b36 that holds the button table it names. A button record is 0x16 bytes: visible word 1 at +6, left +8, top
   +0a, width +0c, height +0e, focus point +10 and +12. */

W1C_CALLEE(void, w1c_focus_board_button_word_r9f, (uint16_t button));
W1C_CALLEE(void, w1c_choose_city_unit_d3b, (int16_t row, uint16_t second));
W1C_CALLEE_HOOK(void, w1c_place_pointer_d3b, (uint16_t x, uint16_t y))
W1C_CALLEE_HOOK(void, w1c_board_menu_key_d3b, (uint16_t menu, int16_t *key))
W1C_CALLEE_HOOK(int16_t, w1c_tolower_d3b, (int16_t c))
W1C_CALLEE_HOOK(int16_t, w1c_dispatch_board_key_d3b, (int16_t key))
W1C_CALLEE_HOOK(int16_t, w1c_filter_modal_key_d3b, (int16_t key))
W1C_CALLEE_HOOK(int16_t, w1c_is_ctrl_w_key_d3b, (int16_t key))
W1C_CALLEE_HOOK(void, w1c_board_view_action_d3b, (int16_t mode))
W1C_CALLEE_HOOK(void, w1c_board_report_5858_d3b, (uint16_t text))
W1C_CALLEE_HOOK(void, w1c_board_report_587c_d3b, (uint16_t text))
W1C_CALLEE_HOOK(void, w1c_board_command_98aa_d3b, (void))
W1C_CALLEE_HOOK(void, w1c_board_command_ae06_d3b, (void))
W1C_CALLEE_HOOK(void, w1c_clear_keypad_order_d3b, (void))
W1C_CALLEE_HOOK(void, w1c_redraw_map_rows_d3b, (int16_t first, int16_t second))

#define CTL(address) w1b_word(ctl, 0x932cu, (uint16_t)(address))
#define DESC(address) w1b_word(desc, 0x1282u, (uint16_t)(address))
#define BTN(address) w1b_word(buttons, 0x0b36u, (uint16_t)(address))

static uint16_t magnitude(uint16_t difference)
{
    const uint16_t sign = (uint16_t)((difference & 0x8000u) != 0 ? 0xffffu : 0u);

    return (uint16_t)((difference ^ sign) - sign);
}

/* The nearest visible button in a row above (up != 0) or below the current one: the nearest row first, then the
   smallest signed column distance in that row. 0xff when none. */
static uint16_t nearest_vertical(const uint8_t *buttons, uint16_t base, uint16_t count, uint16_t current, int up)
{
    uint16_t found = 0xffu, best_row = 0x7fffu, best_column = 0x7fffu;

    for (uint16_t i = count; i-- != 0;) {
        const uint16_t record = (uint16_t)(i * 0x16u + base);
        const uint16_t row = BTN(record + 10u), here = BTN(current + 10u);
        uint16_t distance;

        if (BTN(record + 6u) != 1u || (up ? !(row < here) : !(row > here))) {
            continue;
        }
        distance = (uint16_t)(up ? here - row : row - here);
        if (distance > best_row) {
            continue;
        }
        const uint16_t column = magnitude((uint16_t)(BTN(current + 8u) - BTN(record + 8u)));
        if (distance == best_row) {
            if ((int16_t)column < (int16_t)best_column) {
                best_column = column;
                found = i;
            }
        } else {
            best_column = column;
            best_row = distance;
            found = i;
        }
    }
    return found;
}

/* The nearest visible button in the current row to the left (left != 0) or right, by unsigned distance. */
static uint16_t nearest_sideways(const uint8_t *buttons, uint16_t base, uint16_t count, uint16_t current, int left)
{
    uint16_t found = 0xffu, best = 0x7fffu;

    for (uint16_t i = count; i-- != 0;) {
        const uint16_t record = (uint16_t)(i * 0x16u + base);
        const uint16_t x = BTN(record + 8u), here = BTN(current + 8u);

        if (BTN(record + 6u) != 1u || BTN(record + 10u) != BTN(current + 10u) || (left ? !(x < here) : !(x > here))) {
            continue;
        }
        const uint16_t distance = (uint16_t)(left ? here - x : x - here);
        if (distance < best) {
            found = i;
            best = distance;
        }
    }
    return found;
}

/* 1000:2e06 (1147 bytes). A key at the board: unless a dialog is modal (0960), the map navigation keys (1000:99c4)
   or, with a keypad order pending in a56a/a56c, the keypad army orders (1000:bba6) take it first. Then Left and
   Shift+Tab, Right and Tab, Up and Down focus the nearest visible button in that direction (1000:3286) and make it
   current (932c); Up and Down also store it at 0966 when the mode word 0968 is set; with no button found the
   feedback tone sounds. Enter presses the current button (1000:32e2) when the pointer is inside it, else moves the
   pointer to its focus point. Returns 1 for a handled key, 0 for another. */
uint16_t w1_demo_dispatch_board_key(int16_t key, uint8_t *ctl, const uint8_t *desc, const uint8_t *buttons,
                                    uint8_t *modal, const uint8_t *keypad)
{
    const uint16_t current = (uint16_t)(CTL(0x932cu) * 0x16u + DESC(CTL(0x9330u)));
    uint16_t found;
    int vertical = 0;

    if (w1b_word(modal, 0x0960u, 0x0960u) == 0) {
        if ((w1b_word(keypad, 0xa56au, 0xa56au) | w1b_word(keypad, 0xa56au, 0xa56cu)) != 0) {
            if (W1C_CALL(w1c_keypad_army_order_g13)(key) != 0) {
                return 1;
            }
        } else if (W1C_CALL(w1c_map_navigation_key_g13)(key) != 0) {
            return 1;
        }
    }
    const uint16_t count = DESC(DESC(CTL(0x9330u) + 4u));
    const uint16_t base = DESC(CTL(0x9330u));
    if (key == 0x10f || key == 0x14b) {
        found = nearest_sideways(buttons, base, count, current, 1);
    } else if (key == 9 || key == 0x14d) {
        found = nearest_sideways(buttons, base, count, current, 0);
    } else if (key == 0x148 || key == 0x150) {
        found = nearest_vertical(buttons, base, count, current, key == 0x148);
        vertical = 1;
    } else if (key == 0x0d) {
        uint64_t rectangle;
        uint8_t point[4];

        (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, BTN(current + 8u), BTN(current + 10u),
                                                    BTN(current + 12u), BTN(current + 14u));
        W1C_CALL(w1c_window_rectangle_to_screen_g2)(&rectangle);
        if (W1C_CALL(w1c_board_pointer_in_rectangle_g2)(&rectangle) == 0) {
            w1b_put(point, 0, 0, BTN(current + 0x10u));
            w1b_put(point, 0, 2, BTN(current + 0x12u));
            W1C_CALL(w1c_window_point_to_screen_g1)(point);
            W1C_CALL(w1c_move_pointer_into_rectangle_g1)((uint8_t *)&rectangle, w1b_word(point, 0, 0),
                                                         w1b_word(point, 0, 2));
        } else {
            W1C_CALL(w1c_activate_board_button_g13)(0);
        }
        return 1;
    } else {
        return 0;
    }
    if (found == 0xffu) {
        W1C_CALL(w1c_play_feedback_tone_g1)();
        return 1;
    }
    w1b_put(ctl, 0x932cu, 0x932cu, found);
    W1C_CALL(w1c_focus_board_button_word_r9f)((uint16_t)(found * 0x16u + DESC(CTL(0x9330u))));
    if (vertical && w1b_word(modal, 0x0960u, 0x0968u) != 0) {
        w1b_put(modal, 0x0960u, 0x0966u, found);
    }
    return 1;
}

/* The command-panel action word ES:bc12 (ES the segment word at 878e) takes the action a shortcut key names. */
static int16_t set_action(uint8_t *action, uint16_t value)
{
    w1b_put(action, 0, 0, value);
    return 0;
}

/* The part of 1000:29c6's shortcut switch for keys from 61h on (the jump table at 1000:2cea for 61h..70h, then
   compares); 0 always. */
static int16_t board_shortcut(int16_t key, uint8_t *action, const uint8_t *fill, uint8_t *grid)
{
    static const uint8_t letters[16] = {0x25, 0x0d, 0x1b, 0x12, 0, 0x1f, 0x22, 0x2b, 0x20, 0, 0, 0, 0, 0, 0, 0x24};

    if (key >= 0x61 && key <= 0x70) {
        if (key == 0x6e) {
            W1C_CALL(w1c_board_command_ae06_d3b)();
            return 0;
        }
        if (letters[key - 0x61] != 0) {
            return set_action(action, letters[key - 0x61]);
        }
        W1C_CALL(w1c_play_feedback_tone_g1)();
        return 0;
    }
    switch (key) {
    case 0x71: return set_action(action, 0x1d);
    case 0x72: return set_action(action, 0x0c);
    case 0x73: return set_action(action, 0x23);
    case 0x74: return set_action(action, 0x11);
    case 0x77: return set_action(action, 0x0e);
    case 0x7a: return set_action(action, 0x1a);
    case 0x112: return set_action(action, 0x16);
    case 0x118:
        W1C_CALL(w1c_board_report_5858_d3b)(0x17a6);
        return 0;
    case 0x132:
        W1C_CALL(w1c_board_report_587c_d3b)(0x17a8);
        return 0;
    case 0x11f:
    case 0x126:
        W1C_CALL(w1c_draw_war_notice_g4)(key == 0x11f ? 0x98c : 0x96e);
        W1C_CALL(w1c_redraw_command_panel_g3)();
        return 0;
    case 0x13c: case 0x13e: case 0x13f: case 0x140: case 0x141: case 0x142: case 0x168: case 0x16c:
        return 0;
    case 0x143:
        W1C_CALL(w1c_board_view_action_d3b)(0);
        return 0;
    case 0x144:
        W1C_CALL(w1c_board_view_action_d3b)(1);
        return 0;
    case 0x169: {
        const uint8_t value = (uint8_t)w1b_word(fill, 0x7378u, 0x7378u);

        for (uint16_t row = 0; row < 40u; ++row) {
            grid[row * 100u] = value;
        }
        W1C_CALL(w1c_redraw_map_rows_d3b)(1, 1);
        return 0;
    }
    default:
        W1C_CALL(w1c_play_feedback_tone_g1)();
        return 0;
    }
}

/* 1000:29c6 (972 bytes). A key typed at the board. The pointer is first put back on the focused button's focus point
   (1fb6:e31e, 1000:6f22). Nothing more while a dialog is busy (0962). Unless a modal dialog is up (0960) a key that
   names a pull-down entry is translated in place (1000:475a, `menu_keys` nonzero); capitals become lower case. The
   board key handler, the modal filter and the reserved Ctrl+W (1000:2e06, 2dc0, 2de6) may take the key. With the
   attack-order word 20c8 set only +, F5..F8 (production picker rows 0..3, 1fb6:8ee8) and F9 act. Otherwise, in board
   mode (0958 = 1) without a modal dialog, the shortcut switch runs: letters and function keys set the command-panel
   action (ES:bc12), open reports and notices, change the view (1fb6:ba46), clear a pending keypad order (- and _,
   1000:a756 then the tactical view) or, for Alt+B, fill the map's 40 rows of column 0 from 3aa9 with the byte at 7378
   and redraw them (1000:5c1c); anything else sounds the tone. Returns 0. `flags` is the block from 0958, `mode` the
   word at 20c8, `keypad` the words at a56a and a56c, `fill` the word at 7378 and `grid` the block from 3aa9. */
int16_t w1_demo_dispatch_board_shortcut(int16_t key, int16_t menu_keys, const uint8_t *ctl, const uint8_t *desc,
                                        const uint8_t *buttons, const uint8_t *flags, const uint8_t *mode,
                                        uint8_t *keypad, uint8_t *action, const uint8_t *fill, uint8_t *grid)
{
    const uint16_t current = (uint16_t)(CTL(0x932cu) * 0x16u + DESC(CTL(0x9330u)));
    uint8_t point[4];

    w1b_put(point, 0, 0, BTN(current + 0x10u));
    w1b_put(point, 0, 2, BTN(current + 0x12u));
    W1C_CALL(w1c_window_point_to_screen_g1)(point);
    W1C_CALL(w1c_place_pointer_d3b)(w1b_word(point, 0, 0), w1b_word(point, 0, 2));
    if (w1b_word(flags, 0x0958u, 0x0962u) != 0) {
        return 0;
    }
    if (menu_keys != 0 && w1b_word(flags, 0x0958u, 0x0960u) == 0) {
        W1C_CALL(w1c_board_menu_key_d3b)(0x1688, &key);
    }
    if (key >= 0x41 && key <= 0x5a) {
        key = W1C_CALL(w1c_tolower_d3b)(key);
    }
    if (W1C_CALL(w1c_dispatch_board_key_d3b)(key) != 0 || W1C_CALL(w1c_filter_modal_key_d3b)(key) != 0 ||
        W1C_CALL(w1c_is_ctrl_w_key_d3b)(key) != 0) {
        return 0;
    }
    if (w1b_word(mode, 0x20c8u, 0x20c8u) != 0) {
        if (key == 0x2b || key == 0x143) {
            W1C_CALL(w1c_board_view_action_d3b)(0);
        } else if (key >= 0x13f && key <= 0x142) {
            W1C_CALL(w1c_choose_city_unit_d3b)((int16_t)(key - 0x13f), 0);
        }
        return 0;
    }
    if (w1b_word(flags, 0x0958u, 0x0958u) != 1u || w1b_word(flags, 0x0958u, 0x0960u) != 0) {
        return 0;
    }
    switch (key) {
    case 0x11:
        return set_action(action, 4);
    case 0x20:
        W1C_CALL(w1c_board_command_98aa_d3b)();
        return 0;
    case 0x2a:
    case 0x2b:
    case 0x3d:
        W1C_CALL(w1c_board_view_action_d3b)(key == 0x2a ? 1 : 0);
        return 0;
    case 0x2f:
    case 0x3f:
        return set_action(action, 1);
    case 0x2d:
    case 0x5f:
        if ((w1b_word(keypad, 0xa56au, 0xa56au) | w1b_word(keypad, 0xa56au, 0xa56cu)) != 0) {
            W1C_CALL(w1c_clear_keypad_order_d3b)();
            w1b_put(keypad, 0xa56au, 0xa56cu, 0);
            w1b_put(keypad, 0xa56au, 0xa56au, 0);
            (void)W1C_CALL(w1c_redraw_tactical_view_g5)();
        }
        return 0;
    default:
        break;
    }
    if (key < 0x61) {
        W1C_CALL(w1c_play_feedback_tone_g1)();
        return 0;
    }
    return board_shortcut(key, action, fill, grid);
}
