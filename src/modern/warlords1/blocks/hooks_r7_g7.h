#ifndef WARLORDS1_HOOKS_R7_G7_H
#define WARLORDS1_HOOKS_R7_G7_H
#include <stdint.h>

#include "block_hooks.h"

/* Original callees of the round 7 group 7 rebuilds (hooks_r7_g7.c defines them). Addresses the original passes
   on are plain words; the callee reads their bytes from DGROUP. */

/* 3457:0100: collect the window events waiting (no arguments). */
W1C_CALLEE(void, w1c_collect_window_events_g7, (void));
/* 3587:0138: draw a string at x, y; the text is a DGROUP address. */
W1C_CALLEE(int16_t, w1c_draw_text_word_g7, (int16_t x, int16_t y, uint16_t text));
/* 200c:2520, 200c:271c, 200c:2796: the Observe, Enhance and Intense Combat toggles of the options window (-1 only
   refreshes the controls). */
W1C_CALLEE(void, w1c_toggle_side_observe_g7, (int16_t side));
W1C_CALLEE(void, w1c_toggle_side_enhancement_g7, (int16_t side));
W1C_CALLEE(void, w1c_toggle_intense_combat_g7, (int16_t action));
/* 200c:25ac: the Player column of the options window. */
W1C_CALLEE(void, w1c_toggle_side_player_control_g7, (int16_t side));
/* 39e5:0696 fopen (name and mode are DGROUP addresses; the stream's near address or 0), 39e5:2cca fstat (descriptor,
   the 30-byte status record), 3947:0036 allocate paragraphs (segment or 0), 39e5:0a3c _filbuf (the next byte or
   FFFFh), 39e5:22aa report the system error for a name (address or 0). */
W1C_CALLEE(uint16_t, w1c_fopen_word_g7, (uint16_t name, uint16_t mode));
W1C_CALLEE(int16_t, w1c_fstat_g7, (int16_t descriptor, uint8_t *unused_status));
W1C_CALLEE(uint16_t, w1c_allocate_paragraphs_g7, (uint16_t paragraphs));
W1C_CALLEE(uint16_t, w1c_filbuf_g7, (uint16_t stream));
W1C_CALLEE(void, w1c_report_error_g7, (uint16_t name));
#endif
