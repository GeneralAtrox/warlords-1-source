#ifndef WARLORDS1_HOOKS_R5_G2_H
#define WARLORDS1_HOOKS_R5_G2_H
#include <stdint.h>

#include "block_hooks.h"

/* Original callees of the round 5 group 2 rebuilds (hooks_r5_g2.c defines them). Pointer-sized values that
   stand for DGROUP addresses the original passes on (a picture descriptor, a rectangle) are plain words here. */

/* 17f0:04c6 and 17f0:0486: hide the board pointer before drawing, restore it after (a nesting count at ds:24b0). */
W1C_CALLEE(void, w1c_hide_pointer_g2, (void));
W1C_CALLEE(void, w1c_restore_pointer_g2, (void));
/* Indirect far calls through DGROUP pointers: the plot-pixel callback (ds:cc84, picture x y ink) and the picture
   blit callback (ds:a6b0, source picture and rectangle, destination picture and position). */
W1C_CALLEE(uint16_t, w1c_plot_g2, (uint16_t picture, uint16_t x, uint16_t y, uint16_t ink));
W1C_CALLEE(void, w1c_blit_g2, (uint16_t source, uint16_t sx, uint16_t sy, uint16_t width, uint16_t height,
                               uint16_t destination, uint16_t dx, uint16_t dy));

/* 3845:0b56 and 3845:0e04: horizontal and vertical span on a picture (descriptor, x, y, length, ink). 3486:0108 and
   3486:013a: the same on the active context's picture, offset by its origin and ink (x, y, length). */
W1C_CALLEE(void, w1c_hspan_g2, (uint16_t picture, uint16_t x, uint16_t y, uint16_t length, uint16_t ink));
W1C_CALLEE(void, w1c_vspan_g2, (uint16_t picture, uint16_t x, uint16_t y, uint16_t length, uint16_t ink));
W1C_CALLEE(void, w1c_context_hspan_g2, (uint16_t x, uint16_t y, uint16_t length));
W1C_CALLEE(void, w1c_context_vspan_g2, (uint16_t x, uint16_t y, uint16_t length));
/* 3435:01e6: fill a context rectangle (four words, here passed as an 8-byte local). 3845:04ea: xor a rectangle. */
W1C_CALLEE(void, w1c_fill_context_rectangle_g2, (uint64_t *rectangle));
W1C_CALLEE(void, w1c_xor_rectangle_g2, (uint16_t picture, uint64_t *rectangle, uint16_t ink));
/* 1c65:00fa: fill the board rectangle from two corners (first argument unused). */
W1C_CALLEE(void, w1c_fill_board_bounds_g2, (uint16_t unused, int16_t x1, int16_t y1, int16_t x2, int16_t y2));

#endif
