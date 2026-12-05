#ifndef WARLORDS1_HOOKS_R10D_H
#define WARLORDS1_HOOKS_R10D_H
#include <stdint.h>
#include "block_hooks.h"
#include "hooks_r10a.h"
#include "hooks_r5g1.h"

/* Original callees of the round 10 batch d rebuilds (hooks_r10d.c defines them). The checks pin each to RETF
   or a small stub returning seeded words, so every call is logged with its arguments. */
W1C_CALLEE(int16_t, w1c_tool_state_r10d, (int16_t tool)); /* 1312:1ab4 */
W1C_CALLEE(void, w1c_draw_army_cell_r10d, (int16_t picture, int16_t terrain, int16_t type, int16_t count,
                                           int16_t column, int16_t row)); /* 1a12:07a0 */
W1C_CALLEE(int16_t, w1c_hatred_level_r10d, (int16_t first, int16_t second)); /* 1888:14da */
W1C_CALLEE(int16_t, w1c_open_window_r10d, (int16_t zero, int16_t width, uint16_t title, int16_t style,
                                           int16_t one)); /* 3552:000c */
W1C_CALLEE(void, w1c_prepare_report_r10d, (void)); /* 1312:104e */
W1C_CALLEE(int16_t, w1c_turn_side_r10d, (int16_t *side)); /* 24ef:032e */
W1C_CALLEE(uint16_t, w1c_dos_open_r10d, (const uint8_t *path, uint16_t mode)); /* 1304:000a */
W1C_CALLEE(uint16_t, w1c_dos_read_r10d, (uint16_t handle, uint8_t *buffer, uint16_t count)); /* 1304:0070 */
W1C_CALLEE(uint16_t, w1c_allocate_picture_r10d, (uint8_t *picture, int16_t width, uint16_t height)); /* 3845:029e */
W1C_CALLEE(void, w1c_report_error_r10d, (uint16_t text)); /* 39e5:09fa */
W1C_CALLEE(void, w1c_prepare_picture_r10d, (uint8_t *picture, uint16_t value)); /* 3845:0838 */
W1C_CALLEE(uint32_t, w1c_farcalloc_r10d, (uint32_t count, uint16_t size)); /* 39e5:25e0 */
W1C_CALLEE(void, w1c_decode_planes_r10d, (uint16_t a0, uint16_t a1, uint16_t a2, uint16_t a3, uint16_t a4,
                                          uint16_t a5, uint16_t a6, uint16_t a7, uint16_t a8, uint16_t a9,
                                          uint16_t a10, uint16_t a11, uint16_t a12, uint16_t a13, uint16_t a14,
                                          uint16_t a15, uint16_t a16)); /* 12df:0039 */
W1C_CALLEE(void, w1c_farfree_r10d, (uint32_t block)); /* 39e5:25d4 */
W1C_CALLEE(uint16_t, w1c_dos_close_r10d, (uint16_t handle)); /* 1304:003d */
#endif
