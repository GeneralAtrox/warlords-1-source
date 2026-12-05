#include <stdint.h>

#include "block_io.h"
#include "hooks_group2.h"
#include "hooks_r5_g2.h"
#include "hooks_r6_g3.h"
#include "hooks_r6g1.h"
#include "hooks_r7_g4.h"
#include "hooks_r7_g5.h"
#include "hooks_r7_g8.h"
#include "hooks_r9e.h"

/* Diplomacy events (segment 1b90), round 9 batch e. */

static uint16_t w1_word(const uint8_t *p, int index)
{
    return (uint16_t)((uint16_t)p[2 * index] | ((uint16_t)p[2 * index + 1] << 8));
}

static void w1_set_word(uint8_t *p, int index, uint16_t value)
{
    p[2 * index] = (uint8_t)value;
    p[2 * index + 1] = (uint8_t)(value >> 8);
}

/* The two side panels of the board window cleared in ink 0. */
static void clear_side_panels(uint64_t *rectangle)
{
    (void)W1C_CALL(w1c_set_active_drawing_ink_g2)(0);
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(rectangle, 8, 5, 0x168, 0xa0);
    W1C_CALL(w1c_fill_context_rectangle_g2)(rectangle);
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(rectangle, 0x198, 5, 0xe0, 0xa0);
    W1C_CALL(w1c_fill_context_rectangle_g2)(rectangle);
}

/* 1b90:0730. The No Quarter interlude: status line 3725h, disk 2, the HEAD picture (11a6:067c id 3) faded in over
   both panels, then the war notice 3735h. Every living side (words ds:2322) then sets its hostility row (8 words
   at ds:b804 + 16 * side) for every living side: a dice roll (1, 1000, 100) towards a human one (ds:7e86 = 1),
   whose war target (ds:cc74 + 2 * side) becomes the current side (ds:7ea6), else 0. Finally the panels are
   cleared, the palette restored and the board redrawn. All callees original. */
void w1_start_no_quarter_war_r9e(const uint8_t *alive, const uint8_t *human, const uint8_t *side,
                                 uint8_t *hostility, uint8_t *target)
{
    uint64_t rectangle = 0;
    int i;
    int j;

    W1C_CALL(w1c_hide_pointer_g2)();
    (void)W1C_CALL(w1c_draw_status_word_g8)(0x3725);
    W1C_CALL(w1c_wait_for_resource_disk_g1)(2);
    if (W1C_CALL(w1c_load_retail_dialog_picture_r9e)(3) != 0) {
        clear_side_panels(&rectangle);
        W1C_CALL(w1c_flush_screen_g8)(2);
        (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0, 0, 0x15e, 0x9c);
        W1C_CALL(w1c_copy_picture_to_window_g2)(0x2ee, &rectangle, 0xd, 7);
        (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0x160, 0, 0xdb, 0x9c);
        W1C_CALL(w1c_copy_picture_to_window_g2)(0x2ee, &rectangle, 0x199, 7);
        (void)W1C_CALL(w1c_release_picture_planes_g1)((uint8_t *)w1_near_pointer(0x2ee));
    }
    W1C_CALL(w1c_restore_pointer_g2)();
    W1C_CALL(w1c_draw_war_notice_g4)(0x3735);
    for (i = 0; i < 8; ++i) {
        if (w1_word(alive, i) == 0) {
            continue;
        }
        for (j = 0; j < 8; ++j) {
            if (w1_word(alive, j) == 0) {
                continue;
            }
            if (w1_word(human, j) == 1) {
                w1_set_word(hostility, 8 * i + j, (uint16_t)W1C_CALL(w1c_dice_r9e)(1, 1000, 100));
                w1_set_word(target, i, w1_word(side, 0));
            } else {
                w1_set_word(hostility, 8 * i + j, 0);
            }
        }
    }
    W1C_CALL(w1c_hide_pointer_g2)();
    clear_side_panels(&rectangle);
    W1C_CALL(w1c_flush_screen_g8)(0);
    W1C_CALL(w1c_prepare_review_g8)(1, 1);
    (void)W1C_CALL(w1c_redraw_tactical_view_g5)();
    W1C_CALL(w1c_redraw_command_panel_g3)();
    W1C_CALL(w1c_restore_pointer_g2)();
}
