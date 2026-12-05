#include <stdint.h>

#include "block_hooks.h"

/* Compare-DLL hooks for the original callees of the round 5 group 2 rebuilds (hooks_r5_g2.h). */
W1C_CALLEE_HOOK(void, w1c_hide_pointer_g2, (void))
W1C_CALLEE_HOOK(void, w1c_restore_pointer_g2, (void))
W1C_CALLEE_HOOK(uint16_t, w1c_plot_g2, (uint16_t picture, uint16_t x, uint16_t y, uint16_t ink))
W1C_CALLEE_HOOK(void, w1c_blit_g2, (uint16_t source, uint16_t sx, uint16_t sy, uint16_t width, uint16_t height,
                                    uint16_t destination, uint16_t dx, uint16_t dy))
W1C_CALLEE_HOOK(void, w1c_hspan_g2, (uint16_t picture, uint16_t x, uint16_t y, uint16_t length, uint16_t ink))
W1C_CALLEE_HOOK(void, w1c_vspan_g2, (uint16_t picture, uint16_t x, uint16_t y, uint16_t length, uint16_t ink))
W1C_CALLEE_HOOK(void, w1c_context_hspan_g2, (uint16_t x, uint16_t y, uint16_t length))
W1C_CALLEE_HOOK(void, w1c_context_vspan_g2, (uint16_t x, uint16_t y, uint16_t length))
W1C_CALLEE_HOOK(void, w1c_fill_context_rectangle_g2, (uint64_t *rectangle))
W1C_CALLEE_HOOK(void, w1c_xor_rectangle_g2, (uint16_t picture, uint64_t *rectangle, uint16_t ink))
W1C_CALLEE_HOOK(void, w1c_fill_board_bounds_g2, (uint16_t unused, int16_t x1, int16_t y1, int16_t x2, int16_t y2))
