#include <stdint.h>
#include "block_edition.h"

#include "hooks_r7_g8.h"

/* Board command panel (segment 2d3c). `action` is the command-panel action word (bc14h in the far data segment),
   `context` the board context word at ad76h, `vga` the display word at 8716h. The captions go to the text fields at
   a86ch, a876h, a894h, a920h, aa58h, ae9ch (and b7f4h for the action label). */

/* 2d3c:00b8. Hide the pointer, redraw the faction caption (2d3c:0000, 2d3c:0038), format the action label (action
   999: format 6b0ch with the string 6b07h, else format 6b0fh with the two words of the label table at 6880h, four
   bytes an action), draw it in the strip (19ah,a8h)-(26ch,b2h) in the board context and fill in the panel of the
   action: 0, 1, 3 and 4 the selected army (clear first), 2 and 6 the focus coordinates, 999 the faction finances,
   5, 7 and 8 nothing. Those restore the pointer and return 1; any other action returns 0 with the pointer hidden.
   `labels` is the block from 6860h (the label table lies at 6880h). */
int16_t w1_redraw_command_panel(const uint8_t *action, const uint8_t *labels, const uint8_t *context)
{
    int16_t a = (int16_t)w1b_word(action, 0, 0);
    uint16_t board = w1b_word(context, 0, 0);
    uint16_t entry = (uint16_t)(0x6880u + (uint16_t)(a * 4));

    W1C_CALL(w1c_hide_pointer_g2)();
    (void)W1C_CALL(w1c_clear_caption_strip_g2)();
    (void)W1C_CALL(w1c_active_faction_caption_g3)();
    if (a == 999) {
        W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xb7f4u, 0xaa1eu), 0x6b0cu, 0x6b07u);
    } else {
        W1C_CALL(w1c_sprintf2_g3)(W1C_ADDR(0xb7f4u, 0xaa1eu), 0x6b0fu, w1b_word(labels, 0x6860u, entry),
                                  w1b_word(labels, 0x6860u, (uint16_t)(entry + 2u)));
    }
    W1C_CALL(w1c_set_board_ink_g8)(board, 3);
    W1C_CALL(w1c_fill_board_bounds_env)(board, 0x19a, 0xa8, 0x26c, 0xb2);
    W1C_CALL(w1c_draw_linked_board_captions_env)(board, W1C_ADDR(0x68ecu, 0x5d56u), 0x19a, 0xa8);
    if (a == 0 || a == 1 || a == 3 || a == 4) {
        (void)W1C_CALL(w1c_selected_army_status_g3)(1);
    } else if (a == 2 || a == 6) {
        (void)W1C_CALL(w1c_board_focus_status_g3)();
    } else if (a == 999) {
        (void)W1C_CALL(w1c_faction_finance_status_g3)();
    } else if (a < 5 || a > 8) {
        return 0;
    }
    W1C_CALL(w1c_restore_pointer_g2)();
    return 1;
}

/* 2d3c:028e. Show the focus: its x and y (words af00h and af04h) formatted into a86ch and a876h, and the name of
   its region (a word of the table at 68a4h, four columns by two rows: column = x * 4 / 109, row = y * 2 / 156, in
   16-bit signed arithmetic) into b8d0h; ink 3 on VGA (8716h) or 7, fill the strip (13,178)-(625,198) in the board
   context and draw the captions at 6994h. Returns 1. `regions` is the block from 68a4h. */
int16_t w1_draw_board_focus_status(const uint8_t *focus_x, const uint8_t *focus_y, const uint8_t *regions,
                                   const uint8_t *vga, const uint8_t *context)
{
    int16_t x = (int16_t)w1b_word(focus_x, 0, 0);
    int16_t y = (int16_t)w1b_word(focus_y, 0, 0);
    int16_t row = (int16_t)((int16_t)(y << 1) / 0x9c);
    int16_t column = (int16_t)((int16_t)(x << 2) / 0x6d);
    uint16_t cell = (uint16_t)(row * 4 + column);
    uint16_t board = w1b_word(context, 0, 0);

    W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xa86cu, 0x9b5cu), W1C_ADDR(0x6b2au, 0x5f94u), (uint16_t)x);
    W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xa876u, 0x9b68u), W1C_ADDR(0x6b2eu, 0x5f98u), (uint16_t)y);
    W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xb8d0u, 0xaafcu), W1C_ADDR(0x6b32u, 0x5f9cu), w1b_word(regions, 0x68a4u, (uint16_t)(0x68a4u + cell * 2u)));
    W1C_CALL(w1c_set_active_drawing_ink_env)(w1b_word(vga, 0, 0) == 0 ? 7u : 3u);
    W1C_CALL(w1c_fill_board_bounds_env)(board, 0xd, 0xb2, 0x271, 0xc6);
    W1C_CALL(w1c_draw_linked_board_captions_env)(board, W1C_ADDR(0x6994u, 0x5dfeu), 0xd, 0xb2);
    return 1;
}

