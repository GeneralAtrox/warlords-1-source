#ifndef WARLORDS1_HOOKS_R7_G9_H
#define WARLORDS1_HOOKS_R7_G9_H
#include <stdint.h>
#include "block_hooks.h"

/* Original callees of the round 7 batch 9 rebuilds (hooks_r7_g9.c defines them). */

/* 39e5:2ade: the elapsed time as a long (DX:AX) from the run-time's long divide; the event record keeps both words. */
W1C_CALLEE(uint32_t, w1c_elapsed_long_g9, (void));
#endif
