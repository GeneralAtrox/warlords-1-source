#ifndef WARLORDS1_HOOKS_R8C_H
#define WARLORDS1_HOOKS_R8C_H
#include <stdint.h>
#include "block_hooks.h"

/* Original callees of the round 8 batch c rebuilds (hooks_r8c.c defines them). */

/* 155c:00ee: installs the paid recruitment control table and returns its near address. */
W1C_CALLEE(uint16_t, w1c_paid_offer_controls_r8c, (void));
/* 1888:047e: draws the paid recruitment window for a city and a price. */
W1C_CALLEE(void, w1c_draw_paid_hero_offer_r8c, (int16_t city, int16_t price));
/* 17f0:0006: the pointer test the board dialogs make before focusing their first control. */
W1C_CALLEE(uint16_t, w1c_pointer_test_r8c, (void));
/* 1a12:0a84 and 1a12:0b1c: one focus step and one page of the tactical view (both redraw). */
W1C_CALLEE(uint16_t, w1c_step_tactical_focus_r8c, (int16_t direction));
W1C_CALLEE(uint16_t, w1c_page_tactical_view_r8c, (int16_t direction));
#endif