/* 2d3c:0348. Show the selected army (far pointer b2e2h into the army pool, 24-byte records) in the panel. Its x and
   y (words 0 and 2) go to a86ch and a876h; with no army selected the other four texts are the fixed "none" ones
   (the first two words are then read from 0000:0000, `low`, as the original does through a null far pointer).
   A single army (group word 377ch zero) shows its movement (byte 7, a894h) and strength (byte 8, a920h), its
   movement class (byte 0ch indexes the four-byte entries of the table at 68b4h; two words, aa58h) and, for type 0fh
   (byte 4), the text 14h * word 0ah + cc88h (ae9ch) or else the army description (2b32:0632, original); a group
   shows the shared movement (word b716h) and fixed texts. With `clear` the strip (13,178)-(625,198) is filled
   first (ink 3 on VGA, 7 otherwise); the captions at 69b0h are drawn and the pointer comes back. Returns 1.
   `classes` is the block from 66b4h (the table at 68b4h), `selected` the 4-byte far pointer. */
int16_t w1_draw_selected_army_status(int16_t clear, const uint8_t *selected, const uint8_t *pool, const uint8_t *low,
                                     const uint8_t *group, const uint8_t *shared, const uint8_t *classes,
                                     const uint8_t *vga, const uint8_t *context)
{
    int none = w1b_word(selected, 0, 0) == 0 && w1b_word(selected, 0, 2) == 0;
    const uint8_t *army = none ? low : pool + w1b_word(selected, 0, 0);
    uint16_t board = w1b_word(context, 0, 0);

    W1C_CALL(w1c_hide_pointer_g2)();
    W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xa86cu, 0x9b5cu), 0x6b35u, w1b_word(army, 0, 0));
    W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xa876u, 0x9b68u), 0x6b3bu, w1b_word(army, 0, 2));
    if (none) {
        W1C_CALL(w1c_sprintf0_g3)(W1C_ADDR(0xa894u, 0x9b86u), 0x6b5eu);
        W1C_CALL(w1c_sprintf0_g3)(W1C_ADDR(0xa920u, 0x9c12u), 0x6b62u);
        W1C_CALL(w1c_sprintf0_g3)(0xaa58u, 0x6b64u);
        W1C_CALL(w1c_sprintf0_g3)(0xae9cu, 0x6b66u);
    } else if (w1b_word(group, 0, 0) == 0) {
        uint16_t entry = (uint16_t)(0x68b4u + (uint16_t)((int16_t)(int8_t)army[0xc] * 4));

        W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xa894u, 0x9b86u), 0x6b41u, (uint16_t)(int16_t)(int8_t)army[7]);
        W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xa920u, 0x9c12u), 0x6b46u, (uint16_t)(int16_t)(int8_t)army[8]);
        W1C_CALL(w1c_sprintf2_g3)(0xaa58u, 0x6b49u, w1b_word(classes, 0x66b4u, entry),
                                  w1b_word(classes, 0x66b4u, (uint16_t)(entry + 2u)));
        if (army[4] == 0x0f) {
            W1C_CALL(w1c_sprintf1_g3)(0xae9cu, 0x6b4cu, (uint16_t)(0x14u * w1b_word(army, 0, 0xa) + 0xcc88u));
        } else {
            W1C_CALL(w1c_describe_army_g8)(w1b_word(army, 0, 0xa), (int16_t)(int8_t)army[9],
                                           (int16_t)(int8_t)army[4], 0xae9cu);
        }
    } else {
        W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xa894u, 0x9b86u), 0x6b4fu, w1b_word(shared, 0, 0));
        W1C_CALL(w1c_sprintf0_g3)(W1C_ADDR(0xa920u, 0x9c12u), 0x6b54u);
        W1C_CALL(w1c_sprintf0_g3)(0xaa58u, 0x6b56u);
        W1C_CALL(w1c_sprintf0_g3)(0xae9cu, 0x6b58u);
    }
    if (clear != 0) {
        W1C_CALL(w1c_set_active_drawing_ink_env)(w1b_word(vga, 0, 0) == 0 ? 7u : 3u);
        W1C_CALL(w1c_fill_board_bounds_env)(board, 0xd, 0xb2, 0x271, 0xc6);
    }
    W1C_CALL(w1c_draw_linked_board_captions_env)(board, 0x69b0u, 0xd, 0xb2);
    W1C_CALL(w1c_restore_pointer_g2)();
    return 1;
}
