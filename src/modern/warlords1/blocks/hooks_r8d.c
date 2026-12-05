#include <stdint.h>

#include "block_hooks.h"

/* Compare-DLL hooks for the original callees of the round 8 batch D rebuilds (hooks_r8d.h). */
W1C_CALLEE_HOOK(void, w1c_configure_pointer_motion_g13, (uint16_t cursor))
W1C_CALLEE_HOOK(void, w1c_read_pointer_xy_g13, (uint16_t out_x, uint16_t out_y))
W1C_CALLEE_HOOK(uint16_t, w1c_mouse_reset_g13, (void))
W1C_CALLEE_HOOK(void, w1c_allow_video_memory_g13, (uint16_t picture))
W1C_CALLEE_HOOK(int16_t, w1c_map_navigation_key_g13, (int16_t key))
W1C_CALLEE_HOOK(int16_t, w1c_keypad_army_order_g13, (int16_t key))
W1C_CALLEE_HOOK(void, w1c_activate_board_button_g13, (uint16_t hold))
