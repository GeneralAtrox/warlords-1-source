#include <stdint.h>

#include "block_hooks.h"

/* Compare-DLL hooks for the original callees of the legacy list 2i checks (hooks_l2i.h). */
W1C_CALLEE_HOOK(void, w1c_war_heading_l2i, (uint16_t text))
W1C_CALLEE_HOOK(void, w1c_war_bar_l2i, (int16_t side, int16_t value))
W1C_CALLEE_HOOK(int16_t, w1c_side_indicators_l2i, (int16_t side, int16_t current))
W1C_CALLEE_HOOK(int16_t, w1c_offer_dialog_l2i, (int16_t dialog))
W1C_CALLEE_HOOK(void, w1c_draw_frame_l2i, (uint64_t *rectangle, int16_t light, int16_t dark))
