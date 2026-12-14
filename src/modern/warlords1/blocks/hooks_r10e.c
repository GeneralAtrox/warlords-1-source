#include <stdint.h>

#include "block_hooks.h"

/* Compare-DLL hooks for the original callees of the round 10 batch e rebuilds (hooks_r10e.h). */
W1C_CALLEE_HOOK(void, w1c_world_resume_r10e, (void))
W1C_CALLEE_HOOK(int16_t, w1c_pointer_over_square_r10e, (int16_t x, int16_t y))
W1C_CALLEE_HOOK(void, w1c_read_pointer_r10e, (int16_t *x, int16_t *y))
W1C_CALLEE_HOOK(uint16_t, w1c_pointer_shape_r10e, (void))
W1C_CALLEE_HOOK(void, w1c_wait_retrace_r10e, (void))
W1C_CALLEE_HOOK(void, w1c_select_plane_r10e, (uint16_t plane))
W1C_CALLEE_HOOK(void, w1c_plane_blit_r10e, (uint16_t source, uint16_t source_offset, uint16_t stride,
                                            uint16_t target, int16_t column, int16_t row, uint16_t columns,
                                            uint16_t rows, uint16_t mask, uint16_t mask_offset,
                                            uint16_t mask_stride))
