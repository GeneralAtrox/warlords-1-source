#ifndef WARLORDS1_HOOKS_R10A_H
#define WARLORDS1_HOOKS_R10A_H
#include <stdint.h>
#include "block_hooks.h"

/* Original callees of the round 10 batch a rebuilds (hooks_r10a.c defines them). The checks pin them to RETF
   or small seeded stubs, so only their calls and arguments are compared. */
W1C_CALLEE(void, w1c_clear_marker_r10a, (void)); /* 1b90:0970 */
W1C_CALLEE(void, w1c_erase_marker_r10a, (void)); /* 19d8:0038 */
W1C_CALLEE(uint32_t, w1c_find_next_group_r10a, (void)); /* 1c8b:013e */
W1C_CALLEE(void, w1c_select_group_r10a, (uint16_t offset, uint16_t segment)); /* 1c8b:02c0 */
W1C_CALLEE(void, w1c_tone_r10a, (void)); /* 1224:0004 */
W1C_CALLEE(void, w1c_redraw_panel_r10a, (void)); /* 2d3c:00b8 */
W1C_CALLEE(void, w1c_quit_step_r10a, (void)); /* 1c8b:043a */
W1C_CALLEE(int16_t, w1c_next_group_r10a, (void)); /* 1c8b:0076 */
W1C_CALLEE(void, w1c_collect_routes_r10a, (void)); /* 200c:000c */
W1C_CALLEE(void, w1c_draw_review_r10a, (void)); /* 200c:0516 */
W1C_CALLEE(void, w1c_hide_pointer_r10a, (void)); /* 17f0:04c6 */
W1C_CALLEE(void, w1c_draw_report_hero_r10a, (void)); /* 200c:1a7a */
W1C_CALLEE(void, w1c_button_state_r10a, (int16_t id, int16_t state)); /* 1312:1b0e */
W1C_CALLEE(void, w1c_restore_pointer_r10a, (void)); /* 17f0:0486 */
W1C_CALLEE(void, w1c_measure_text_r10a, (uint16_t text, int16_t *unused_width, int16_t *unused_height)); /* 3587:02e0 */
W1C_CALLEE(void, w1c_set_font_r10a, (uint16_t font)); /* 34b7:0370 */
W1C_CALLEE(void, w1c_clear_caption_r10a, (void)); /* 2d3c:0000 */
W1C_CALLEE(void, w1c_draw_text_r10a, (int16_t x, int16_t y, uint16_t text)); /* 3587:0138 */
W1C_CALLEE(void, w1c_wait_message_r10a, (int16_t wait)); /* 1c65:01bf */
W1C_CALLEE(void, w1c_war_notice_r10a, (uint16_t text)); /* 1312:2016 */
W1C_CALLEE(void, w1c_open_item_dialog_r10a, (int16_t kind, int16_t first, int16_t second, uint16_t offset, uint16_t segment)); /* 2e03:0000 */
W1C_CALLEE(void, w1c_status_word_r10a, (uint16_t text)); /* 2d3c:083a */
W1C_CALLEE(void, w1c_open_dialog_r10a, (int16_t dialog)); /* 1312:20d8 */
W1C_CALLEE(void, w1c_setup_step_r10a, (int16_t value)); /* 277d:0286 */
W1C_CALLEE(int16_t, w1c_city_reports_r10a, (void)); /* 2f0e:095c */
W1C_CALLEE(void, w1c_prepare_review_r10a, (uint16_t first, uint16_t second)); /* 16c7:0150 */
W1C_CALLEE(int16_t, w1c_build_city_report_r10a, (int16_t city, uint8_t *unused_text)); /* 2f0e:0ad8 */
W1C_CALLEE(void, w1c_show_city_report_r10a, (uint8_t *unused_text, int16_t city)); /* 2f0e:0f0c */
W1C_CALLEE(int16_t, w1c_draw_glyph_r10a, (int16_t x, int16_t y, int16_t code)); /* 3587:00a2 */
W1C_CALLEE(int16_t, w1c_glyph_width_r10a, (int16_t code)); /* 3587:0280 */
W1C_CALLEE(int16_t, w1c_pad_field_r10a, (int16_t x, int16_t y, int16_t width)); /* 3587:0362 */
#endif
