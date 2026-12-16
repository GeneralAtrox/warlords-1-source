#include <stdint.h>

#include "block_hooks.h"
#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r5_g2.h"
#include "hooks_r6g1.h"
#include "hooks_r7_g4.h"
#include "hooks_r7_g8.h"
#include "hooks_r9e.h"

/* Warlords I Demo 1.02 No Quarter war (1000:a50c). The hostility rule matches Retail 1b90:0730; the interlude
   around it differs (status line 2da4h, disk 3, the Demo LBM picture loaded unconditionally into 2b2eh and
   released by number, the Demo war notice and board redraw), and every DGROUP address is relocated. Checked
   against WARDEMO.EXE by research/check-specs-demo.tsv. */

/* 2fac:290a loads a Demo LBM picture by file name into a picture record, 2fac:2a68 releases it; 1000:5c1c redraws
   the strategic map, 1000:8f24 the tactical view, 1fb6:6c00 the command panel. */
W1C_CALLEE_HOOK(void, w1c_demo_load_lbm_picture, (uint16_t picture, uint16_t name))
W1C_CALLEE_HOOK(void, w1c_demo_release_picture, (uint16_t picture))
W1C_CALLEE_HOOK(void, w1c_demo_redraw_strategic_map, (int16_t first, int16_t second))
W1C_CALLEE_HOOK(void, w1c_demo_redraw_tactical_view, (void))
W1C_CALLEE_HOOK(void, w1c_demo_redraw_command_panel, (void))

/* The two side panels of the board window cleared in ink 0: each rectangle set (1fb6:d816) and filled (1fb6:d9dc
   with the rectangle 1fb6:d816 returns). */
static void clear_side_panels(uint64_t *rectangle)
{
    (void)W1C_CALL(w1c_set_active_drawing_ink_g2)(0);
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(rectangle, 8, 5, 0x168, 0xa0);
    W1C_CALL(w1c_fill_context_rectangle_g2)(rectangle);
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(rectangle, 0x198, 5, 0xe0, 0xa0);
    W1C_CALL(w1c_fill_context_rectangle_g2)(rectangle);
}

/* 1000:a50c (584 bytes). The No Quarter interlude: pointer hidden, status line 2da4h (1fb6:73cc), disk 3
   (1000:0558), the HEAD picture loaded into 2b2eh (2fac:290a; name 2db4h when the VGA word ds:7bdc is set, else
   2dbdh), both panels cleared, palette 2 (1000:23e4), the picture copied into both panels and released
   (2fac:2a68), the pointer restored and the war notice 2dc7h shown (1000:4086). Then for every living side i
   (words ds:1a1e) and every living side j: when j is human (ds:7358 word 1) hostility[i][j] (word ds:aa2e +
   16 * i + 2 * j) takes a dice roll (1000:9f58: 1, 1000, 100) and side i's war target (ds:bea0 + 2 * i) becomes
   the current side (ds:7378); otherwise hostility[i][j] becomes 0. Finally the panels are cleared, palette 0, and
   the strategic map (1, 1), tactical view and command panel redrawn. */
void w1_demo_start_no_quarter_war(const uint8_t *alive, const uint8_t *human, const uint8_t *side, const uint8_t *vga,
                                  uint8_t *hostility, uint8_t *target)
{
    uint64_t rectangle = 0;

    W1C_CALL(w1c_hide_pointer_g2)();
    (void)W1C_CALL(w1c_draw_status_word_g8)(0x2da4);
    W1C_CALL(w1c_wait_for_resource_disk_g1)(3);
    W1C_CALL(w1c_demo_load_lbm_picture)(0x2b2e, w1b_word(vga, 0, 0) != 0 ? 0x2db4u : 0x2dbdu);
    clear_side_panels(&rectangle);
    W1C_CALL(w1c_flush_screen_g8)(2);
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0, 0, 0x15e, 0x9c);
    W1C_CALL(w1c_copy_picture_to_window_g2)(0x2b2e, &rectangle, 0xd, 7);
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0x160, 0, 0xdb, 0x9c);
    W1C_CALL(w1c_copy_picture_to_window_g2)(0x2b2e, &rectangle, 0x199, 7);
    W1C_CALL(w1c_demo_release_picture)(0x2b2e);
    W1C_CALL(w1c_restore_pointer_g2)();
    W1C_CALL(w1c_draw_war_notice_g4)(0x2dc7);
    for (uint16_t i = 0; i < 8; ++i) {
        if (w1b_word(alive, 0, (uint16_t)(2u * i)) == 0) {
            continue;
        }
        for (uint16_t j = 0; j < 8; ++j) {
            const uint16_t cell = (uint16_t)(16u * i + 2u * j);

            if (w1b_word(alive, 0, (uint16_t)(2u * j)) == 0) {
                continue;
            }
            if (w1b_word(human, 0, (uint16_t)(2u * j)) == 1) {
                w1b_put(hostility, 0, cell, (uint16_t)W1C_CALL(w1c_dice_r9e)(1, 1000, 100));
                w1b_put(target, 0, (uint16_t)(2u * i), w1b_word(side, 0, 0));
            } else {
                w1b_put(hostility, 0, cell, 0);
            }
        }
    }
    W1C_CALL(w1c_hide_pointer_g2)();
    clear_side_panels(&rectangle);
    W1C_CALL(w1c_flush_screen_g8)(0);
    W1C_CALL(w1c_demo_redraw_strategic_map)(1, 1);
    W1C_CALL(w1c_demo_redraw_tactical_view)();
    W1C_CALL(w1c_demo_redraw_command_panel)();
    W1C_CALL(w1c_restore_pointer_g2)();
}
