#include <stdint.h>

#include "block_hooks.h"
#include "block_words.h"
#include "hooks_r5_g2.h"
#include "hooks_r6_g3.h"
#include "hooks_r7_g8.h"

/* Warlords I Demo 1.02 command panel (Demo segment 1fb6 near 6c00h). The Demo panel differs from Retail 2d3c:00b8
   and 2d3c:0348 in its DGROUP addresses, two extra stack-check stubs and an argument copy before the ink, and a
   selected-army panel that takes no argument, always fills its strip and leaves the pointer alone. Checked against
   WARDEMO.EXE by research/check-specs-demo.tsv. */

/* 1000:ac6d copies its second argument over its first and returns; 1000:ab42 only runs the stack check; 1fb6:6ea0
   is the Demo selected-army panel below, called as the original by the command panel. */
W1C_CALLEE_HOOK(void, w1c_demo_copy_argument_and_return, (uint16_t first, uint16_t second))
W1C_CALLEE_HOOK(void, w1c_demo_return_after_stack_check, (void))
W1C_CALLEE_HOOK(uint16_t, w1c_demo_selected_army_status, (void))

/* 1fb6:6c00 (269 bytes). Hide the pointer, redraw the caption strip (1fb6:6b48) and the faction caption
   (1fb6:6b80), format the action label into aa1eh (action 999: "%s" 5f76h with "None" 5f71h, else 5f79h with the
   two words of the label table at 5ceah, four bytes an action), then in the board context (word ds:a014) copy the
   argument (1000:ac6d), set ink 3 (1000:ac89), run the stack-check stub (1000:ab42), fill (19ah,a8h)-(26ch,b2h)
   (1000:ac2b), the stub again and draw the captions at 5d56h (1000:ab58). Actions 0, 1, 3 and 4 show the selected
   army (1fb6:6ea0), 2 and 6 the focus (1fb6:6de6), 999 the finances (1fb6:6d10), 5, 7 and 8 nothing; those
   restore the pointer and return 1, any other action returns 0 with the pointer hidden. The action word is at
   bc14h in the far segment held at ds:8848; `labels` is the block from 5880h. */
