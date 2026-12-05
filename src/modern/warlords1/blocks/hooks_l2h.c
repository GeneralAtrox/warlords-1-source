#include <stdint.h>

#include "block_hooks.h"

/* Compare-DLL hooks for the original callees of the legacy list 2h checks (hooks_l2h.h). */
W1C_CALLEE_HOOK(int16_t, w1c_confirm_build_l2h, (int16_t kind, int16_t defense, int16_t price))
W1C_CALLEE_HOOK(void, w1c_report_title_l2h, (uint16_t title))
W1C_CALLEE_HOOK(void, w1c_report_bar_l2h, (int16_t side, int16_t value))
W1C_CALLEE_HOOK(int16_t, w1c_side_strength_l2h, (int16_t side, int16_t flag))
W1C_CALLEE_HOOK(void, w1c_plot_l2h, (int16_t x, int16_t y))
W1C_CALLEE_HOOK(void, w1c_board_refresh_l2h, (void))
