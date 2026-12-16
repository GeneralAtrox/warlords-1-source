#include "block_edition.h"
#include "player_orders.h"
#include "hooks_r7_g8.h"
#include "hooks_r10a.h"

W1C_CALLEE(void, w1c_pointer_position_31e1_0004_r9f, (int16_t *unused_x, int16_t *unused_y));
W1C_CALLEE(void, w1c_move_selection_1cdf_0000_r9f, (int16_t x, int16_t y));
W1C_CALLEE(void, w1c_attack_facing_2289_0004_r9f, (int16_t facing));
W1C_CALLEE(void, w1c_deselect_p3c2, (int16_t tile, int16_t marker, int16_t panel));
W1C_CALLEE_HOOK(int16_t, w1c_pixel_facing, (void))
#ifdef W1C_DEMO_102
W1C_CALLEE_HOOK(uint16_t, w1c_demo_group_click, (void))
#endif

static int16_t pixel_button(int16_t id)
{
    return W1C_CALL(w1c_get_board_button_state_g1)(id);
}

static void pixel_send(int16_t x, int16_t y)
{
    W1C_CALL(w1c_handle_tile_g8)((uint16_t)x, (uint16_t)y);
}

static int16_t pixel_city(int16_t x, int16_t y)
{
    uint16_t record = W1C_CALL(w1c_city_at_tile_g8)((uint16_t)x, (uint16_t)y);
    return record ? (int16_t)((record - W1C_ADDR(0x4632, 0x3a90)) / 100) : -1;
}

/* 3232:000e. Let the original read the hotspot and control table. Translate
   the live order to its DOS call, with the same near city record and flags. */
int16_t w1b_dispatch_player_pixel(int16_t event, const uint8_t *left, const uint8_t *top,
                                  const uint8_t *mode, const uint8_t *review, const uint8_t *selection,
                                  const uint8_t *side, const uint8_t *cities, uint8_t *current)
{
    static const W1PixelControls controls = {pixel_button, pixel_send, pixel_city};
    W1PixelClick p;
    int16_t result;
    W1C_CALL(w1c_pointer_position_31e1_0004_r9f)(&p.px, &p.py);
    p.left = (int16_t)w1b_word(left, 0, 0);
    p.top = (int16_t)w1b_word(top, 0, 0);
    p.mode = (int16_t)w1b_word(mode, 0, 0);
    p.review = w1b_word(review, 0, 0);
    p.selected = w1b_word(selection, 0, 0) || w1b_word(selection, 0, 2);
    p.side = *side;
    p.cities = (const W1ProductionCity *)(const void *)cities;
    p.action = W1_PIXEL_PICK; /* A stale order must be cleared even for inactive modes. */
#ifdef W1C_DEMO_102
    /* 1fb6:b8e8 uses event 2 for deselection in modes 0 and 3 only.
       Mode 1 always attacks. Translate to the live dispatcher's event 3. */
    event = event == 2 && p.selected && p.mode != 1 ? 3 : 1;
#endif
    result = w1_dispatch_player_pixel(&p, event, &controls);
    switch (p.action) {
    case W1_PIXEL_REVIEW: {
        uint16_t record = (uint16_t)(W1C_ADDR(0x4632, 0x3a90) + 100 * p.city);
        w1b_put(current, 0, 0, record);
        W1C_CALL(w1c_open_review_g8)(record);
        break;
    }
    case W1_PIXEL_REJECT:
        W1C_CALL(w1c_button_state_r10a)(2, 1);
        W1C_CALL(w1c_tone_r10a)();
        break;
    case W1_PIXEL_PICK:
#ifdef W1C_DEMO_102
        W1C_CALL(w1c_tile_command_g8)(W1C_CALL(w1c_demo_group_click)());
#else
        W1C_CALL(w1c_tile_command_g8)(0);
#endif
        break;
    case W1_PIXEL_MARCH:
        W1C_CALL(w1c_move_selection_1cdf_0000_r9f)(0, 0);
        break;
    case W1_PIXEL_ATTACK:
        W1C_CALL(w1c_attack_facing_2289_0004_r9f)(W1C_CALL(w1c_pixel_facing)());
        break;
    case W1_PIXEL_DESELECT:
        W1C_CALL(w1c_deselect_p3c2)(1, 1, 1);
        break;
    case W1_PIXEL_INSPECT:
        W1C_CALL(w1c_inspect_tile_g8)((uint16_t)p.x, (uint16_t)p.y);
        break;
    case W1_PIXEL_NONE:
        break;
    }
    return result;
}
