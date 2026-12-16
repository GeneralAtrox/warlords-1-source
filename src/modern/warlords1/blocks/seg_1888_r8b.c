#include <stdint.h>
#include "block_edition.h"

#include "dialog_r6.h"
#include "hooks_r6_g3.h"
#include "hooks_r7_g4.h"
#include "hooks_r7_g6.h"
#include "hooks_r7_g7.h"
#include "hooks_r8b.h"

/* Board dialog openers (segment 1888), round 8 batch b. `panel` is the dialog's data block from its title address,
   `style`, `bounds`, `handle`, `board` the words and blocks of dialog_r6.h. */

/* A dialog window with an explicit create flag word (the first board dialogs pass 1, the text-field ones 0). */
static void create_flagged_dialog(const uint8_t *panel, uint16_t base, uint16_t width_at, uint16_t height_at,
                                  const uint8_t *style, uint8_t *bounds, uint8_t *handle, uint16_t flags)
{
    uint16_t window;

    W1C_CALL(w1c_hide_pointer_g2)();
    w1_center_board_panel_in_tactical_area((int16_t)w1b_word(panel, base, width_at),
                                           (int16_t)w1b_word(panel, base, height_at), bounds);
    window = W1C_CALL(w1c_create_board_window_g2)(0, bounds, base, w1b_word(style, 0x86ecu, 0x86ecu), flags);
    w1b_put(handle, 0xb6f8u, 0xb6f8u, window);
}

static void centred_text(int16_t centre, int16_t y, uint16_t text)
{
    int16_t width = 0, height = 0;

    W1C_CALL(w1c_measure_text_at_g6)(text, &width, &height);
    (void)W1C_CALL(w1c_draw_text_at_g6)((int16_t)(centre - width / 2), y, text);
}

/* A beveled frame around the rectangle (x, y, width, height) in the two inks. */
static void bevel(int16_t x, int16_t y, int16_t width, int16_t height, int16_t first, int16_t second)
{
    uint64_t rectangle = 0;

    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, (uint16_t)x, (uint16_t)y, (uint16_t)width, (uint16_t)height);
    W1C_CALL(w1c_draw_beveled_frame_g7)(&rectangle, first, second);
}

/* 1888:144a. The production vector review window (title 2fd4h, size 2fd6h by 2fd8h): the controls are cleared, then
   200c:0292 draws the review. */
void w1_open_vector_review_window(const uint8_t *panel, const uint8_t *style, uint8_t *bounds, uint8_t *handle,
                                  uint8_t *board)
{
    begin_dialog(panel, 0x2fd4u, 0x2fd6u, 0x2fd8u, style, bounds, handle, board);
    W1C_CALL(w1c_draw_vector_review_window_r8b)();
    W1C_CALL(w1c_restore_pointer_g2)();
}

/* 1888:10a2. The hero naming dialog (title 2f84h, size 2f92h by 2f94h, create flag 0): button 30 on, 31 off, a
   beveled field (x 9, y 17, 156 by 11; inks 8 and 15, or 5 and 2 on VGA, the word at ds:8716), the prompt at
   (31, 5) from 2f85h, a suggested name (1888:0fe2 into ds:a880), edited in place (16e8:0504); then button 31 on. */
void w1_open_hero_name_dialog(const uint8_t *panel, const uint8_t *style, uint8_t *bounds, uint8_t *handle,
                              uint8_t *board, const uint8_t *font, const uint8_t *vga, const uint8_t *fonts)
{
    const int on = w1b_word(vga, 0x8716u, 0x8716u) != 0;

    create_flagged_dialog(panel, 0x2f84u, 0x2f92u, 0x2f94u, style, bounds, handle, 0);
    w1_clear_board_controls(board);
    W1C_CALL(w1c_button_state_g2)(0x1e, 1);
    W1C_CALL(w1c_button_state_g2)(0x1f, 0);
    bevel(9, 0x11, 0x9c, 0xb, on ? 5 : 8, on ? 2 : 0x0f);
    select_font(font);
    line(panel, 0x2f84u, 0x1f, 5, 0x2f85);
    W1C_CALL(w1c_generate_hero_name_r8b)();
    (void)W1C_CALL(w1c_edit_board_text_g4)(0xa880u, 0xc, 0x13, 0x13, 0x98, w1b_word(fonts, 0x25d8u, 0x25dau),
                                           w1b_word(fonts, 0x25d8u, 0x25d8u));
    W1C_CALL(w1c_button_state_g2)(0x1f, 1);
    W1C_CALL(w1c_restore_pointer_g2)();
}

/* 1888:0878. The construction confirmation (kind 10 is a city defence, else a tower; title 2c9eh, size 2ce4h by
   2ce6h): buttons 46 and 47, the heading (the text whose address is the word at 2ce8h, or 2ceah for a tower)
   centred on x 160 at row 6, the formatted quote lines (into 9f5ch) at rows 20 and 31 (rows 20 only for a tower),
   and the treasury of the side at ds:7ea6 (words from 20e0h, 20 bytes a side) at row 42. */
