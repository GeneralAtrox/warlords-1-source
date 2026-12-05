#ifndef WARLORDS1_HOOKS_R8B_H
#define WARLORDS1_HOOKS_R8B_H
#include <stdint.h>
#include "block_hooks.h"

/* Original callees of the round 8 batch b rebuilds (hooks_r8b.c defines them). */

/* 200c:0292 draws the vector review window's frames, buttons and details; 1888:0fe2 picks a hero name into the buffer
   at ds:a880. */
W1C_CALLEE(void, w1c_draw_vector_review_window_r8b, (void));
W1C_CALLEE(void, w1c_generate_hero_name_r8b, (void));
#endif
