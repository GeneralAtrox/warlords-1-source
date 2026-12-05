#include <stdint.h>

#include "block_hooks.h"

/* Compare-DLL hooks for the original callees of the round 7 batch 5 rebuilds (hooks_r7_g5.h). */
W1C_CALLEE_HOOK(uint16_t, w1c_poll_setup_key_g5, (void))
W1C_CALLEE_HOOK(void, w1c_wait_for_window_event_g5, (uint16_t selector, uint16_t filter, uint8_t *unused_event))
W1C_CALLEE_HOOK(void, w1c_draw_beveled_frame_g5, (uint64_t *rectangle, uint16_t light, uint16_t dark))
W1C_CALLEE_HOOK(void, w1c_draw_decimal_field_g5, (int16_t column, uint16_t row, uint16_t value, int16_t width,
                                                   uint16_t option_a, uint16_t option_b))
W1C_CALLEE_HOOK(uint16_t, w1c_notice_controls_g5, (void))
W1C_CALLEE_HOOK(uint16_t, w1c_review_controls_g5, (void))
W1C_CALLEE_HOOK(uint16_t, w1c_construction_controls_g5, (void))
W1C_CALLEE_HOOK(uint16_t, w1c_hero_offer_controls_g5, (void))
W1C_CALLEE_HOOK(uint16_t, w1c_main_controls_g5, (void))
W1C_CALLEE_HOOK(void, w1c_draw_city_production_notice_g5, (uint16_t message))
W1C_CALLEE_HOOK(void, w1c_initialize_city_review_controls_g5, (uint16_t argument))
W1C_CALLEE_HOOK(void, w1c_draw_construction_confirmation_g5, (uint16_t kind, uint16_t first, uint16_t second))
W1C_CALLEE_HOOK(void, w1c_draw_paid_hero_offer_g5, (uint16_t first, uint16_t second))
W1C_CALLEE_HOOK(void, w1c_close_active_dialog_g5, (void))
W1C_CALLEE_HOOK(uint16_t, w1c_redraw_tactical_view_g5, (void))
W1C_CALLEE_HOOK(uint16_t, w1c_mouse_available_g5, (void))
W1C_CALLEE_HOOK(void, w1c_focus_pointer_on_board_button_g5, (uint8_t *button))
W1C_CALLEE_HOOK(uint16_t, w1c_bios_ticks_g5, (uint16_t mode, uint8_t *unused_ticks))
W1C_CALLEE_HOOK(void, w1c_dequeue_window_event_g5, (uint16_t selector, uint16_t filter, uint8_t *unused_event))
