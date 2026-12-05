#ifndef WARLORDS1_HOOKS_R6_G3_H
#define WARLORDS1_HOOKS_R6_G3_H
#include <stdint.h>

#include "block_hooks.h"

/* Original callees of the *_r6.c rebuilds of round 6 group 3 (hooks_r6_g3.c defines them). Words that stand for
   DGROUP addresses the original passes on are plain 16-bit values here; a pointer the C keeps into a block is
   mapped to the original's near offset by the checker. */

/* Computer turn, production notices, command panel, attack selection (274c, 2f0e, 2b32, 31e1, 2e03). */
W1C_CALLEE(void, w1c_advance_city_production_g3, (void));
W1C_CALLEE(void, w1c_open_city_production_notice_g3, (const uint8_t *text));
W1C_CALLEE(void, w1c_redraw_command_panel_g3, (void));
W1C_CALLEE(void, w1c_redraw_visible_tile_g3, (uint16_t x, uint16_t y));
W1C_CALLEE(void, w1c_draw_selected_army_marker_g3, (uint16_t x, uint16_t y));
W1C_CALLEE(void, w1c_draw_selected_group_marker_g3, (uint16_t x, uint16_t y));
W1C_CALLEE(void, w1c_attack_cursor_direction_g3, (void));
W1C_CALLEE(void, w1c_build_shifted_board_cursor_g3, (uint16_t source));
W1C_CALLEE(void, w1c_locate_magic_item_g3, (uint16_t item));
W1C_CALLEE(void, w1c_reveal_site_g3, (uint16_t item));
W1C_CALLEE(void, w1c_pick_up_listed_item_g3, (uint16_t item));
W1C_CALLEE(void, w1c_drop_listed_item_g3, (uint16_t item));

/* Picture storage (36c6, 3845, 352b). */
W1C_CALLEE(void, w1c_diagnostic_g3, (uint16_t message));
W1C_CALLEE(uint16_t, w1c_acquire_picture_descriptor_g3, (void));
W1C_CALLEE(void, w1c_release_picture_descriptor_g3, (uint16_t descriptor));
W1C_CALLEE(int16_t, w1c_allocate_picture_storage_g3, (uint16_t size));
W1C_CALLEE(int16_t, w1c_free_picture_storage_g3, (uint16_t start));
W1C_CALLEE(int16_t, w1c_dos_free_segment_g3, (uint16_t segment));
W1C_CALLEE(uint16_t, w1c_allocate_plane_words_g3, (uint16_t words));
W1C_CALLEE(int16_t, w1c_release_picture_planes_g3, (uint8_t *picture));
W1C_CALLEE(uint16_t, w1c_prepare_planar_picture_g3, (uint8_t *picture, int16_t stride, uint16_t height, uint16_t planes));


/* Drawing contexts, board windows, fonts (34b7, 3552, 3532, 3587, 352b). */
W1C_CALLEE(void, w1c_init_drawing_default_g3, (void));
W1C_CALLEE(void, w1c_window_nothing_g3, (void));
W1C_CALLEE(uint16_t, w1c_calloc_g3, (uint16_t count, uint16_t size));
W1C_CALLEE(uint16_t, w1c_strdup_g3, (const uint8_t *text));
W1C_CALLEE(uint16_t, w1c_get_current_context_g3, (void));
W1C_CALLEE(uint16_t, w1c_set_current_context_g3, (uint16_t context));
W1C_CALLEE(uint16_t, w1c_get_current_window_g3, (void));
W1C_CALLEE(uint16_t, w1c_set_current_window_g3, (uint16_t window));
W1C_CALLEE(void, w1c_pop_context_g3, (void));
W1C_CALLEE(void, w1c_pop_window_g3, (void));
W1C_CALLEE(uint16_t, w1c_allocate_planar_g3, (uint8_t *picture, int16_t width, uint16_t height));
W1C_CALLEE(void, w1c_style_phase_g3, (uint16_t window, uint16_t style, int16_t phase, uint16_t argument));
W1C_CALLEE(int16_t, w1c_release_context_g3, (uint16_t context));
W1C_CALLEE(uint16_t, w1c_initialize_context_g3, (uint16_t context, uint16_t picture, const uint8_t *rectangle, uint16_t flags));
W1C_CALLEE(void, w1c_format_text_g3, (uint8_t *output, const uint8_t *format, const uint8_t *args));
W1C_CALLEE(void, w1c_report_text_g3, (const uint8_t *text));
W1C_CALLEE(void, w1c_draw_bitmap_text_g3, (int16_t x, int16_t y, const uint8_t *text));
W1C_CALLEE(void, w1c_launch_storage_g3, (uint16_t start, uint16_t length));
W1C_CALLEE(void, w1c_draw_context_hspan_g3, (int16_t x, int16_t y, int16_t length));
W1C_CALLEE(void, w1c_draw_context_vspan_g3, (int16_t x, int16_t y, int16_t length));
W1C_CALLEE(void, w1c_push_context_g3, (uint16_t context));

