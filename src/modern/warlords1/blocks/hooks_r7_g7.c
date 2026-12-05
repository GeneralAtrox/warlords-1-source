#include <stdint.h>

#include "hooks_r7_g7.h"

W1C_CALLEE_HOOK(void, w1c_collect_window_events_g7, (void))
W1C_CALLEE_HOOK(int16_t, w1c_draw_text_word_g7, (int16_t x, int16_t y, uint16_t text))
W1C_CALLEE_HOOK(void, w1c_toggle_side_observe_g7, (int16_t side))
W1C_CALLEE_HOOK(void, w1c_toggle_side_enhancement_g7, (int16_t side))
W1C_CALLEE_HOOK(void, w1c_toggle_intense_combat_g7, (int16_t action))
W1C_CALLEE_HOOK(void, w1c_toggle_side_player_control_g7, (int16_t side))
W1C_CALLEE_HOOK(uint16_t, w1c_fopen_word_g7, (uint16_t name, uint16_t mode))
W1C_CALLEE_HOOK(int16_t, w1c_fstat_g7, (int16_t descriptor, uint8_t *unused_status))
W1C_CALLEE_HOOK(uint16_t, w1c_allocate_paragraphs_g7, (uint16_t paragraphs))
W1C_CALLEE_HOOK(uint16_t, w1c_filbuf_g7, (uint16_t stream))
W1C_CALLEE_HOOK(void, w1c_report_error_g7, (uint16_t name))
