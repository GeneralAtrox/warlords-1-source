#ifndef WARLORDS1_HOOKS_R7_G5_H
#define WARLORDS1_HOOKS_R7_G5_H
#include <stdint.h>
#include "block_hooks.h"

/* Original callees of the round 7 batch 5 rebuilds (hooks_r7_g5.c defines them). */

/* 16e8:089a: poll for a setup key until input, a clock limit or 20000 passes; the key (extended codes carry
   bit 8), 0 for none. */
W1C_CALLEE(uint16_t, w1c_poll_setup_key_g5, (void));
/* 3457:0040: wait in consuming mode for a window event matching the selector and filter into the record. */
W1C_CALLEE(void, w1c_wait_for_window_event_g5, (uint16_t selector, uint16_t filter, uint8_t *unused_event));
/* 34ef:023a: draw a beveled frame in a rectangle with two edge colours; 16e8:0cc2: draw an unsigned decimal field
   in character cells (column, row, value, width, two options). */
W1C_CALLEE(void, w1c_draw_beveled_frame_g5, (uint64_t *rectangle, uint16_t light, uint16_t dark));
W1C_CALLEE(void, w1c_draw_decimal_field_g5, (int16_t column, uint16_t row, uint16_t value, int16_t width,
                                              uint16_t option_a, uint16_t option_b));
/* Board dialog openers (segment 1312): 155c:015e, 155c:002a, 155c:0062, 155c:00ee and 155c:000e fill the shared
   control descriptor at ds:1a8a and return its address. */
W1C_CALLEE(uint16_t, w1c_notice_controls_g5, (void));
W1C_CALLEE(uint16_t, w1c_review_controls_g5, (void));
W1C_CALLEE(uint16_t, w1c_construction_controls_g5, (void));
W1C_CALLEE(uint16_t, w1c_hero_offer_controls_g5, (void));
W1C_CALLEE(uint16_t, w1c_main_controls_g5, (void));
/* 1888:07c2, 1888:0f00, 1888:0878, 1888:047e: draw the city production notice (message address), set up the city
   production review controls, draw the construction confirmation (kind and two values), draw the paid hero
   offer; 1888:0fca closes the active dialog; 1a12:0214 redraws the tactical view. */
W1C_CALLEE(void, w1c_draw_city_production_notice_g5, (uint16_t message));
W1C_CALLEE(void, w1c_initialize_city_review_controls_g5, (uint16_t argument));
W1C_CALLEE(void, w1c_draw_construction_confirmation_g5, (uint16_t kind, uint16_t first, uint16_t second));
W1C_CALLEE(void, w1c_draw_paid_hero_offer_g5, (uint16_t first, uint16_t second));
W1C_CALLEE(void, w1c_close_active_dialog_g5, (void));
W1C_CALLEE(uint16_t, w1c_redraw_tactical_view_g5, (void));
/* 16e8:1086: the mouse-available word; 1312:0ed8: put the pointer inside a board button record. */
W1C_CALLEE(uint16_t, w1c_mouse_available_g5, (void));
W1C_CALLEE(void, w1c_focus_pointer_on_board_button_g5, (uint8_t *button));
/* 39e5:2ef2: read the BIOS tick count into four bytes (mode 0); 3457:000e: poll and dequeue the first window event
   that matches (selector, filter) into a 16-byte record; the record and tick bytes are results, never inputs. */
W1C_CALLEE(uint16_t, w1c_bios_ticks_g5, (uint16_t mode, uint8_t *unused_ticks));
W1C_CALLEE(void, w1c_dequeue_window_event_g5, (uint16_t selector, uint16_t filter, uint8_t *unused_event));
/* Board pull-down menu (segment 1583), original callees by address: 0c32 the heading under the pointer (or the
   stored one in mode 2), 0ad0 the row of a heading under the pointer, 0b40 and 0ea4 move the row and heading
   highlights, 0526 switch to another heading, 0a54 put the covered background back (heading, restore strip),
   057c lay out and draw a heading's pull-down, 0902 save the background and draw its frame (1 or 0), 0cb2 and 0d04
   the first available row and the keyboard row of a heading, 0308 the keys of the open menu (key, menu bar), 012a
   run the pull-down (menu bar, mode), 0f6c the unused key hook. */
W1C_CALLEE(uint16_t, w1c_find_menu_heading_g5, (void));
W1C_CALLEE(uint16_t, w1c_find_menu_row_g5, (uint16_t heading));
W1C_CALLEE(void, w1c_update_menu_row_highlight_g5, (uint16_t heading, uint16_t row));
W1C_CALLEE(void, w1c_update_menu_heading_highlight_g5, (uint16_t bar, uint16_t heading));
W1C_CALLEE(void, w1c_switch_menu_heading_g5, (uint16_t heading));
W1C_CALLEE(void, w1c_restore_pull_down_background_g5, (uint16_t heading, uint16_t restore_strip));
W1C_CALLEE(void, w1c_draw_pull_down_g5, (uint16_t heading));
W1C_CALLEE(uint16_t, w1c_save_pull_down_background_g5, (uint16_t heading));
W1C_CALLEE(uint16_t, w1c_first_available_menu_row_g5, (uint16_t heading));
W1C_CALLEE(uint16_t, w1c_keyboard_menu_row_g5, (uint16_t heading));
W1C_CALLEE(void, w1c_open_menu_key_g5, (uint16_t key, uint16_t bar));
W1C_CALLEE(uint16_t, w1c_run_pull_down_g5, (uint16_t bar, uint16_t mode));
W1C_CALLEE(void, w1c_unused_menu_key_hook_g5, (uint16_t key));
/* 1583:04e2: follow the pointer in the open menu. */
W1C_CALLEE(void, w1c_find_menu_pointer_selection_g5, (void));
#endif