int16_t w1_demo_redraw_command_panel(const uint8_t *action, const uint8_t *labels, const uint8_t *context)
{
    int16_t a = (int16_t)w1b_word(action, 0, 0);
    uint16_t board = w1b_word(context, 0, 0);
    uint16_t entry = (uint16_t)(0x5ceau + (uint16_t)(a * 4));

    W1C_CALL(w1c_hide_pointer_g2)();
    (void)W1C_CALL(w1c_clear_caption_strip_g2)();
    (void)W1C_CALL(w1c_active_faction_caption_g3)();
    if (a == 999) {
        (void)W1C_CALL(w1c_sprintf1_g3)(0xaa1eu, 0x5f76u, 0x5f71u);
    } else {
        (void)W1C_CALL(w1c_sprintf2_g3)(0xaa1eu, 0x5f79u, w1b_word(labels, 0x5880u, entry),
                                        w1b_word(labels, 0x5880u, (uint16_t)(entry + 2u)));
    }
    W1C_CALL(w1c_demo_copy_argument_and_return)(board, 0);
    W1C_CALL(w1c_set_board_ink_g8)(board, 3);
    W1C_CALL(w1c_demo_return_after_stack_check)();
    W1C_CALL(w1c_fill_board_bounds_env)(board, 0x19a, 0xa8, 0x26c, 0xb2);
    W1C_CALL(w1c_demo_return_after_stack_check)();
    W1C_CALL(w1c_draw_linked_board_captions_env)(board, 0x5d56u, 0x19a, 0xa8);
    if (a == 0 || a == 1 || a == 3 || a == 4) {
        (void)W1C_CALL(w1c_demo_selected_army_status)();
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

/* 1fb6:6ea0 (436 bytes). Show the selected army (far pointer ds:a56a into the army pool) in the panel: its x and y
   (words 0 and 2, read through the pointer even when it is null, so from 0000:0000, `low`) into 9b5ch and 9b68h.
   With no army the other four texts are the fixed "none" ones; a single army (group word ds:2e0e zero) shows its
   movement (byte 7, 9b86h) and strength (byte 8, 9c12h), its movement class (byte 0ch indexes the four-byte
   entries of the table at 5d1eh; two words, 9d4ah) and, for type 0fh (byte 4), the hero name 12h * word 0ah +
   beb4h (a130h) or else the army description (1fb6:57e4); a group shows the shared movement (word ds:a944) and
   fixed texts. Then ink 3 when ds:7bdc is set, else 7 (1fb6:e396), the strip (13,178)-(625,198) filled and the
   captions at 5e1ah drawn in the board context (word ds:a014). Returns 1. `classes` is the block from 5d1eh. */
int16_t w1_demo_draw_selected_army_status(const uint8_t *selected, const uint8_t *pool, const uint8_t *low,
                                          const uint8_t *group, const uint8_t *shared, const uint8_t *classes,
                                          const uint8_t *vga, const uint8_t *context)
{
    int none = w1b_word(selected, 0, 0) == 0 && w1b_word(selected, 0, 2) == 0;
    const uint8_t *army = none ? low : pool + w1b_word(selected, 0, 0);
    uint16_t board = w1b_word(context, 0, 0);

    (void)W1C_CALL(w1c_sprintf1_g3)(0x9b5cu, 0x5f9fu, w1b_word(army, 0, 0));
    (void)W1C_CALL(w1c_sprintf1_g3)(0x9b68u, 0x5fa5u, w1b_word(army, 0, 2));
    if (none) {
        (void)W1C_CALL(w1c_sprintf0_g3)(0x9b86u, 0x5fc8u);
        (void)W1C_CALL(w1c_sprintf0_g3)(0x9c12u, 0x5fccu);
        (void)W1C_CALL(w1c_sprintf0_g3)(0x9d4au, 0x5fceu);
        (void)W1C_CALL(w1c_sprintf0_g3)(0xa130u, 0x5fd0u);
    } else if (w1b_word(group, 0, 0) == 0) {
        uint16_t entry = (uint16_t)(0x5d1eu + (uint16_t)((int16_t)(int8_t)army[0xc] * 4));

        (void)W1C_CALL(w1c_sprintf1_g3)(0x9b86u, 0x5fabu, (uint16_t)(int16_t)(int8_t)army[7]);
        (void)W1C_CALL(w1c_sprintf1_g3)(0x9c12u, 0x5fb0u, (uint16_t)(int16_t)(int8_t)army[8]);
        (void)W1C_CALL(w1c_sprintf2_g3)(0x9d4au, 0x5fb3u, w1b_word(classes, 0x5d1eu, entry),
                                        w1b_word(classes, 0x5d1eu, (uint16_t)(entry + 2u)));
        if (army[4] == 0x0f) {
            (void)W1C_CALL(w1c_sprintf1_g3)(0xa130u, 0x5fb6u, (uint16_t)(0x12u * w1b_word(army, 0, 0xa) + 0xbeb4u));
        } else {
            W1C_CALL(w1c_describe_army_g8)(w1b_word(army, 0, 0xa), (int16_t)(int8_t)army[9],
                                           (int16_t)(int8_t)army[4], 0xa130u);
        }
    } else {
        (void)W1C_CALL(w1c_sprintf1_g3)(0x9b86u, 0x5fb9u, w1b_word(shared, 0, 0));
        (void)W1C_CALL(w1c_sprintf0_g3)(0x9c12u, 0x5fbeu);
        (void)W1C_CALL(w1c_sprintf0_g3)(0x9d4au, 0x5fc0u);
        (void)W1C_CALL(w1c_sprintf0_g3)(0xa130u, 0x5fc2u);
    }
    (void)W1C_CALL(w1c_set_active_drawing_ink_env)(w1b_word(vga, 0, 0) == 0 ? 7u : 3u);
    W1C_CALL(w1c_fill_board_bounds_env)(board, 0xd, 0xb2, 0x271, 0xc6);
    W1C_CALL(w1c_draw_linked_board_captions_env)(board, 0x5e1au, 0xd, 0xb2);
    return 1;
}
