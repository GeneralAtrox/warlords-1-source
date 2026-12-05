#ifndef WARLORDS1_HOOKS_R10C_H
#define WARLORDS1_HOOKS_R10C_H
#include <stdint.h>
#include "block_hooks.h"
#include "hooks_r10a.h"

/* Original callees of the round 10 batch c rebuilds (hooks_r10c.c defines them). The checks pin the game's
   callees to RETF or small seeded stubs and run the run-time library's file and format calls as original
   code, so the calls and their arguments are compared. */
W1C_CALLEE(int16_t, w1c_get_cursor_r10c, (void)); /* 31e1:051a */
W1C_CALLEE(void, w1c_set_cursor_r10c, (int16_t shape, int16_t delay)); /* 31e1:04e0 */
W1C_CALLEE(void, w1c_flush_input_r10c, (void)); /* 16e8:0858 */
W1C_CALLEE(void, w1c_wait_event_r10c, (uint16_t low, uint16_t high, uint8_t *unused_event)); /* 3457:0040 */
W1C_CALLEE(int16_t, w1c_pick_side_r10c, (int16_t first, int16_t count, int16_t skip)); /* 1b90:0026 */
W1C_CALLEE(void, w1c_reset_hostility_r10c, (void)); /* 274c:0088 */
W1C_CALLEE(void, w1c_claim_cities_r10c, (int16_t side)); /* 2289:1075 */
W1C_CALLEE(void, w1c_turn_view_r10c, (void)); /* 1a12:0000 */
W1C_CALLEE(void, w1c_turn_hostility_r10c, (void)); /* 274c:0274 */
W1C_CALLEE(void, w1c_turn_groups_r10c, (void)); /* 1c8b:0004 */
W1C_CALLEE(void, w1c_redraw_board_r10c, (void)); /* 1a12:0214 */
W1C_CALLEE(int16_t, w1c_sprintf_r10c, (uint8_t *unused_buffer, uint16_t format, uint16_t name)); /* 39e5:24c2 */
W1C_CALLEE(void, w1c_notice_r10c, (uint8_t *unused_text)); /* 1312:2016 */
W1C_CALLEE(void, w1c_turn_reports_r10c, (void)); /* 2e41:0186 */
W1C_CALLEE(int16_t, w1c_turn_check_r10c, (void)); /* 2cad:0006 */
W1C_CALLEE(void, w1c_turn_done_r10c, (void)); /* 31e1:0042 */
W1C_CALLEE(uint16_t, w1c_fopen_r10c, (uint16_t name, uint16_t mode)); /* 39e5:0696 */
W1C_CALLEE(uint16_t, w1c_fread_r10c, (uint8_t *unused_buffer, uint16_t size, uint16_t count, uint16_t stream)); /* 39e5:06c2 */
W1C_CALLEE(uint16_t, w1c_fclose_r10c, (uint16_t stream)); /* 39e5:059a */
#endif
