#include <stdint.h>
#include "block_edition.h"

#include "dialog_r6.h"
#include "hooks_r6_g3.h"
#include "hooks_r7_g6.h"

void w1_enable_board_pointer_area(uint8_t *board, int16_t id);

/* Board dialog openers and closers (segment 1888), round 7. The helpers are those of dialog_r6.h: a panel is the
   dialog's data block (title byte, its width and height words) starting at the original's address `base`; `style`,
   `bounds`, `handle`, `board` are the words at ds:86ec, the rectangle at ds:9f7c, the word at ds:b6f8 and the
   control descriptor at ds:9e74. */

/* 1888:0fca. Close the dialog: hide the pointer, destroy the window kept at ds:b6f8, show the pointer. */
void w1_close_active_dialog(const uint8_t *handle)
{
    W1C_CALL(w1c_hide_pointer_g2)();
    W1C_CALL(w1c_destroy_board_window_g6)(w1b_word(handle, 0xb6f8u, 0xb6f8u));
    W1C_CALL(w1c_restore_pointer_g2)();
}

/* 1888:1394. The battle window: its size is the words at 2fc4h and 2fc6h, title 2fc2h; no controls change. */
void w1_open_battle_window(const uint8_t *panel, const uint8_t *style, uint8_t *bounds, uint8_t *handle)
{
    create_dialog(panel, W1C_ADDR(0x2fc2u, 0x2670u), W1C_ADDR(0x2fc4u, 0x2672u), W1C_ADDR(0x2fc6u, 0x2674u), style, bounds, handle);
    W1C_CALL(w1c_restore_pointer_g2)();
}

/* 1888:13ca. The Stack report window (2fc8h, size 2fcah by 2fcch); the stack report fills it (2b32:09c2). */
void w1_open_stack_report_window(const uint8_t *panel, const uint8_t *style, uint8_t *bounds, uint8_t *handle,
                                 uint8_t *board)
{
    begin_dialog(panel, 0x2fc8u, 0x2fcau, 0x2fccu, style, bounds, handle, board);
    W1C_CALL(w1c_open_stack_report_g6)();
    W1C_CALL(w1c_restore_pointer_g2)();
}

/* 1888:140a. The retail Options window (2fceh, size 2fd0h by 2fd2h); its controls come from 200c:2414. */
void w1_open_retail_board_options(const uint8_t *panel, const uint8_t *style, uint8_t *bounds, uint8_t *handle,
                                  uint8_t *board)
{
    begin_dialog(panel, 0x2fceu, 0x2fd0u, 0x2fd2u, style, bounds, handle, board);
    W1C_CALL(w1c_initialize_options_controls_g6)();
    W1C_CALL(w1c_restore_pointer_g2)();
}

/* 1888:148a. The Heroes report window (2fdah, size 2fdch by 2fdeh): button 106 on, then 200c:1662 draws the list. */
void w1_open_hero_report_window(const uint8_t *panel, const uint8_t *style, uint8_t *bounds, uint8_t *handle,
                                uint8_t *board)
{
    begin_dialog(panel, 0x2fdau, 0x2fdcu, 0x2fdeu, style, bounds, handle, board);
    enable(0x6a);
    W1C_CALL(w1c_draw_hero_report_g6)();
    W1C_CALL(w1c_restore_pointer_g2)();
}

/* 1888:0eb0. The city unit description window (2f7eh, size 2f80h by 2f82h): 2f0e:07d2 draws the unit, then OK
   (button 57) is enabled. */
void w1_open_city_unit_description(const uint8_t *panel, const uint8_t *style, uint8_t *bounds, uint8_t *handle,
                                   uint8_t *board)
{
    begin_dialog(panel, 0x2f7eu, 0x2f80u, 0x2f82u, style, bounds, handle, board);
    W1C_CALL(w1c_draw_city_unit_details_g6)();
    enable(0x39);
    W1C_CALL(w1c_restore_pointer_g2)();
}

/* 1888:0f00. Production review controls for `city`: caption strip and controls cleared, buttons 26 and 27 to
   state 2, 28 and 29 to state 1, pointer areas 4 to 9, 1 and 2 enabled, the roster drawn (2f0e:041e); the word at
   ds:2a04 becomes 1. */
void w1_initialize_city_production_review_controls(uint16_t city, uint8_t *active, uint8_t *board)
{
    static const int16_t areas[8] = {4, 5, 6, 7, 8, 9, 1, 2};
    int index;

    W1C_CALL(w1c_hide_pointer_g2)();
    w1_clear_board_controls(board);
    (void)W1C_CALL(w1c_clear_caption_strip_g2)();
    W1C_CALL(w1c_button_state_g2)(0x1a, 2);
    W1C_CALL(w1c_button_state_g2)(0x1b, 2);
    W1C_CALL(w1c_button_state_g2)(0x1c, 1);
    W1C_CALL(w1c_button_state_g2)(0x1d, 1);
    for (index = 0; index < 8; ++index) {
        w1_enable_board_pointer_area(board, areas[index]);
    }
    W1C_CALL(w1c_draw_city_production_review_g6)(city);
    w1b_put(active, 0x2a04u, 0x2a04u, 1);
    W1C_CALL(w1c_restore_pointer_g2)();
}

