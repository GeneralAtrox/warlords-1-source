#ifndef WARLORDS1_HOOKS_R7_G6_H
#define WARLORDS1_HOOKS_R7_G6_H
#include <stdint.h>

#include "block_hooks.h"

/* Original callees of the round 7 group 6 rebuilds (hooks_r7_g6.c defines them). A DGROUP address the
   original passes on is a plain word. */

/* 3552:016a: destroy a board window (its near address). */
W1C_CALLEE(void, w1c_destroy_board_window_g6, (uint16_t window));
/* The panel fillers the board dialog openers call once the window and its controls are ready. */
W1C_CALLEE(void, w1c_open_stack_report_g6, (void));            /* 2b32:09c2 */
W1C_CALLEE(void, w1c_initialize_options_controls_g6, (void));  /* 200c:2414 */
W1C_CALLEE(void, w1c_draw_hero_report_g6, (void));             /* 200c:1662 */
W1C_CALLEE(void, w1c_draw_city_unit_details_g6, (void));       /* 2f0e:07d2 */
W1C_CALLEE(void, w1c_draw_city_production_review_g6, (uint16_t city)); /* 2f0e:041e */
W1C_CALLEE(void, w1c_draw_panel_helper_g6, (void));            /* 2e03:01c2 */
/* 3587:0138 and 3587:02e0 with the text as a DGROUP address. */
W1C_CALLEE(int16_t, w1c_draw_text_at_g6, (int16_t x, int16_t y, uint16_t text));
W1C_CALLEE(void, w1c_measure_text_at_g6, (uint16_t text, int16_t *width, int16_t *height));

/* 39e5:23a2 and 39e5:23b6: the run-time's key-waiting test and key read (INT 21h, the service from the word at
   ds:8f0e); both return AX. 39e5:2ade: the elapsed milliseconds (low word) since the run-time's reference clock. */
W1C_CALLEE(uint16_t, w1c_key_waiting_g6, (void));
W1C_CALLEE(uint16_t, w1c_read_key_g6, (void));
W1C_CALLEE(int16_t, w1c_elapsed_milliseconds_g6, (void));
/* 16e8:089a: wait for a setup key (the key word, 0 when none). */
W1C_CALLEE(uint16_t, w1c_poll_setup_key_g6, (uint16_t unused));

/* 3587:000a: initialise a bitmap font descriptor (its address) from a picture (its address) and a rectangle, the
   first character and count, the cell width, the widths table (its address), the cell height, the flags and the
   colour mapping word. */
W1C_CALLEE(void, w1c_initialize_font_descriptor_g6,
           (uint16_t descriptor, uint16_t picture, uint64_t *rectangle, uint16_t first, uint16_t count,
            uint16_t cell_width, uint16_t widths, uint16_t cell_height, uint16_t flags, uint16_t mapping));

#endif
