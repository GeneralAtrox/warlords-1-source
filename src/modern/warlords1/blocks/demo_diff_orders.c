#include "demo_diff_orders.h"
#include "block_hooks.h"
#include "block_words.h"
#include "block_io.h"
#include "hooks_r5_g2.h"
#include "hooks_r10c.h"
#include "hooks_r10a.h"

/* 1000:b926..b92e calls 1fb6:6ea0 with no stack arguments. The Retail
   callback takes a clear flag, so it cannot be used for this call. */
W1C_CALLEE_HOOK(void, w1c_demo_army_status, (void))

void w1_demo_order_status(void)
{
    W1C_CALL(w1c_demo_army_status)();
}

/* 1fb6:9b0c. The Demo has no interactive raze dialog. */
int16_t w1_demo_offer_razing(void)
{
    W1C_CALL(w1c_war_notice_r10a)(0x698a);
    W1C_CALL(w1c_redraw_panel_r10a)();
    return 0;
}

uint16_t w1b_count_owned_cities(const uint8_t *cities, uint8_t *counts);

/* 1000:a358. The Demo counts cities but never opens a surrender dialog.
   Its final largest-opponent scan writes no results. */
uint16_t w1_demo_offer_surrender(const uint8_t *offered, uint8_t *counts, const uint8_t *alive,
                                 const uint8_t *human, const uint8_t *cities, const uint8_t *flag)
{
    if (w1b_word(offered, 0, 0)) return 0;
    w1b_count_owned_cities(cities, counts);
    for (uint16_t at = 0; at < 16; at += 2) {
        if (w1b_word(alive, 0, at) && w1b_word(human, 0, at) == 1) return 0;
    }
    if (w1b_word(flag, 0, 0)) return 0;
    W1C_CALL(w1c_war_notice_r10a)(0x2cfc);
    W1C_CALL(w1c_war_notice_r10a)(0x2d18);
    W1C_CALL(w1c_war_notice_r10a)(0x2d28);
    return 1;
}

/* 1000:8daa. The first turn introduces the demo. On turn 40 the
   second flag latches and all eight factions become human. */
void w1_demo_turn_notices(uint8_t *flags, uint8_t *messages)
{
    uint16_t turn = w1b_word(w1_near_pointer(0xa8f6), 0, 0);

    if (turn == 1) {
        W1C_CALL(w1c_notice_r10c)(messages + 0x2a);
        W1C_CALL(w1c_notice_r10c)(messages + 0x54);
    }
    if (turn == 40 && !w1b_word(flags, 0, 2)) {
        W1C_CALL(w1c_notice_r10c)(messages + 0x7e);
        W1C_CALL(w1c_notice_r10c)(messages + 0xac);
        w1b_put(flags, 0, 2, 1);
        w1b_put(w1_near_pointer(0x1b6e), 0, 0, 1);
        w1b_put(w1_near_pointer(0x1b70), 0, 0, 1);
        for (uint16_t i = 0; i < 16; i += 2) w1b_put(w1_near_pointer(0x7358), 0, i, 1);
    }
}

W1C_CALLEE_HOOK(int16_t, w1c_demo_unit_load, (uint16_t picture, uint16_t path))
W1C_CALLEE_HOOK(void, w1c_demo_unit_release, (uint16_t picture))

/* 1fb6:9050 opens the mode-specific file by name. A zero return
   means the scratch picture is ready to blit. */
void w1_demo_unit_art(const uint16_t *r)
{
    uint16_t name = w1b_word(w1_near_pointer(0x7bdc), 0, 0) ? 0x682a : 0x6832;
    if (W1C_CALL(w1c_demo_unit_load)(0x954c, name) != 0) return;
    W1C_CALL(w1c_blit_g2)(0x954c, r[0], r[1], r[2], r[3], 0x7cd4, r[4], r[5]);
    W1C_CALL(w1c_demo_unit_release)(0x954c);
}
