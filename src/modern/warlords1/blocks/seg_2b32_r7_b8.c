#include <stdint.h>

#include "hooks_r7_g8.h"

/* 2b32:1082. Refresh the panel for the attack selection. `selected` is the far pointer to the selected army
   (b2e2h) into the army pool (24-byte records, x and y words first), `action` the command-panel action word (bc14h),
   `group` the group word (377ch). With nothing selected the action becomes 999 and the panel is redrawn
   (2d3c:00b8, original). With an army the action becomes 0, the panel is redrawn, the army's tile is redrawn
   (1a12:0412), its individual (group word zero) or group marker drawn (1b90:09a0, 1b90:09de) and the attack cursor
   direction updated (31e1:0042). */
void w1_refresh_retail_attack_selection(const uint8_t *selected, const uint8_t *pool, uint8_t *action,
                                        const uint8_t *group)
{
    const uint8_t *army;
    uint16_t x, y;

    if (w1b_word(selected, 0, 0) == 0 && w1b_word(selected, 0, 2) == 0) {
        w1b_put(action, 0, 0, 999);
        W1C_CALL(w1c_redraw_command_panel_g3)();
        return;
    }
    w1b_put(action, 0, 0, 0);
    W1C_CALL(w1c_redraw_command_panel_g3)();
    army = pool + w1b_word(selected, 0, 0);
    x = w1b_word(army, 0, 0);
    y = w1b_word(army, 0, 2);
    W1C_CALL(w1c_redraw_visible_tile_g1)(x, y);
    if (w1b_word(group, 0, 0) == 0) {
        W1C_CALL(w1c_draw_selected_army_marker_g3)(x, y);
    } else {
        W1C_CALL(w1c_draw_selected_group_marker_g3)(x, y);
    }
    W1C_CALL(w1c_attack_cursor_direction_g3)();
}
