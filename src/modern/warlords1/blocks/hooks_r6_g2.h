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
/* 34ef:00ac: draw a picture rectangle (picture, 8-byte rectangle, x, y) through a mask picture and the mask's
   source position onto the active drawing context, aligned to 16 pixels. */
W1C_CALLEE(void, w1c_draw_masked_sprite_g2, (uint16_t picture, uint64_t *rectangle, int16_t x, int16_t y,
                                             uint16_t mask, uint16_t mask_x, uint16_t mask_y));
/* 3845:029e: (re)allocate a picture's planes for width in pixels and height at the display page's plane count;
   1 or 0. 39e5:09fa: the run-time's fatal error exit (message address). */
W1C_CALLEE(uint16_t, w1c_allocate_planar_picture_g2, (uint8_t *picture, uint16_t width, uint16_t height));
W1C_CALLEE(void, w1c_fatal_error_g2, (uint16_t message));
/* 2e41:0296: draw the strategic map's city markers. */
W1C_CALLEE(uint16_t, w1c_draw_strategic_cities_g2, (void));
/* 1312:19aa and 1312:1b0e: set a board button's variant, and its state (drawing it when that changes). */
W1C_CALLEE(void, w1c_button_variant_g2, (int16_t id, int16_t variant));
W1C_CALLEE(void, w1c_button_state_g2, (int16_t id, int16_t state));
/* 3552:000c: create a board window (0 allocates it) at a rectangle with a title string address and a style
   address; returns the window's near address (0 on failure). */
W1C_CALLEE(uint16_t, w1c_create_board_window_g2,
           (uint16_t window, uint8_t *rectangle, uint16_t title, uint16_t style, uint16_t flags));
#endif