/* Centre the text at DGROUP address `text` on x, at row y (the width halved, toward zero, from x). */
static void centred_line(int16_t centre, int16_t y, uint16_t text)
{
    int16_t width = 0, height = 0;

    W1C_CALL(w1c_measure_text_at_g6)(text, &width, &height);
    (void)W1C_CALL(w1c_draw_text_at_g6)((int16_t)(centre - width / 2), y, text);
}

/* 1888:07c2. The production notice: caption strip and controls cleared, buttons 23 to 25 on, the notice (a text
   address) and the standard prompt (2c5eh) each centred on x 320, rows 172 and 184. */
void w1_draw_city_production_notice(uint16_t notice, uint8_t *board)
{
    W1C_CALL(w1c_hide_pointer_g2)();
    (void)W1C_CALL(w1c_clear_caption_strip_g2)();
    w1_clear_board_controls(board);
    enable(0x17);
    enable(0x18);
    enable(0x19);
    centred_line(0x140, 0xac, notice);
    centred_line(0x140, 0xb8, W1C_ADDR(0x2c5eu, 0x22fcu));
    W1C_CALL(w1c_restore_pointer_g2)();
}

/* 1888:047e. The paid hero offer (title 2beah, size 2c26h by 2c28h), buttons 53 and 54; three lines centred on 132
   at rows 10, 22 and 34: the price text (the string table at 4636h, 100 bytes a row, by `quote`) formatted
   with 2bebh, `price` with 2bffh and the current side's treasury (words from 20e0h, 20 bytes a side) with
   2c16h, each into its buffer (9f34h, 9f02h, 9f20h). */
void w1_draw_paid_hero_offer(int16_t quote, uint16_t price, const uint8_t *panel, const uint8_t *style,
                             uint8_t *bounds, uint8_t *handle, uint8_t *board, const uint8_t *font,
                             const uint8_t *side, const uint8_t *treasury)
{
    begin_dialog(panel, W1C_ADDR(0x2beau, 0x2288u), W1C_ADDR(0x2c26u, 0x22c4u), W1C_ADDR(0x2c28u, 0x22c6u), style, bounds, handle, board);
    enable(0x35);
    enable(0x36);
    select_font(font);
    (void)W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0x9f34u, 0x93f0u), W1C_ADDR(0x2bebu, 0x2289u), (uint16_t)(quote * 100 + W1C_ADDR(0x4636, 0x3a94)));
    (void)W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0x9f02u, 0x93beu), W1C_ADDR(0x2bffu, 0x229du), price);
    (void)W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0x9f20u, 0x93dcu), W1C_ADDR(0x2c16u, 0x22b4u),
                                    w1b_word(treasury, 0x20e0u, (uint16_t)(0x20e0u + w1b_word(side, 0x7ea6u, 0x7ea6u) * 0x14u)));
    centred_line(0x84, 10, W1C_ADDR(0x9f34u, 0x93f0u));
    centred_line(0x84, 0x16, W1C_ADDR(0x9f02u, 0x93beu));
    centred_line(0x84, 0x22, W1C_ADDR(0x9f20u, 0x93dcu));
    W1C_CALL(w1c_restore_pointer_g2)();
}

/* 1888:065c. A panel (title 2c58h, size 2c5ah by 2c5ch) whose buttons depend on the word at ds:a86a (a count):
   19 and 20 are on at two or more (else state 2), 21 at any nonzero count (else 2), 22 always. The outline is ink
   0 (spans at x 68 and rows 4 and 42, 188 long; columns at x 68 and 256, 38 long), then ink 12 on EGA or 13 with
   two inner rows (x 69, rows 16 and 28, 187 long); 2e03:01c2 finishes. */
void w1_open_board_panel_with_count_dependent_buttons(const uint8_t *panel, const uint8_t *style, uint8_t *bounds,
                                                      uint8_t *handle, uint8_t *board, const uint8_t *count,
                                                      const uint8_t *mode)
{
    const int16_t items = (int16_t)w1b_word(count, 0xa86au, 0xa86au);

    begin_dialog(panel, W1C_ADDR(0x2c58u, 0x22f6u), W1C_ADDR(0x2c5au, 0x22f8u), W1C_ADDR(0x2c5cu, 0x22fau), style, bounds, handle, board);
    W1C_CALL(w1c_button_state_g2)(0x13, items < 2 ? 2 : 1);
    W1C_CALL(w1c_button_state_g2)(0x14, items < 2 ? 2 : 1);
    W1C_CALL(w1c_button_state_g2)(0x15, items == 0 ? 2 : 1);
    enable(0x16);
    (void)W1C_CALL(w1c_set_active_drawing_ink_g2)(0);
    W1C_CALL(w1c_context_hspan_g2)(0x44, 4, 0xbc);
    W1C_CALL(w1c_context_hspan_g2)(0x44, 0x2a, 0xbc);
    W1C_CALL(w1c_context_vspan_g2)(0x44, 4, 0x26);
    W1C_CALL(w1c_context_vspan_g2)(0x100, 4, 0x26);
    (void)W1C_CALL(w1c_set_active_drawing_ink_g2)(w1b_word(mode, 0x8716u, 0x8716u) == 0 ? 0xc : 0xd);
    W1C_CALL(w1c_context_hspan_g2)(0x45, 0x10, 0xbb);
    W1C_CALL(w1c_context_hspan_g2)(0x45, 0x1c, 0xbb);
    W1C_CALL(w1c_draw_panel_helper_g6)();
    W1C_CALL(w1c_restore_pointer_g2)();
}
