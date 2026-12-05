#ifndef WARLORDS1_HOOKS_R7_G8_H
#define WARLORDS1_HOOKS_R7_G8_H
#include <stdint.h>

#include "block_hooks.h"
#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r5_g2.h"
#include "hooks_r5g1.h"
#include "hooks_r6g1.h"
#include "hooks_r6_g2.h"
#include "hooks_r6_g3.h"
#include "hooks_r7_g4.h"
#include "hooks_r7_g5.h"

/* Original callees of the round 7 batch 8 rebuilds (hooks_r7_g8.c defines them). A DGROUP address the original
   passes on is a plain word; a local in the caller's stack frame is a pointer the checker copies by its size. */

/* The ready-environment hooks (env_checked.c): sprintf 39e5:24c2 with one argument, ink 34ef:0000, board fill
   1c65:00fa and linked captions 1c65:0022. */
W1C_CALLEE(int16_t, w1c_sprintf1_g3, (uint16_t destination, uint16_t format, uint16_t first));
W1C_CALLEE(uint16_t, w1c_set_active_drawing_ink_env, (uint16_t ink));
W1C_CALLEE(void, w1c_fill_board_bounds_env, (uint16_t context, int16_t x1, int16_t y1, int16_t x2, int16_t y2));
W1C_CALLEE(void, w1c_draw_linked_board_captions_env, (uint16_t context, uint16_t captions, int16_t x, int16_t y));

/* 1312:2224 opens a city production notice (message address); 1a12:0bc0 shows the battle map effect at a tile. */
W1C_CALLEE(void, w1c_open_notice_g8, (uint16_t message));
W1C_CALLEE(void, w1c_show_battle_map_effect_g8, (uint16_t x, uint16_t y));
/* Faction setup menu (segment 26d5): 03d4 draws a row, 050c hit-tests the pointer, 05e2 decodes a key, 030c cycles a
   row's control. */
W1C_CALLEE(void, w1c_draw_setup_row_g8, (int16_t row));
W1C_CALLEE(int16_t, w1c_hit_test_setup_menu_g8, (void));
W1C_CALLEE(int16_t, w1c_decode_setup_shortcut_g8, (uint16_t key));
W1C_CALLEE(void, w1c_cycle_setup_control_g8, (int16_t row));
/* Vector arrival notice (segment 277d): 0610 hit-tests the buttons, 0684 decodes a key, 06aa draws a button. */
W1C_CALLEE(int16_t, w1c_hit_test_vector_buttons_g8, (void));
W1C_CALLEE(int16_t, w1c_decode_vector_key_g8, (uint16_t key));
W1C_CALLEE(void, w1c_draw_vector_button_g8, (int16_t button, int16_t phase, int16_t choice));
/* 2d3c:083a draws a status message; the text is a local of the caller (never compared: the drawing is). */
W1C_CALLEE(uint16_t, w1c_draw_status_message_g8, (uint8_t *unused_text));
/* 39e5:24c2 formatting a faction name into a local with a local 4-byte name argument (and the round number). */
W1C_CALLEE(int16_t, w1c_sprintf_name_g8,
           (uint8_t *unused_destination, uint16_t format, uint16_t first, uint8_t *unused_name));
W1C_CALLEE(int16_t, w1c_sprintf_name_round_g8,
           (uint8_t *unused_destination, uint16_t format, uint16_t first, uint8_t *unused_name, uint16_t round));
/* 1c65:0158 sets the board ink of a context; 2b32:0632 writes an army's description (record word, two bytes). */
W1C_CALLEE(void, w1c_set_board_ink_g8, (uint16_t context, uint16_t ink));
W1C_CALLEE(void, w1c_describe_army_g8, (uint16_t word, int16_t first, int16_t second, uint16_t destination));
/* Command panel parts (segment 2d3c) are w1c_active_faction_caption_g3 (0038), w1c_faction_finance_status_g3 (01b8),
   w1c_board_focus_status_g3 (028e) and w1c_selected_army_status_g3 (0348). */
/* Focused tile (segment 3232): 2f0e:0002 handles the tile, 1b90:00b6 finds the city record at a tile, 1312:226a opens
   the city production review, 2b32:036a runs a tile command, 2d3c:088e inspects the tile. */
W1C_CALLEE(void, w1c_handle_tile_g8, (uint16_t x, uint16_t y));
W1C_CALLEE(uint16_t, w1c_city_at_tile_g8, (uint16_t x, uint16_t y));
W1C_CALLEE(void, w1c_open_review_g8, (uint16_t city));
W1C_CALLEE(void, w1c_tile_command_g8, (uint16_t argument));
W1C_CALLEE(void, w1c_inspect_tile_g8, (uint16_t x, uint16_t y));
/* City production review (segment 2f0e): 16c7:0150 and 16c7:01ec bracket the drawing, 2e41:032c shows a city (and
   its route) on the strategic map (city record, flag), 2f0e:1196 draws a unit's icon (picture, side, unit, x, y). */
W1C_CALLEE(void, w1c_prepare_review_g8, (uint16_t first, uint16_t second));
W1C_CALLEE(void, w1c_draw_strategic_map_g8, (uint16_t city, uint16_t flag));
W1C_CALLEE(void, w1c_finish_review_g8, (void));
W1C_CALLEE(void, w1c_draw_unit_icon_g8, (uint16_t picture, uint16_t side, uint16_t unit, uint16_t x, uint16_t y));
/* Faction setup menu opener (26d5:0008): 3845:0838 prepares a picture, 1260:03d0 flushes the screen, 1698:0002 runs
   the cursor word, 26d5:0690 starts the new game set-up, 12ab:0048 plays a sound effect, 2d3c:083a draws a status
   message (a string address). */
W1C_CALLEE(uint16_t, w1c_dispatch_setup_input_g8, (void));
W1C_CALLEE(void, w1c_prepare_picture_g8, (uint16_t picture, uint16_t value));
W1C_CALLEE(void, w1c_flush_screen_g8, (uint16_t value));
W1C_CALLEE(void, w1c_run_cursor_g8, (uint16_t address));
W1C_CALLEE(void, w1c_start_game_g8, (void));
W1C_CALLEE(void, w1c_sound_effect_g8, (int16_t effect));
W1C_CALLEE(uint16_t, w1c_draw_status_word_g8, (uint16_t text));
#endif
