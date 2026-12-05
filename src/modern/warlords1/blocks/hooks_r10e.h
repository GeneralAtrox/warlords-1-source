#ifndef WARLORDS1_HOOKS_R10E_H
#define WARLORDS1_HOOKS_R10E_H
#include <stdint.h>
#include "block_hooks.h"
#include "hooks_group2.h"
#include "hooks_r5_g2.h"
#include "hooks_r5g1.h"
#include "hooks_r9h.h"

/* Original callees of the round 10 batch e rebuilds (hooks_r10e.c defines them). The checks pin the drawing
   callees to RETF or a stub returning a seeded word, so every call is logged with its arguments. */
W1C_CALLEE(void, w1c_world_resume_r10e, (void)); /* 11a6:0452 */
W1C_CALLEE(int16_t, w1c_pointer_over_square_r10e, (int16_t x, int16_t y)); /* 19d8:0372 */
W1C_CALLEE(void, w1c_read_pointer_r10e, (int16_t *x, int16_t *y)); /* 17f0:0632 */
W1C_CALLEE(uint16_t, w1c_pointer_shape_r10e, (void)); /* 17f0:065e */
W1C_CALLEE(void, w1c_wait_retrace_r10e, (void)); /* 366c:0006 */
W1C_CALLEE(void, w1c_select_plane_r10e, (uint16_t plane)); /* 366c:0014 */
W1C_CALLEE(void, w1c_plane_blit_r10e, (uint16_t source, uint16_t source_offset, uint16_t stride, uint16_t target,
                                       int16_t column, int16_t row, uint16_t columns, uint16_t rows,
                                       uint16_t mask, uint16_t mask_offset, uint16_t mask_stride)); /* 366c:0055 */
#endif
