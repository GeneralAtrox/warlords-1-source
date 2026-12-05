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
/* 34ef:0070 copy a picture rectangle to the context picture (the rectangle is an 8-byte local); 3587:00a2 draw one
   glyph (x, y, code), returning the next x. */
W1C_CALLEE(void, w1c_copy_picture_to_window_g2, (uint16_t picture, uint64_t *rectangle, int16_t x, int16_t y));
W1C_CALLEE(int16_t, w1c_draw_glyph_g2, (int16_t x, int16_t y, int16_t code));
/* 3587:0362 background span (x, y, width), returning x plus width; 3587:0138 draw a string, returning the final x;
   3587:020e draw a label field (x, y, text address, field width); 39e5:216c itoa(value, buffer, radix);
   34b7:0370 set the context font; 2d3c:0000 clear the caption strip; 34ef:0372 fill a picture rectangle. */
W1C_CALLEE(int16_t, w1c_fill_text_background_g2, (int16_t x, int16_t y, int16_t width));
W1C_CALLEE(int16_t, w1c_draw_text_g2, (int16_t x, int16_t y, uint8_t *text));
W1C_CALLEE(int16_t, w1c_draw_label_field_g2, (int16_t x, int16_t y, uint16_t text, int16_t width));
W1C_CALLEE(uint16_t, w1c_itoa_g2, (int16_t value, uint8_t *buffer, int16_t radix));
W1C_CALLEE(void, w1c_set_font_g2, (uint16_t font));
W1C_CALLEE(int16_t, w1c_clear_caption_strip_g2, (void));
W1C_CALLEE(void, w1c_fill_picture_rectangle_g2, (uint16_t picture, uint64_t *rectangle, uint16_t ink));
/* 19d8:001a, 19d8:0056, 19d8:0038: record, advance and erase the board selection marker; 1a12:0536 and 1a12:08da:
   draw the armies and the ground items of a tile; 17f0:01d8: refresh the board pointer position. */
W1C_CALLEE(void, w1c_record_marker_g2, (uint16_t x, uint16_t y, int16_t type, uint16_t ink));
W1C_CALLEE(void, w1c_settle_marker_g2, (void));
W1C_CALLEE(void, w1c_erase_marker_g2, (void));
W1C_CALLEE(uint16_t, w1c_draw_visible_armies_g2, (int16_t x, int16_t y));
W1C_CALLEE(uint16_t, w1c_draw_ground_items_g2, (int16_t x, int16_t y));
W1C_CALLEE(void, w1c_update_pointer_g2, (void));
/* 39e5:27d4 the run-time clock reading (4 bytes written, the low word returned); 39e5:2c80 srand. */
W1C_CALLEE(uint16_t, w1c_runtime_time_g2, (uint8_t *value));
W1C_CALLEE(void, w1c_srand_g2, (uint16_t seed));

#endif
