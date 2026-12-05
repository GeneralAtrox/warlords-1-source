#ifndef WARLORDS1_HOOKS_R5G1_H
#define WARLORDS1_HOOKS_R5G1_H
#include <stdint.h>

#include "block_hooks.h"

/* Original callees of the *_r5.c rebuilds. The pinned-pointer callbacks (w1c_pin_*) are the targets of
   far pointers in DGROUP that the original loads at run time; the spec pins them to original code. */
W1C_CALLEE(uint32_t, w1c_read_bios_ticks_g1, (uint8_t *ticks));
W1C_CALLEE(uint16_t, w1c_queue_sound_sequence_g1, (uint16_t sequence, int16_t first, int16_t second, int16_t third));
W1C_CALLEE(uint16_t, w1c_play_sound_triple_g1, (uint16_t first, uint16_t second, uint16_t third, int16_t a, int16_t b, int16_t c));
W1C_CALLEE(void, w1c_stop_sound_channels_g1, (void));
W1C_CALLEE(void, w1c_sound_vector_install_g1, (void));
W1C_CALLEE(void, w1c_sound_vector_restore_g1, (void));
W1C_CALLEE(void, w1c_sound_driver_select_g1, (void));
W1C_CALLEE(uint16_t, w1c_int86_g1, (int16_t number, uint8_t *input, uint8_t *output));
W1C_CALLEE(void, w1c_pin_effect_g1, (int16_t effect_id));
W1C_CALLEE(void, w1c_pin_mode_g1, (uint16_t mode));
W1C_CALLEE(void, w1c_pin_close_g1, (void));
W1C_CALLEE(void, w1c_pin_cell_g1, (int16_t column, uint16_t row, int16_t code, uint16_t option_a, uint16_t option_b, uint16_t flag));
W1C_CALLEE(void, w1c_pin_blit8_g1, (uint16_t source, int16_t source_x, int16_t source_y, int16_t width, int16_t height, uint16_t destination, int16_t destination_x, int16_t destination_y));
W1C_CALLEE(void, w1c_pin_blit11_g1, (uint16_t source, int16_t source_x, int16_t source_y, int16_t width, int16_t height, uint16_t destination, int16_t destination_x, int16_t destination_y, uint16_t mask, int16_t mask_x, int16_t mask_y));
W1C_CALLEE(void, w1c_mouse_ratio_g1, (uint16_t horizontal, uint16_t vertical));
W1C_CALLEE(void, w1c_mouse_limits_g1, (int16_t left, int16_t top, int16_t right, int16_t bottom));
W1C_CALLEE(void, w1c_mouse_position_g1, (int16_t x, int16_t y));
W1C_CALLEE(uint16_t, w1c_mouse_state_g1, (uint8_t *x, uint8_t *y));
W1C_CALLEE(void, w1c_window_point_to_screen_g1, (uint8_t *point));
W1C_CALLEE(uint32_t, w1c_default_button_focus_g1, (uint8_t *button));
W1C_CALLEE(void, w1c_invert_rectangle_g1, (uint16_t picture, uint8_t *rectangle, uint16_t color));
W1C_CALLEE(void, w1c_move_pointer_into_rectangle_g1, (uint8_t *rectangle, uint16_t x, uint16_t y));
W1C_CALLEE(void, w1c_hide_pointer_g1, (void));
W1C_CALLEE(void, w1c_restore_pointer_g1, (void));
W1C_CALLEE(void, w1c_draw_pointer_g1, (uint16_t x, uint16_t y));
W1C_CALLEE(int16_t, w1c_pointer_in_rectangle_g1, (uint8_t *rectangle));
W1C_CALLEE(void, w1c_redraw_visible_tile_g1, (uint16_t x, uint16_t y));
W1C_CALLEE(void, w1c_advance_marker_frame_g1, (uint16_t tick));
W1C_CALLEE(void, w1c_draw_selection_cursor_g1, (uint16_t x, uint16_t y, uint16_t image, uint16_t style, uint16_t option));
W1C_CALLEE(void, w1c_dos_time_g1, (uint8_t *time));
W1C_CALLEE(uint16_t, w1c_bios_ticks_g1, (uint16_t mode, uint8_t *ticks));
W1C_CALLEE(uint16_t, w1c_fopen_g1, (uint8_t *name, uint8_t *mode));
W1C_CALLEE(uint16_t, w1c_fclose_g1, (uint16_t stream));
W1C_CALLEE(void, w1c_reset_ega_write_state_g1, (void));
W1C_CALLEE(uint16_t, w1c_fill_color_g1, (uint16_t color));
W1C_CALLEE(uint16_t, w1c_srand_source_g1, (uint16_t zero));
W1C_CALLEE(void, w1c_ms_srand_g1, (uint16_t seed));
W1C_CALLEE(uint16_t, w1c_ms_rand_g1, (void));
#endif
