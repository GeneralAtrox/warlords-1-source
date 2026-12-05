#ifndef WARLORDS1_HOOKS_R6G1_H
#define WARLORDS1_HOOKS_R6G1_H
#include <stdint.h>

#include "block_hooks.h"

/* Original callees of the *_r6.c rebuilds of round six, group 1. Names end in _g1. */
W1C_CALLEE(uint16_t, w1c_release_picture_planes_g1, (uint8_t *picture));
W1C_CALLEE(void, w1c_draw_board_button_g1, (uint8_t *button));
W1C_CALLEE(int16_t, w1c_get_board_button_state_g1, (int16_t id));
W1C_CALLEE(uint16_t, w1c_find_board_button_under_pointer_g1, (void));
W1C_CALLEE(void, w1c_handle_hero_input_g1, (int16_t id, int16_t argument));
W1C_CALLEE(void, w1c_play_feedback_tone_g1, (void));
W1C_CALLEE(void, w1c_select_vector_production_slot_g1, (int16_t slot));
W1C_CALLEE(uint16_t, w1c_allocate_planar_picture_g1, (uint8_t *picture, int16_t width, uint16_t height));
W1C_CALLEE(void, w1c_print_error_g1, (uint16_t message));
W1C_CALLEE(void, w1c_wait_for_resource_disk_g1, (int16_t disk));
W1C_CALLEE(uint16_t, w1c_load_packed_picture_g1, (uint8_t *picture, const uint8_t *directory, const uint8_t *name));
W1C_CALLEE(void, w1c_initialize_board_menu_g1, (uint16_t descriptor));
#endif
