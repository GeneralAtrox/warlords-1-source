#ifndef WARLORDS1_HOOKS_GROUP2_H
#define WARLORDS1_HOOKS_GROUP2_H
#include <stdint.h>

#include "block_hooks.h"

/* Original callees of the seg_*.c rebuilds (hooks_group2.c defines them). The rectangle callees take an
   8-byte pointee (uint64_t) so a local rectangle is copied whole through the checker's scratch area. */
W1C_CALLEE(uint16_t, w1c_set_rectangle_bounds_g2,
           (uint64_t *rectangle, uint16_t x, uint16_t y, uint16_t width, uint16_t height));
W1C_CALLEE(int16_t, w1c_board_pointer_in_rectangle_g2, (uint64_t *rectangle));
W1C_CALLEE(void, w1c_window_rectangle_to_screen_g2, (uint64_t *rectangle));
W1C_CALLEE(uint16_t, w1c_set_active_drawing_ink_g2, (int16_t ink));
W1C_CALLEE(void, w1c_measure_bitmap_text_g2, (const uint8_t *text, int16_t *width, int16_t *height));
W1C_CALLEE(void, w1c_release_font_descriptor_g2, (uint16_t descriptor));
W1C_CALLEE(int16_t, w1c_rectangle_contains_point_g2, (uint8_t *rectangle, int16_t x, int16_t y));
W1C_CALLEE(uint16_t, w1c_mix_setup_poll_state_g2, (uint16_t mask));

#endif
