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
#endif
