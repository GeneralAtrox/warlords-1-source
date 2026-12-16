#include <stdint.h>
#include "block_edition.h"

#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_l2i.h"
#include "hooks_r10a.h"
#include "hooks_r5_g2.h"
#include "hooks_r7_g7.h"

/* War reports (segment 2e41), legacy list 2i. Block form from the disassembly: the modern war_report.c draws the
   same reports into a W1Picture, while the original draws through the context ink, span and rectangle callees.
   `mode` is the display mode word ds:8716h (nonzero on VGA). */

/* 2e41:0b48 draw_war_report_heading. Two vertical rules at x 217h/215h (ink 2 and 5 on VGA, 0fh and 8 else), the
   heading text in the report font (ds:25e6) at (226h, b2h), then two rules at x 10h and 11h, pointer hidden. */
void w1_draw_war_report_heading_l2i(uint16_t text, const uint8_t *mode, const uint8_t *font)
{
    int vga = w1b_word(mode, 0, 0) != 0;

    W1C_CALL(w1c_hide_pointer_r10a)();
    W1C_CALL(w1c_set_active_drawing_ink_g2)(vga ? 2 : 0xf);
    W1C_CALL(w1c_context_vspan_g2)(0x217, 0xa7, 0x20);
    W1C_CALL(w1c_set_active_drawing_ink_g2)(vga ? 5 : 8);
    W1C_CALL(w1c_context_vspan_g2)(0x215, 0xa7, 0x20);
    W1C_CALL(w1c_set_font_r10a)(w1b_word(font, 0, 0));
    W1C_CALL(w1c_draw_text_r10a)(0x226, 0xb2, text);
    W1C_CALL(w1c_context_vspan_g2)(0x10, 0xa7, 0x20);
    W1C_CALL(w1c_context_vspan_g2)(0x11, 0xa7, 0x20);
    W1C_CALL(w1c_restore_pointer_r10a)();
}

/* 2e41:0bf6 draw_war_bar. The side's ink (word table ds:6c3ch on VGA, ds:6c2ch else) fills a 13h-high bar of
   `value` at the side's x (word `side` of the segment in ds:938eh, `xs`) from y 2; then a dark edge (side 7 on VGA
   ink 0dh, other sides 5, EGA 8): a vertical span at (12h, x, 2) and a horizontal one (12h, x + 2, value - 2 but
   at least 1). */
void w1_draw_war_bar_l2i(int16_t side, int16_t value, const uint8_t *mode, const uint8_t *inks, const uint8_t *xs)
{
    int vga = w1b_word(mode, 0, 0) != 0;
    uint16_t x = w1b_word(xs, 0, (uint16_t)(side * 2));
    uint64_t rect = 0;
    int16_t edge;

    W1C_CALL(w1c_hide_pointer_r10a)();
    W1C_CALL(w1c_set_active_drawing_ink_g2)((int16_t)w1b_word(inks, 0x6c2c, (uint16_t)((vga ? 0x6c3c : 0x6c2c) + side * 2)));
    W1C_CALL(w1c_set_rectangle_bounds_g2)(&rect, 0x13, x, (uint16_t)value, 2);
    W1C_CALL(w1c_fill_context_rectangle_g2)(&rect);
    W1C_CALL(w1c_set_active_drawing_ink_g2)(!vga ? 8 : side == 7 ? 0xd : 5);
    W1C_CALL(w1c_context_vspan_g2)(0x12, x, 2);
    edge = (int16_t)(value - 2);
    if (edge < 1) {
        edge = 1;
    }
    W1C_CALL(w1c_context_hspan_g2)(0x12, (uint16_t)(x + 2), (uint16_t)edge);
    W1C_CALL(w1c_restore_pointer_r10a)();
}

/* 2e41:04e8 draw_gold_report. Each side's gold (word ds:20e0h + 20 side) divided by 20, kept to 1..500, as a war
   bar under heading ds:6c79h; the review is prepared first and a notice (no text) closes the report. Returns 1. */
int16_t w1_draw_gold_report_l2i(const uint8_t *players)
{
    int16_t bars[8];
    int16_t side;

    W1C_CALL(w1c_prepare_review_r10a)(1, 1);
    W1C_CALL(w1c_clear_caption_r10a)();
    W1C_CALL(w1c_war_heading_l2i)(W1C_ADDR(0x6c79, 0x60e3));
    for (side = 0; side < 8; ++side) {
        int16_t value = (int16_t)((int16_t)w1b_word(players, 0, (uint16_t)(side * 20)) / 20);
        if (value > 500) {
            value = 500;
        }
        bars[side] = value < 1 ? 1 : value;
    }
    W1C_CALL(w1c_hide_pointer_r10a)();
    for (side = 0; side < 8; ++side) {
        W1C_CALL(w1c_war_bar_l2i)(side, bars[side]);
    }
    W1C_CALL(w1c_restore_pointer_r10a)();
    W1C_CALL(w1c_war_notice_r10a)(0);
    W1C_CALL(w1c_redraw_panel_r10a)();
    return 1;
}

/* 2e41:0594 draw_production_report. The panel background (picture 32ah) is blitted through ds:a6b0 to picture
   50ah, heading ds:6c7eh, then each side's production indicators (2e41:0856(side, side is the turn's)) times 4,
   at most 500 (no lower limit); the focus marker is erased, picture 50ah blitted to the screen (880eh at 198h, 5)
   and the bars drawn. Returns 1. */
int16_t w1_draw_production_report_l2i(const uint8_t *turn)
{
    int16_t bars[8];
    int16_t side;

    W1C_CALL(w1c_hide_pointer_r10a)();
    W1C_CALL(w1c_blit_g2)(W1C_STRATEGIC, 0, 0, 0xe0, 0xa0, W1C_TACTICAL, 0, 0);
    W1C_CALL(w1c_clear_caption_r10a)();
    W1C_CALL(w1c_war_heading_l2i)(W1C_ADDR(0x6c7e, 0x60e8));
    for (side = 0; side < 8; ++side) {
        int16_t value = W1C_CALL(w1c_side_indicators_l2i)(side, side == (int16_t)w1b_word(turn, 0, 0));
        value = (int16_t)(uint16_t)(value << 2);
        bars[side] = value > 500 ? 500 : value;
    }
    W1C_CALL(w1c_erase_strategic_focus_marker_g7)();
    W1C_CALL(w1c_blit_g2)(W1C_TACTICAL, 0, 0, 0xe0, 0xa0, W1C_SCREEN, 0x198, 5);
    for (side = 0; side < 8; ++side) {
        W1C_CALL(w1c_war_bar_l2i)(side, bars[side]);
    }
    W1C_CALL(w1c_restore_pointer_r10a)();
    W1C_CALL(w1c_war_notice_r10a)(0);
    W1C_CALL(w1c_redraw_panel_r10a)();
    W1C_CALL(w1c_prepare_review_r10a)(1, 1);
    return 1;
}