W1C_CALLEE(void, w1c_style_rect_g3, (uint16_t window, uint16_t style, int16_t phase, uint8_t *rectangle));
W1C_CALLEE(uint16_t, w1c_style_ink_g3, (uint16_t window, uint16_t style, int16_t phase, uint16_t argument));
W1C_CALLEE(uint16_t, w1c_style_delegate_g3, (uint16_t window, uint16_t style, int16_t phase, const uint8_t *argument));
W1C_CALLEE(void, w1c_push_window_g3, (uint16_t window));

W1C_CALLEE(uint16_t, w1c_allocate_list_tail_g3, (uint16_t list, uint16_t size));
W1C_CALLEE(void, w1c_set_pointer_shape_g3, (uint16_t record));


/* Window events (3457). */
W1C_CALLEE(uint16_t, w1c_elapsed_ms_g3, (void));
W1C_CALLEE(void, w1c_pointer_position_g3, (uint8_t *position));
W1C_CALLEE(uint16_t, w1c_mouse_buttons_g3, (void));
W1C_CALLEE(uint16_t, w1c_bios_key_g3, (uint16_t operation));
W1C_CALLEE(uint16_t, w1c_key_ready_g3, (void));
W1C_CALLEE(uint16_t, w1c_key_read_g3, (void));
W1C_CALLEE(void, w1c_collect_events_g3, (void));
W1C_CALLEE(uint8_t, w1c_post_event_g3, (uint16_t kind, uint16_t low, uint16_t high));
W1C_CALLEE(uint16_t, w1c_build_event_g3, (uint8_t *event, uint16_t kind, uint16_t low, uint16_t high));
W1C_CALLEE(uint16_t, w1c_append_payload_g3, (uint16_t list, const uint8_t *payload, uint16_t size));
W1C_CALLEE(uint16_t, w1c_find_event_g3, (uint16_t selector, uint16_t filter, uint8_t *event, uint16_t consume));
W1C_CALLEE(void, w1c_remove_list_node_g3, (uint16_t list, uint16_t node));
W1C_CALLEE(void, w1c_refresh_input_cursor_g3, (void));


/* Board captions (2d3c, 2e03). Addresses (destination text, format, caption chains) are plain words. */
W1C_CALLEE(int16_t, w1c_sprintf0_g3, (uint16_t destination, uint16_t format));
W1C_CALLEE(int16_t, w1c_sprintf1_g3, (uint16_t destination, uint16_t format, uint16_t first));
W1C_CALLEE(int16_t, w1c_sprintf2_g3, (uint16_t destination, uint16_t format, uint16_t first, uint16_t second));
W1C_CALLEE(void, w1c_draw_linked_captions_g3, (uint16_t window, uint16_t captions, int16_t x, int16_t y));
W1C_CALLEE(void, w1c_draw_linked_label_fields_g3, (uint16_t window, uint16_t captions, int16_t x, int16_t y, uint16_t width));
W1C_CALLEE(void, w1c_set_report_ink_g3, (uint16_t window, int16_t ink));
W1C_CALLEE(uint16_t, w1c_active_faction_caption_g3, (void));
W1C_CALLEE(uint16_t, w1c_selected_army_status_g3, (int16_t clear));
W1C_CALLEE(uint16_t, w1c_board_focus_status_g3, (void));
W1C_CALLEE(uint16_t, w1c_faction_finance_status_g3, (void));
W1C_CALLEE(void, w1c_format_army_name_g3, (uint16_t index, int16_t first, int16_t second, uint16_t destination));

#endif
