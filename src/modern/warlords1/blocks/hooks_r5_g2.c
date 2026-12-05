#include <stdint.h>

#include "block_hooks.h"

/* Compare-DLL hooks for the original callees of the round 5 group 2 rebuilds (hooks_r5_g2.h). */
W1C_CALLEE_HOOK(void, w1c_hide_pointer_g2, (void))
W1C_CALLEE_HOOK(void, w1c_restore_pointer_g2, (void))
W1C_CALLEE_HOOK(uint16_t, w1c_plot_g2, (uint16_t picture, uint16_t x, uint16_t y, uint16_t ink))
W1C_CALLEE_HOOK(void, w1c_blit_g2, (uint16_t source, uint16_t sx, uint16_t sy, uint16_t width, uint16_t height,
                                    uint16_t destination, uint16_t dx, uint16_t dy))
W1C_CALLEE_HOOK(void, w1c_hspan_g2, (uint16_t picture, uint16_t x, uint16_t y, uint16_t length, uint16_t ink))
W1C_CALLEE_HOOK(void, w1c_vspan_g2, (uint16_t picture, uint16_t x, uint16_t y, uint16_t length, uint16_t ink))
W1C_CALLEE_HOOK(void, w1c_context_hspan_g2, (uint16_t x, uint16_t y, uint16_t length))
W1C_CALLEE_HOOK(void, w1c_context_vspan_g2, (uint16_t x, uint16_t y, uint16_t length))
W1C_CALLEE_HOOK(void, w1c_fill_context_rectangle_g2, (uint64_t *rectangle))
W1C_CALLEE_HOOK(void, w1c_xor_rectangle_g2, (uint16_t picture, uint64_t *rectangle, uint16_t ink))
W1C_CALLEE_HOOK(void, w1c_fill_board_bounds_g2, (uint16_t unused, int16_t x1, int16_t y1, int16_t x2, int16_t y2))
W1C_CALLEE_HOOK(void, w1c_copy_picture_to_window_g2, (uint16_t picture, uint64_t *rectangle, int16_t x, int16_t y))
W1C_CALLEE_HOOK(int16_t, w1c_draw_glyph_g2, (int16_t x, int16_t y, int16_t code))
W1C_CALLEE_HOOK(int16_t, w1c_fill_text_background_g2, (int16_t x, int16_t y, int16_t width))
W1C_CALLEE_HOOK(int16_t, w1c_draw_text_g2, (int16_t x, int16_t y, uint8_t *text))
W1C_CALLEE_HOOK(int16_t, w1c_draw_label_field_g2, (int16_t x, int16_t y, uint16_t text, int16_t width))
W1C_CALLEE_HOOK(uint16_t, w1c_itoa_g2, (int16_t value, uint8_t *buffer, int16_t radix))
W1C_CALLEE_HOOK(void, w1c_set_font_g2, (uint16_t font))
W1C_CALLEE_HOOK(int16_t, w1c_clear_caption_strip_g2, (void))
W1C_CALLEE_HOOK(void, w1c_record_marker_g2, (uint16_t x, uint16_t y, int16_t type, uint16_t ink))
W1C_CALLEE_HOOK(void, w1c_settle_marker_g2, (void))
W1C_CALLEE_HOOK(void, w1c_erase_marker_g2, (void))
W1C_CALLEE_HOOK(uint16_t, w1c_draw_visible_armies_g2, (int16_t x, int16_t y))
W1C_CALLEE_HOOK(uint16_t, w1c_draw_ground_items_g2, (int16_t x, int16_t y))
W1C_CALLEE_HOOK(void, w1c_update_pointer_g2, (void))
W1C_CALLEE_HOOK(uint16_t, w1c_runtime_time_g2, (uint8_t *value))
W1C_CALLEE_HOOK(void, w1c_srand_g2, (uint16_t seed))
W1C_CALLEE_HOOK(void, w1c_fill_picture_rectangle_g2, (uint16_t picture, uint64_t *rectangle, uint16_t ink))
