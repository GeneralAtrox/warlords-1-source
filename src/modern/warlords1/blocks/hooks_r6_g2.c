#include <stdint.h>

#include "block_hooks.h"

/* Compare-DLL hooks for the original callees of the round 6 group 2 rebuilds (hooks_r6_g2.h). */
W1C_CALLEE_HOOK(uint16_t, w1c_release_picture_planes_g2, (uint8_t *picture))
W1C_CALLEE_HOOK(uint16_t, w1c_allocate_planar_picture_with_plane_count_g2,
                (uint8_t *picture, uint16_t width, uint16_t height, uint16_t planes))
W1C_CALLEE_HOOK(void, w1c_setup_message_g2, (uint16_t x, uint16_t y, uint16_t text, uint16_t colour, uint16_t flags))
W1C_CALLEE_HOOK(void, w1c_wait_for_setup_key_g2, (void))
W1C_CALLEE_HOOK(void, w1c_exit_game_to_dos_g2, (void))
W1C_CALLEE_HOOK(void, w1c_draw_masked_sprite_g2, (uint16_t picture, uint64_t *rectangle, int16_t x, int16_t y,
                                                  uint16_t mask, uint16_t mask_x, uint16_t mask_y))
W1C_CALLEE_HOOK(uint16_t, w1c_allocate_planar_picture_g2, (uint8_t *picture, uint16_t width, uint16_t height))
W1C_CALLEE_HOOK(void, w1c_fatal_error_g2, (uint16_t message))
W1C_CALLEE_HOOK(uint16_t, w1c_draw_strategic_cities_g2, (void))
W1C_CALLEE_HOOK(void, w1c_button_variant_g2, (int16_t id, int16_t variant))
W1C_CALLEE_HOOK(void, w1c_button_state_g2, (int16_t id, int16_t state))
W1C_CALLEE_HOOK(uint16_t, w1c_create_board_window_g2,
                (uint16_t window, uint8_t *rectangle, uint16_t title, uint16_t style, uint16_t flags))
