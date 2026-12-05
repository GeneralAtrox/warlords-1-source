#include <stdint.h>

#include "block_hooks.h"

/* Compare-DLL hooks for the original callees of the round 10 batch d rebuilds (hooks_r10d.h). */
W1C_CALLEE_HOOK(int16_t, w1c_tool_state_r10d, (int16_t tool))
W1C_CALLEE_HOOK(void, w1c_draw_army_cell_r10d, (int16_t picture, int16_t terrain, int16_t type, int16_t count,
                                                int16_t column, int16_t row))
W1C_CALLEE_HOOK(int16_t, w1c_hatred_level_r10d, (int16_t first, int16_t second))
W1C_CALLEE_HOOK(int16_t, w1c_open_window_r10d, (int16_t zero, int16_t width, uint16_t title, int16_t style,
                                                int16_t one))
W1C_CALLEE_HOOK(void, w1c_prepare_report_r10d, (void))
W1C_CALLEE_HOOK(int16_t, w1c_turn_side_r10d, (int16_t *side))
W1C_CALLEE_HOOK(uint16_t, w1c_dos_open_r10d, (const uint8_t *path, uint16_t mode))
W1C_CALLEE_HOOK(uint16_t, w1c_dos_read_r10d, (uint16_t handle, uint8_t *buffer, uint16_t count))
W1C_CALLEE_HOOK(uint16_t, w1c_allocate_picture_r10d, (uint8_t *picture, int16_t width, uint16_t height))
W1C_CALLEE_HOOK(void, w1c_report_error_r10d, (uint16_t text))
W1C_CALLEE_HOOK(void, w1c_prepare_picture_r10d, (uint8_t *picture, uint16_t value))
W1C_CALLEE_HOOK(uint32_t, w1c_farcalloc_r10d, (uint32_t count, uint16_t size))
W1C_CALLEE_HOOK(void, w1c_decode_planes_r10d, (uint16_t a0, uint16_t a1, uint16_t a2, uint16_t a3, uint16_t a4,
                                               uint16_t a5, uint16_t a6, uint16_t a7, uint16_t a8, uint16_t a9,
                                               uint16_t a10, uint16_t a11, uint16_t a12, uint16_t a13, uint16_t a14,
                                               uint16_t a15, uint16_t a16))
W1C_CALLEE_HOOK(void, w1c_farfree_r10d, (uint32_t block))
W1C_CALLEE_HOOK(uint16_t, w1c_dos_close_r10d, (uint16_t handle))
