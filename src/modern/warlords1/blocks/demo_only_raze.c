#include <stdint.h>
#include <string.h>

#include "block_hooks.h"
#include "block_words.h"
#include "construction.h"
#include "gameplay.h"

/* Demo 1.02 confirmed raze (1fb6:9b2a). The Retail counterpart is 3043:009a (blocks/legacy_p3c_b7.c). */

/* Retail 3435:0020 (blocks/seg_3435.c); Demo 1fb6:d816. */
uint16_t w1_set_rectangle_bounds(uint8_t *rectangle, uint16_t rectangle_offset, uint16_t x, uint16_t y,
                                 uint16_t width, uint16_t height);

W1C_CALLEE_HOOK(int16_t, w1c_demo_rz_raze_city, (int16_t x, int16_t y))
W1C_CALLEE_HOOK(void, w1c_demo_rz_redraw_tactical, (void))
W1C_CALLEE_HOOK(void, w1c_demo_rz_notice, (uint8_t *text))
W1C_CALLEE_HOOK(void, w1c_demo_rz_hide_pointer, (void))
W1C_CALLEE_HOOK(void, w1c_demo_rz_restore_pointer, (void))
W1C_CALLEE_HOOK(void, w1c_demo_rz_status, (uint8_t *text))
W1C_CALLEE_HOOK(void, w1c_demo_rz_wait_for_disk, (int16_t disk))
W1C_CALLEE_HOOK(int16_t, w1c_demo_rz_load_picture, (uint16_t picture, uint16_t name))
W1C_CALLEE_HOOK(int16_t, w1c_demo_rz_sprintf, (uint8_t *buffer, uint16_t format, uint16_t name))
W1C_CALLEE_HOOK(void, w1c_demo_rz_copy_picture, (uint16_t picture, const uint8_t *rectangle, int16_t x,
                                                 int16_t y))
W1C_CALLEE_HOOK(void, w1c_demo_rz_play_effect, (int16_t effect))
W1C_CALLEE_HOOK(void, w1c_demo_rz_free_picture, (uint16_t picture))
W1C_CALLEE_HOOK(void, w1c_demo_rz_redraw_strategic, (int16_t first, int16_t second))
W1C_CALLEE_HOOK(void, w1c_demo_rz_redraw_command_panel, (void))

static W1SavedGame demo_raze_game;

/* Demo 1fb6:9b2a (332 bytes). The raze command after its confirmation. Kind 9 is a tower: the live
   w1_raze_fortification turns the square into terrain 12 (the map from offset 42h of segment 2b6ch, 109
   words a row, `tiles` from that offset), the tactical view is redrawn and "The tower is destroyed!"
   (DGROUP 69d2h) shows. Any other kind razes the city at (x, y) (the original 1fb6:9c7a, whose result
   names it): with the pointer hidden, status "Please wait .." (69eah), resource disk 3, then the picture
   at 6a34h is loaded from RAZE.LBM, or ERAZE.LBM when the display word 7bdch is 0. When it loads (0),
   the city's name (format 6a0ch, record 3a90h + 100 * city, name at +4) goes on the status line, the
   picture is copied to the window at (8, 5) through a 360 by 160 rectangle, sampled effect 0 plays and the
   picture is freed; otherwise the tactical view is redrawn. The pointer returns, the strategic map is
   redrawn (1, 1), "%s is in ruins!" (6a23h) shows and the tactical view is redrawn. The command panel is
   redrawn last. `strings` is the text from DGROUP 69d2h, `display` the word at 7bdch. */
void w1_demo_apply_confirmed_raze(int16_t x, int16_t y, int16_t kind, uint8_t *tiles, uint8_t *strings,
                                  const uint8_t *display)
{
    if (kind == 9) {
        W1ConstructionOrder order;

        memset(&order, 0, sizeof order);
        order.action = W1_RAZE_TOWER;
        order.x = x;
        order.y = y;
        demo_raze_game.production.tiles = (uint16_t *)(void *)tiles;
        (void)w1_raze_fortification(&order, W1_DEMO_102, &demo_raze_game);
        W1C_CALL(w1c_demo_rz_redraw_tactical)();
        W1C_CALL(w1c_demo_rz_notice)(strings);
    } else {
        uint8_t text[64];
        uint8_t frame[8];
        const int16_t city = W1C_CALL(w1c_demo_rz_raze_city)(x, y);
        const uint16_t name = (uint16_t)(100 * city + 0x3a94);

        memset(text, 0, sizeof text);
        W1C_CALL(w1c_demo_rz_hide_pointer)();
        W1C_CALL(w1c_demo_rz_status)(strings + (0x69ea - 0x69d2));
        W1C_CALL(w1c_demo_rz_wait_for_disk)(3);
        if (W1C_CALL(w1c_demo_rz_load_picture)(0x6a34, w1b_word(display, 0, 0) != 0 ? 0x69f9 : 0x6a02) == 0) {
            (void)W1C_CALL(w1c_demo_rz_sprintf)(text, 0x6a0c, name);
            W1C_CALL(w1c_demo_rz_status)(text);
            (void)w1_set_rectangle_bounds(frame, 0, 0, 0, 0x168, 0xa0);
            W1C_CALL(w1c_demo_rz_copy_picture)(0x6a34, frame, 8, 5);
            W1C_CALL(w1c_demo_rz_play_effect)(0);
            W1C_CALL(w1c_demo_rz_free_picture)(0x6a34);
        } else {
            W1C_CALL(w1c_demo_rz_redraw_tactical)();
        }
        W1C_CALL(w1c_demo_rz_restore_pointer)();
        W1C_CALL(w1c_demo_rz_redraw_strategic)(1, 1);
        (void)W1C_CALL(w1c_demo_rz_sprintf)(text, 0x6a23, name);
        W1C_CALL(w1c_demo_rz_notice)(text);
        W1C_CALL(w1c_demo_rz_redraw_tactical)();
    }
    W1C_CALL(w1c_demo_rz_redraw_command_panel)();
}
