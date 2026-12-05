#include <stdint.h>

#include "block_words.h"
#include "hooks_r5_g2.h"
#include "hooks_r6_g2.h"

void w1_center_board_panel_in_tactical_area(int16_t width, int16_t height, uint8_t *bounds);
void w1_clear_board_controls(uint8_t *board);

/* Board dialogs (segment 1888). Each opener hides the board pointer, centres a panel (its width and height words
   come from the dialog's data), creates the window (3552:000c: title string, the style at ds:86ec), keeps the
   window's address at ds:b6f8, clears the board controls, enables its buttons, selects the board font (ds:25e6)
   and draws its text lines. `panel` is the dialog's data block starting at `base`; `style`, `font` are the words at
   ds:86ec and ds:25e6, `bounds` the rectangle at ds:9f7c, `handle` the word at ds:b6f8, `board` the control
   descriptor at ds:9e74. */

static uint16_t open_window(const uint8_t *panel, uint16_t base, uint16_t title, uint16_t width_at,
                            uint16_t height_at, const uint8_t *style, uint8_t *bounds, uint8_t *handle)
{
    uint16_t window;

    W1C_CALL(w1c_hide_pointer_g2)();
    w1_center_board_panel_in_tactical_area((int16_t)w1b_word(panel, base, width_at),
                                           (int16_t)w1b_word(panel, base, height_at), bounds);
    window = W1C_CALL(w1c_create_board_window_g2)(0, bounds, title, w1b_word(style, 0x86ecu, 0x86ecu), 1);
    w1b_put(handle, 0xb6f8u, 0xb6f8u, window);
    return window;
}

/* 1888:038a. The Exit to DOS confirmation: window with title 2bbch (a 1-byte empty string) and size from 2bcah
   and 2bcch; buttons 11h and 12h; the prompt at 2bbdh drawn at (64, 20). */
void w1_open_quit_confirmation(const uint8_t *panel, const uint8_t *style, uint8_t *bounds, uint8_t *handle,
                               uint8_t *board, const uint8_t *font)
{
    (void)open_window(panel, 0x2bbcu, 0x2bbcu, 0x2bcau, 0x2bccu, style, bounds, handle);
    w1_clear_board_controls(board);
    W1C_CALL(w1c_button_state_g2)(0x11, 1);
    W1C_CALL(w1c_button_state_g2)(0x12, 1);
    W1C_CALL(w1c_set_font_g2)(w1b_word(font, 0x25e6u, 0x25e6u));
    (void)W1C_CALL(w1c_draw_text_g2)(0x40, 0x14, (uint8_t *)(panel + 1));
    W1C_CALL(w1c_restore_pointer_g2)();
}
