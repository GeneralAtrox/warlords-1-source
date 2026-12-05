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
/* 1fac:018c cache an effect's sample, 1fac:01fe release it, 1fe3:002e install the effect timer handler, 1fe3:0008 set
   the timer divisor, 1fe3:0054 restore the timer handler. The effect players are the code the table at ds:3b94 holds
   (an offset and segment word each), called with the sample's far pointer and its length word. */
W1C_CALLEE(void, w1c_cache_effect_sample_g7, (int16_t effect));
W1C_CALLEE(void, w1c_release_effect_sample_g7, (int16_t effect));
W1C_CALLEE(void, w1c_install_effect_timer_g7, (void));
W1C_CALLEE(uint16_t, w1c_set_effect_divisor_g7, (uint16_t divisor));
W1C_CALLEE(void, w1c_restore_effect_timer_g7, (void));
W1C_CALLEE(void, w1c_effect_player0_g7, (uint16_t offset, uint16_t segment, uint16_t length));
W1C_CALLEE(void, w1c_effect_player1_g7, (uint16_t offset, uint16_t segment, uint16_t length));
/* 12ab:0048: dispatch a retail sound effect (the effect number). */
W1C_CALLEE(void, w1c_dispatch_sound_g7, (int16_t effect));
/* 200c:1280 cycle the vector dialog's selected city (0 next, 1 previous), 200c:0ed8 pick the city nearest a tile for the
   vector dialog (x, y), 1312:1b0e set a board button's state. */
W1C_CALLEE(void, w1c_cycle_vector_dialog_city_g7, (uint16_t direction));
W1C_CALLEE(void, w1c_pick_vector_dialog_city_g7, (uint16_t x, uint16_t y));
/* 200c:13f4 set a city's production order (-1 clears), 2f0e:11e4 draw a city's vector targets (city, flag), 16e8:1086
   whether a mouse is available, 1312:10c0 hide a board button, 200c:000c collect the vector review's routes, 200c:0516
   draw the review's details. */
W1C_CALLEE(void, w1c_set_production_order_g7, (uint16_t order));
W1C_CALLEE(void, w1c_draw_city_vector_targets_g7, (uint16_t city, uint16_t flag));
W1C_CALLEE(int16_t, w1c_board_mouse_available_g7, (void));
W1C_CALLEE(void, w1c_hide_board_button_g7, (uint16_t button));
W1C_CALLEE(void, w1c_collect_vector_review_routes_g7, (void));
W1C_CALLEE(uint16_t, w1c_draw_vector_review_details_g7, (void));
/* 1b90:0caa erase the strategic focus marker, 34ef:023a draw a beveled frame around a rectangle (light and dark
   inks), 1312:1d36 enable a board pointer area, 3587:01a4 draw a number field (x, y, value, width), 200c:0d7c draw a
   report army icon (side, army kind, x, y), 200c:2168 pick a report hero (x, y). */
W1C_CALLEE(void, w1c_erase_strategic_focus_marker_g7, (void));
W1C_CALLEE(void, w1c_draw_beveled_frame_g7, (uint64_t *rectangle, int16_t first, int16_t second));
W1C_CALLEE(void, w1c_enable_pointer_area_g7, (uint16_t area));
W1C_CALLEE(void, w1c_draw_number_field_g7, (int16_t x, int16_t y, uint16_t value, int16_t width));
W1C_CALLEE(void, w1c_draw_report_army_icon_g7, (uint16_t side, uint16_t kind, int16_t x, int16_t y));
W1C_CALLEE(void, w1c_pick_report_hero_g7, (uint16_t x, uint16_t y));
/* 39e5:24c2 sprintf (destination, format, then the formatted values as words). */
W1C_CALLEE(int16_t, w1c_sprintf_g7, (uint16_t destination, uint16_t format, ...));
/* 1b90:00b6 find a city's footprint (x, y, flag); 2e41:032c draw a strategic marker; 200c:0be4 draw the vector review
   map. */
W1C_CALLEE(uint16_t, w1c_find_city_footprint_g7, (uint16_t x, uint16_t y, uint16_t flag));
W1C_CALLEE(void, w1c_draw_strategic_marker_g7, (uint16_t footprint));
W1C_CALLEE(void, w1c_draw_vector_review_map_g7, (void));
/* 11a6:0388 load the retail combat pictures, 11a6:0452 release them, 34ef:0372 fill a picture rectangle with an ink. */
W1C_CALLEE(void, w1c_load_combat_pictures_g7, (void));
W1C_CALLEE(void, w1c_release_combat_pictures_g7, (void));
#endif
