#include <stdint.h>

#include "block_hooks.h"

/* Compare-DLL hooks for the original callees of the round 8 batch c rebuilds (hooks_r8c.h). */
W1C_CALLEE_HOOK(uint16_t, w1c_paid_offer_controls_r8c, (void))
W1C_CALLEE_HOOK(void, w1c_draw_paid_hero_offer_r8c, (int16_t city, int16_t price))
W1C_CALLEE_HOOK(uint16_t, w1c_pointer_test_r8c, (void))
W1C_CALLEE_HOOK(uint16_t, w1c_step_tactical_focus_r8c, (int16_t direction))
W1C_CALLEE_HOOK(uint16_t, w1c_page_tactical_view_r8c, (int16_t direction))
