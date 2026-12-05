#include <stdint.h>

#include "block_hooks.h"

/* Compare-DLL hooks for the original callees of the round 7 group 6 rebuilds (hooks_r7_g6.h). */
W1C_CALLEE_HOOK(void, w1c_destroy_board_window_g6, (uint16_t window))
W1C_CALLEE_HOOK(void, w1c_open_stack_report_g6, (void))
W1C_CALLEE_HOOK(void, w1c_initialize_options_controls_g6, (void))
W1C_CALLEE_HOOK(void, w1c_draw_hero_report_g6, (void))
W1C_CALLEE_HOOK(void, w1c_draw_city_unit_details_g6, (void))
W1C_CALLEE_HOOK(void, w1c_draw_city_production_review_g6, (uint16_t city))
W1C_CALLEE_HOOK(void, w1c_draw_panel_helper_g6, (void))
W1C_CALLEE_HOOK(int16_t, w1c_draw_text_at_g6, (int16_t x, int16_t y, uint16_t text))
W1C_CALLEE_HOOK(void, w1c_measure_text_at_g6, (uint16_t text, int16_t *width, int16_t *height))
W1C_CALLEE_HOOK(uint16_t, w1c_key_waiting_g6, (void))
W1C_CALLEE_HOOK(uint16_t, w1c_read_key_g6, (void))
W1C_CALLEE_HOOK(int16_t, w1c_elapsed_milliseconds_g6, (void))
W1C_CALLEE_HOOK(uint16_t, w1c_poll_setup_key_g6, (uint16_t unused))
W1C_CALLEE_HOOK(void, w1c_initialize_font_descriptor_g6,
                (uint16_t descriptor, uint16_t picture, uint64_t *rectangle, uint16_t first, uint16_t count,
                 uint16_t cell_width, uint16_t widths, uint16_t cell_height, uint16_t flags, uint16_t mapping))
