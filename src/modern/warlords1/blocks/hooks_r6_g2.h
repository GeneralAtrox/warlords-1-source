#ifndef WARLORDS1_HOOKS_R6_G2_H
#define WARLORDS1_HOOKS_R6_G2_H
#include <stdint.h>
#include "block_hooks.h"

/* Original callees of the round 6 group 2 rebuilds (hooks_r6_g2.c defines them). A DGROUP address the
   original passes on is a pointer into a spec block where the callee reads its bytes, else a plain word. */

/* 3845:094e: release a picture's plane storage (descriptor); 1 on success, 0 when DOS refuses a free. */
W1C_CALLEE(uint16_t, w1c_release_picture_planes_g2, (uint8_t *picture));
/* 3845:02ce: (re)allocate a picture's planes for width in pixels, height and plane count; 1 or 0. */
W1C_CALLEE(uint16_t, w1c_allocate_planar_picture_with_plane_count_g2,
           (uint8_t *picture, uint16_t width, uint16_t height, uint16_t planes));
/* 16e8:022a: draw a setup message (x, y, text address, colour, flags); 16e8:082e: wait for a setup key;
   1260:033c: leave the game for DOS. */
W1C_CALLEE(void, w1c_setup_message_g2, (uint16_t x, uint16_t y, uint16_t text, uint16_t colour, uint16_t flags));
W1C_CALLEE(void, w1c_wait_for_setup_key_g2, (void));
W1C_CALLEE(void, w1c_exit_game_to_dos_g2, (void));
#endif
