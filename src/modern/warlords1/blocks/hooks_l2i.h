#ifndef WARLORDS1_HOOKS_L2I_H
#define WARLORDS1_HOOKS_L2I_H
#include <stdint.h>
#include "block_hooks.h"

/* Original callees of the legacy list 2i checks (hooks_l2i.c defines them). The checks pin them to RETF or a
   small seeded stub, so only the calls and their arguments are compared. */
W1C_CALLEE(void, w1c_war_heading_l2i, (uint16_t text)); /* 2e41:0b48 */
W1C_CALLEE(void, w1c_war_bar_l2i, (int16_t side, int16_t value)); /* 2e41:0bf6 */
W1C_CALLEE(int16_t, w1c_side_indicators_l2i, (int16_t side, int16_t current)); /* 2e41:0856 */
W1C_CALLEE(int16_t, w1c_offer_dialog_l2i, (int16_t dialog)); /* 1312:20d8 */
W1C_CALLEE(void, w1c_draw_frame_l2i, (uint64_t *rectangle, int16_t light, int16_t dark)); /* 34ef:023a */
#endif
