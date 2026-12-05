#include <stdint.h>

#include "block_hooks.h"

/* Compare-DLL hooks for the original callees of the round 7 batch 8 rebuilds (declared in hooks_r7_g8.h). */
W1C_CALLEE_HOOK(void, w1c_open_notice_g8, (uint16_t message))
W1C_CALLEE_HOOK(void, w1c_show_battle_map_effect_g8, (uint16_t x, uint16_t y))
W1C_CALLEE_HOOK(void, w1c_draw_setup_row_g8, (int16_t row))
W1C_CALLEE_HOOK(int16_t, w1c_hit_test_setup_menu_g8, (void))
W1C_CALLEE_HOOK(int16_t, w1c_decode_setup_shortcut_g8, (uint16_t key))
W1C_CALLEE_HOOK(void, w1c_cycle_setup_control_g8, (int16_t row))
W1C_CALLEE_HOOK(int16_t, w1c_hit_test_vector_buttons_g8, (void))
W1C_CALLEE_HOOK(int16_t, w1c_decode_vector_key_g8, (uint16_t key))
W1C_CALLEE_HOOK(void, w1c_draw_vector_button_g8, (int16_t button, int16_t phase, int16_t choice))
W1C_CALLEE_HOOK(uint16_t, w1c_draw_status_message_g8, (uint8_t *unused_text))
W1C_CALLEE_HOOK(int16_t, w1c_sprintf_name_g8,
                (uint8_t *unused_destination, uint16_t format, uint16_t first, uint8_t *unused_name))
W1C_CALLEE_HOOK(int16_t, w1c_sprintf_name_round_g8,
                (uint8_t *unused_destination, uint16_t format, uint16_t first, uint8_t *unused_name, uint16_t round))
W1C_CALLEE_HOOK(void, w1c_set_board_ink_g8, (uint16_t context, uint16_t ink))
W1C_CALLEE_HOOK(void, w1c_describe_army_g8, (uint16_t word, int16_t first, int16_t second, uint16_t destination))
W1C_CALLEE_HOOK(void, w1c_handle_tile_g8, (uint16_t x, uint16_t y))
W1C_CALLEE_HOOK(uint16_t, w1c_city_at_tile_g8, (uint16_t x, uint16_t y))
W1C_CALLEE_HOOK(void, w1c_open_review_g8, (uint16_t city))
W1C_CALLEE_HOOK(void, w1c_tile_command_g8, (uint16_t argument))
W1C_CALLEE_HOOK(void, w1c_inspect_tile_g8, (uint16_t x, uint16_t y))
W1C_CALLEE_HOOK(void, w1c_prepare_review_g8, (uint16_t first, uint16_t second))
W1C_CALLEE_HOOK(void, w1c_draw_strategic_map_g8, (uint16_t city, uint16_t flag))
W1C_CALLEE_HOOK(void, w1c_finish_review_g8, (void))
W1C_CALLEE_HOOK(void, w1c_draw_unit_icon_g8, (uint16_t picture, uint16_t side, uint16_t unit, uint16_t x, uint16_t y))
W1C_CALLEE_HOOK(void, w1c_prepare_picture_g8, (uint16_t picture, uint16_t value))
W1C_CALLEE_HOOK(void, w1c_flush_screen_g8, (uint16_t value))
W1C_CALLEE_HOOK(void, w1c_run_cursor_g8, (uint16_t address))
W1C_CALLEE_HOOK(void, w1c_start_game_g8, (void))
W1C_CALLEE_HOOK(void, w1c_sound_effect_g8, (int16_t effect))
W1C_CALLEE_HOOK(uint16_t, w1c_draw_status_word_g8, (uint16_t text))
W1C_CALLEE_HOOK(uint16_t, w1c_dispatch_setup_input_g8, (void))
