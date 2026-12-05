#include <stdint.h>

#include "hooks_r7_g8.h"

/* 277d:056a. One poll of the vectored unit arrival notice: refresh the input cursor (352b:003a), take the first window
   event of any kind (3457:000e into a local record) and turn it into a choice: a button event (kinds 2 and 4) is
   hit-tested against the notice's buttons (277d:0610), a key event (kind 7) decoded (277d:0684, original, from the
   key word of the record); other kinds give no choice. Choice 0 (show the next notice) stores 0 in the notice word
   (ds:434a), draws button 0 pressed (277d:06aa) and redraws the command panel (2d3c:00b8); choice 1 (suppress)
   stores 1 and draws button 1 pressed. Returns the choice, or -1 for none. */
uint16_t w1_poll_vector_arrival_notice(uint8_t *notice)
{
    uint8_t event[16] = {0};
    int16_t kind, choice;

    W1C_CALL(w1c_refresh_input_cursor_g3)();
    W1C_CALL(w1c_dequeue_window_event_g5)(0xffffu, 0xffffu, event);
    kind = (int16_t)w1b_word(event, 0, 0);
    if (kind == 0 || kind == 1 || kind == 3) {
        return 0xffffu;
    }
    if (kind == 2 || kind == 4) {
        choice = W1C_CALL(w1c_hit_test_vector_buttons_g8)();
    } else if (kind == 7) {
        choice = W1C_CALL(w1c_decode_vector_key_g8)(w1b_word(event, 0, 2));
    } else {
        return 0xffffu;
    }
    if (choice == 0) {
        w1b_put(notice, 0, 0, 0);
        W1C_CALL(w1c_draw_vector_button_g8)(0, 1, 0);
        W1C_CALL(w1c_redraw_command_panel_g3)();
        return 0;
    }
    if (choice == 1) {
        w1b_put(notice, 0, 0, 1);
        W1C_CALL(w1c_draw_vector_button_g8)(1, 1, 1);
        return 1;
    }
    return 0xffffu;
}
