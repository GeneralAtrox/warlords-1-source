#include <stdint.h>

#include "block_hooks.h"

/* Compare-DLL hooks for the original callees of the round 10 batch c rebuilds (hooks_r10c.h). */
W1C_CALLEE_HOOK(int16_t, w1c_get_cursor_r10c, (void))
W1C_CALLEE_HOOK(void, w1c_set_cursor_r10c, (int16_t shape, int16_t delay))
W1C_CALLEE_HOOK(void, w1c_flush_input_r10c, (void))
W1C_CALLEE_HOOK(void, w1c_wait_event_r10c, (uint16_t low, uint16_t high, uint8_t *unused_event))
W1C_CALLEE_HOOK(int16_t, w1c_pick_side_r10c, (int16_t first, int16_t count, int16_t skip))
W1C_CALLEE_HOOK(void, w1c_reset_hostility_r10c, (void))
W1C_CALLEE_HOOK(void, w1c_claim_cities_r10c, (int16_t side))
W1C_CALLEE_HOOK(void, w1c_turn_view_r10c, (void))
W1C_CALLEE_HOOK(void, w1c_turn_hostility_r10c, (void))
W1C_CALLEE_HOOK(void, w1c_turn_groups_r10c, (void))
W1C_CALLEE_HOOK(void, w1c_redraw_board_r10c, (void))
W1C_CALLEE_HOOK(int16_t, w1c_sprintf_r10c, (uint8_t *unused_buffer, uint16_t format, uint16_t name))
W1C_CALLEE_HOOK(void, w1c_notice_r10c, (uint8_t *unused_text))
W1C_CALLEE_HOOK(void, w1c_turn_reports_r10c, (void))
W1C_CALLEE_HOOK(int16_t, w1c_turn_check_r10c, (void))
W1C_CALLEE_HOOK(void, w1c_turn_done_r10c, (void))
W1C_CALLEE_HOOK(uint16_t, w1c_fopen_r10c, (uint16_t name, uint16_t mode))
W1C_CALLEE_HOOK(uint16_t, w1c_fread_r10c, (uint8_t *unused_buffer, uint16_t size, uint16_t count, uint16_t stream))
W1C_CALLEE_HOOK(uint16_t, w1c_fclose_r10c, (uint16_t stream))
