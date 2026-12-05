#ifndef WARLORDS1_HOOKS_L2H_H
#define WARLORDS1_HOOKS_L2H_H
#include <stdint.h>
#include "block_hooks.h"

/* Original callees of the legacy list 2h checks (hooks_l2h.c defines them). The checks pin them to RETF or small
   seeded stubs, so only their calls and arguments are compared. */
W1C_CALLEE(int16_t, w1c_confirm_build_l2h, (int16_t kind, int16_t defense, int16_t price)); /* 1312:2322 */
W1C_CALLEE(void, w1c_report_title_l2h, (uint16_t title)); /* 2e41:0b48 */
W1C_CALLEE(void, w1c_report_bar_l2h, (int16_t side, int16_t value)); /* 2e41:0bf6 */
W1C_CALLEE(int16_t, w1c_side_strength_l2h, (int16_t side, int16_t flag)); /* 2e41:069c */
W1C_CALLEE(void, w1c_plot_l2h, (int16_t x, int16_t y)); /* 34ef:001e */
W1C_CALLEE(void, w1c_board_refresh_l2h, (void)); /* 1c65:000c */
#endif
