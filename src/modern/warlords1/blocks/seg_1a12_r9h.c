#include <stdint.h>

#include "block_io.h"
#include "hooks_group2.h"
#include "hooks_r5_g2.h"
#include "hooks_r6_g3.h"
#include "hooks_r9h.h"

/* Tactical view (segment 1a12), round 9 batch h. */

W1C_CALLEE(int16_t, w1c_centre_strategic_1b90_0aee_r9f, (int16_t x, int16_t y));
W1C_CALLEE(int16_t, w1c_pointer_state_17f0_0006_r9f, (void));

static uint16_t word_at(const uint8_t *at)
{
    return (uint16_t)(at[0] | at[1] << 8);
}

/* 1a12:0214 redraw_tactical_view. Centre on the saved focus (ds:af00, ds:af04) through 1b90:0aee, draw terrain,
   ground items and armies (the near helpers 1a12:09a4, 08da(-1, -1), 0536(-1, -1)), copy the 360 by 160 view
   (picture 50ah) to the screen at (8, 5), then mark the selection: the far pointer at ds:b2e2 (offset, segment)
   to its x, y words gives the group marker (1b90:09de) when ds:377c is set, else the army marker (1b90:09a0);
   with no selection and the pointer state (17f0:0006) 0, a human current side (ds:7e86 word of ds:7ea6 = 1)
   gets the keyboard focus action 1a12:02d0. Returns 1. `focus` is ds:af00..af05, `selection` ds:b2e2..b2e5. */
uint16_t w1_redraw_tactical_view_r9h(const uint8_t *focus, const uint8_t *selection, const uint8_t *group,
                                     const uint8_t *human, const uint8_t *side)
{
    uint64_t rectangle = 0;
    uint16_t offset = word_at(selection);
    uint16_t segment = word_at(selection + 2);

    (void)W1C_CALL(w1c_centre_strategic_1b90_0aee_r9f)((int16_t)word_at(focus), (int16_t)word_at(focus + 4));
    W1C_CALL(w1c_draw_viewport_terrain_r9h)();
    W1C_CALL(w1c_draw_ground_items_r9h)(-1, -1);
    W1C_CALL(w1c_draw_visible_armies_r9h)(-1, -1);
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0, 0, 0x168, 0xa0);
    W1C_CALL(w1c_copy_picture_to_window_g2)(0x50a, &rectangle, 8, 5);
    if ((offset | segment) != 0) {
        const uint8_t *point = (const uint8_t *)w1_dos_pointer(segment, offset);

        if (word_at(group) != 0) {
            W1C_CALL(w1c_draw_selected_group_marker_g3)(word_at(point), word_at(point + 2));
        } else {
            W1C_CALL(w1c_draw_selected_army_marker_g3)(word_at(point), word_at(point + 2));
        }
    } else if (W1C_CALL(w1c_pointer_state_17f0_0006_r9f)() == 0 && word_at(human + 2 * word_at(side)) == 1) {
        W1C_CALL(w1c_keyboard_focus_action_r9h)();
    }
    return 1;
}
