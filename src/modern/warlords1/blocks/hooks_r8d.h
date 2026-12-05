#ifndef WARLORDS1_HOOKS_R8D_H
#define WARLORDS1_HOOKS_R8D_H
#include <stdint.h>

#include "block_hooks.h"

/* Original callees of the round 8 batch D rebuilds (hooks_r8d.c defines them). A DGROUP address the original
   passes on is a plain word here. */

/* 17f0:012c: set up the mouse driver for the pointer picture record (near address). */
W1C_CALLEE(void, w1c_configure_pointer_motion_g13, (uint16_t cursor));
/* 17f0:0632: copy the keyboard/mouse position words into the two words at the given DGROUP addresses. */
W1C_CALLEE(void, w1c_read_pointer_xy_g13, (uint16_t out_x, uint16_t out_y));
/* 36e6:0008: clear the mouse state words and reset the driver; non-zero when a mouse is present. */
W1C_CALLEE(uint16_t, w1c_mouse_reset_g13, (void));
/* 3845:09f2: allow a picture's planes in video memory (picture descriptor address). */
W1C_CALLEE(void, w1c_allow_video_memory_g13, (uint16_t picture));
/* 1a12:0cb4 and 1cdf:08fc: the map navigation keys and the keypad army orders; non-zero when the key was used. */
W1C_CALLEE(int16_t, w1c_map_navigation_key_g13, (int16_t key));
W1C_CALLEE(int16_t, w1c_keypad_army_order_g13, (int16_t key));
/* 1312:0f36: press the board button under the pointer (argument 0). */
W1C_CALLEE(void, w1c_activate_board_button_g13, (uint16_t hold));
#endif