void w1_draw_construction_confirmation(uint16_t kind, uint16_t first, uint16_t second, const uint8_t *panel,
                                       const uint8_t *style, uint8_t *bounds, uint8_t *handle, uint8_t *board,
                                       const uint8_t *font, const uint8_t *side, const uint8_t *treasury)
{
    uint16_t row;

    begin_dialog(panel, W1C_ADDR(0x2c9eu, 0x233cu), W1C_ADDR(0x2ce4u, 0x2382u), W1C_ADDR(0x2ce6u, 0x2384u), style, bounds, handle, board);
    enable(0x2e);
    enable(0x2f);
    select_font(font);
    if (kind == 10) {
        centred_text(0xa0, 6, w1b_word(panel, W1C_ADDR(0x2c9eu, 0x233cu), W1C_ADDR(0x2ce8u, 0x2386u)));
        (void)W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0x9f5cu, 0x9418u), W1C_ADDR(0x2c9fu, 0x233du), first);
        centred_text(0xa0, 0x14, W1C_ADDR(0x9f5cu, 0x9418u));
        (void)W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0x9f5cu, 0x9418u), W1C_ADDR(0x2cb4u, 0x2352u), second);
        row = 0x1f;
    } else {
        centred_text(0xa0, 6, w1b_word(panel, W1C_ADDR(0x2c9eu, 0x233cu), W1C_ADDR(0x2ceau, 0x2388u)));
        (void)W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0x9f5cu, 0x9418u), W1C_ADDR(0x2ccbu, 0x2369u), second);
        row = 0x14;
    }
    centred_text(0xa0, (int16_t)row, W1C_ADDR(0x9f5cu, 0x9418u));
    (void)W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0x9f5cu, 0x9418u), W1C_ADDR(0x2cd4u, 0x2372u),
                                    w1b_word(treasury, 0x20e0u, (uint16_t)(0x20e0u + w1b_word(side, 0x7ea6u, 0x7ea6u) * 0x14u)));
    centred_text(0xa0, 0x2a, W1C_ADDR(0x9f5cu, 0x9418u));
    W1C_CALL(w1c_restore_pointer_g2)();
}

/* 1888:11a8. The save slot dialog for a mode: with a floppy drive (ds:b2e8 is A or B) the war notice 2f96h is shown
   and the slots are scanned again (1000:008e); the window (title 2fbdh, size 2fbeh by 2fc0h) is placed by 3552:02e2
   (flag 0: x = (width of the screen, ds:acd4, minus the size) / 2, y = (height, ds:acd6, minus the size) / 3, kept
   in the rectangle at ds:a4fe), eight slot frames drawn (x 67 and 258, y 26, 46, 66, 86; 125 by 11; inks 8 and 15,
   or 5 and 2 on VGA), the controls cleared and refreshed for the mode (1000:048e). */
void w1_open_save_slot_dialog(uint16_t mode, const uint8_t *panel, const uint8_t *style, uint8_t *placed,
                              uint8_t *handle, uint8_t *board, const uint8_t *drive, const uint8_t *vga,
                              const uint8_t *screen)
{
    static const int16_t columns[2] = {0x43, 0x102};
    static const int16_t rows[4] = {0x1a, 0x2e, 0x42, 0x56};
    const int on = w1b_word(vga, 0x8716u, 0x8716u) != 0;
    const uint8_t letter = drive[0];
    const int16_t width = (int16_t)w1b_word(panel, W1C_ADDR(0x2fbdu, 0x266bu), W1C_ADDR(0x2fbeu, 0x266cu));
    const int16_t height = (int16_t)w1b_word(panel, W1C_ADDR(0x2fbdu, 0x266bu), W1C_ADDR(0x2fc0u, 0x266eu));
    int column, index;

    if (letter == 'A' || letter == 'B') {
        W1C_CALL(w1c_draw_war_notice_g4)(0x2f96u);
        W1C_CALL(w1c_scan_saved_game_slots_env)();
    }
    W1C_CALL(w1c_hide_pointer_g2)();
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(
        (uint64_t *)(void *)placed, (uint16_t)(((int16_t)w1b_word(screen, 0xacd4u, 0xacd4u) - width) >> 1),
        (uint16_t)((int16_t)((int16_t)w1b_word(screen, 0xacd4u, 0xacd6u) - height) / 3), (uint16_t)width,
        (uint16_t)height);
    w1b_put(handle, 0xb6f8u, 0xb6f8u,
            W1C_CALL(w1c_create_board_window_g2)(0, placed, W1C_ADDR(0x2fbdu, 0x266bu), w1b_word(style, 0x86ecu, 0x86ecu), 0));
    for (column = 0; column < 2; ++column) {
        for (index = 0; index < 4; ++index) {
            bevel(columns[column], rows[index], 0x7d, 0xb, on ? 5 : 8, on ? 2 : 0x0f);
        }
    }
    w1_clear_board_controls(board);
    W1C_CALL(w1c_refresh_save_slot_controls_g4)(mode);
    W1C_CALL(w1c_restore_pointer_g2)();
}
