#include <stdint.h>
#include "block_edition.h"

#include "block_words.h"
#include "hooks_r5g1.h"
#include "hooks_r6_g2.h"
#include "hooks_r6_g3.h"
#include "hooks_r6g1.h"
#include "hooks_r7_g5.h"

/* Board dialog openers and closers (segment 1312). `ctl` is the block from DGROUP 9e70 (the current button index
   at 9e70, the held one at 9e72, the control descriptor address at 9e74), `modal` the block from 0b94 (the modal
   flag at 0b94, the mode word at 0b9c, the saved index at 0b9a), `desc` the control descriptor block from 1a8a
   (word 0 the button table address), `buttons` the button table block that starts at address `base`. */

#define CTL(address) w1b_word(ctl, 0x9e70u, (uint16_t)(address))
#define CTL_PUT(address, value) w1b_put(ctl, 0x9e70u, (uint16_t)(address), (uint16_t)(value))
#define MODAL_PUT(address, value) w1b_put(modal, 0x0b94u, (uint16_t)(address), (uint16_t)(value))

/* The button record of table index `index` of the descriptor now at 9e74, as a pointer into `buttons`. */
static uint8_t *button_record(uint8_t *ctl, const uint8_t *desc, uint8_t *buttons, uint16_t base, uint16_t index)
{
    uint16_t record = (uint16_t)(index * 0x16u + w1b_word(desc, W1C_ADDR(0x1a8au, 0x1282u), CTL(0x9e74u)));

    return buttons + ((int32_t)record - (int32_t)base);
}

/* Finish a dialog that starts with the mouse unavailable: button 1 takes the pointer. */
static void focus_second_button(uint8_t *ctl, const uint8_t *desc, uint8_t *buttons, uint16_t base)
{
    if (W1C_CALL(w1c_mouse_available_g5)() == 0) {
        CTL_PUT(0x9e70u, 1);
        W1C_CALL(w1c_focus_pointer_on_board_button_g5)(button_record(ctl, desc, buttons, base, 1));
    }
}

/* 1312:2224. The city production notice (message address `message`): its control table (155c:015e) is made the
   current one, the notice is drawn (1888:07c2), the modal flag goes on and the mode off. */
void w1_open_city_production_notice(uint16_t message, uint8_t *ctl, uint8_t *modal, const uint8_t *desc,
                                    uint8_t *buttons)
{
    CTL_PUT(0x9e74u, W1C_CALL(w1c_notice_controls_g5)());
    W1C_CALL(w1c_draw_city_production_notice_g5)(message);
    MODAL_PUT(0x0b94u, 1);
    MODAL_PUT(0x0b9cu, 0);
    focus_second_button(ctl, desc, buttons, W1C_ADDR(0x12f4u, 0x107eu));
}

/* 1312:2322. The construction confirmation (kind and two values). */
void w1_open_construction_confirmation(uint16_t kind, uint16_t first, uint16_t second, uint8_t *ctl, uint8_t *modal,
                                       const uint8_t *desc, uint8_t *buttons)
{
    CTL_PUT(0x9e74u, W1C_CALL(w1c_construction_controls_g5)());
    W1C_CALL(w1c_draw_construction_confirmation_g5)(kind, first, second);
    MODAL_PUT(0x0b94u, 1);
    MODAL_PUT(0x0b9cu, 0);
    focus_second_button(ctl, desc, buttons, W1C_ADDR(0x104au, 0xdd4u));
}

/* 1312:236e. The paid hero offer (two values). */
void w1_open_paid_hero_offer(uint16_t first, uint16_t second, uint8_t *ctl, uint8_t *modal, const uint8_t *desc,
                             uint8_t *buttons)
{
    CTL_PUT(0x9e74u, W1C_CALL(w1c_hero_offer_controls_g5)());
    W1C_CALL(w1c_draw_paid_hero_offer_g5)(first, second);
    MODAL_PUT(0x0b94u, 1);
    MODAL_PUT(0x0b9cu, 0);
    focus_second_button(ctl, desc, buttons, 0x10ceu);
}

/* 1312:226a. The city production review (argument): its control table (155c:002a) is made current, the mode
   word 0b9c goes off, the command-panel action (ES:bc14, ES the word at ds:92ba) becomes 7 and the review flag
   at ds:2a04 on, then the review's controls are set up (1888:0f00). `action` is the word at ES:bc14. */
void w1_open_city_production_review(uint16_t argument, uint8_t *ctl, uint8_t *modal, const uint8_t *desc,
                                    uint8_t *buttons, uint8_t *action, uint8_t *flag)
{
    CTL_PUT(0x9e74u, W1C_CALL(w1c_review_controls_g5)());
    MODAL_PUT(0x0b9cu, 0);
    w1b_put(action, 0, 0, 7);
    w1b_put(flag, 0x2a04u, 0x2a04u, 1);
    W1C_CALL(w1c_initialize_city_review_controls_g5)(argument);
    focus_second_button(ctl, desc, buttons, W1C_ADDR(0x1886u, 0x1144u));
}

/* 1312:22bc. Back to the main board after a city review: the main control table (155c:000e) is current, the mode
   word is 1, button 2 is set to state 1 when it is not (1312:1b0e), the action and the review flag go to 0; with
   the mouse unavailable the saved button (0b9a) takes the pointer and the tactical view is redrawn. */
void w1_restore_main_board_after_city_review(uint8_t *ctl, uint8_t *modal, const uint8_t *desc, uint8_t *buttons,
                                             uint8_t *action, uint8_t *flag)
{
    CTL_PUT(0x9e74u, W1C_CALL(w1c_main_controls_g5)());
    MODAL_PUT(0x0b9cu, 1);
    if (W1C_CALL(w1c_get_board_button_state_g1)(2) != 1) {
        W1C_CALL(w1c_button_state_g2)(2, 1);
    }
    w1b_put(action, 0, 0, 0);
    w1b_put(flag, 0x2a04u, 0x2a04u, 0);
    if (W1C_CALL(w1c_mouse_available_g5)() == 0) {
        uint16_t index = w1b_word(modal, 0x0b94u, 0x0b9au);

        CTL_PUT(0x9e70u, index);
        W1C_CALL(w1c_focus_pointer_on_board_button_g5)(button_record(ctl, desc, buttons, W1C_ADDR(0x0da4u, 0xb36u), index));
        (void)W1C_CALL(w1c_redraw_tactical_view_g5)();
    }
}

/* 1312:23b8. Close the active dialog (1888:0fca), make the main control table current, set the mode word to 1 and
   the modal flag to 0; a nonzero `redraw` repaints the tactical view; with the mouse unavailable the saved button
   (0b9a) takes the pointer. */
void w1_dismiss_board_dialog(int16_t redraw, uint8_t *ctl, uint8_t *modal, const uint8_t *desc, uint8_t *buttons)
{
    W1C_CALL(w1c_close_active_dialog_g5)();
    CTL_PUT(0x9e74u, W1C_CALL(w1c_main_controls_g5)());
    MODAL_PUT(0x0b9cu, 1);
    MODAL_PUT(0x0b94u, 0);
    if (redraw != 0) {
        (void)W1C_CALL(w1c_redraw_tactical_view_g5)();
    }
    if (W1C_CALL(w1c_mouse_available_g5)() == 0) {
        uint16_t index = w1b_word(modal, 0x0b94u, 0x0b9au);

        CTL_PUT(0x9e70u, index);
        W1C_CALL(w1c_focus_pointer_on_board_button_g5)(button_record(ctl, desc, buttons, W1C_ADDR(0x0da4u, 0xb36u), index));
    }
}

/* 1312:2404. After a first board press, wait up to five clock ticks (BIOS tick count, read before and after) for a
   second one: until a press is seen (the buttons read nonzero then none), keep refreshing the cursor; then take
   the next window event and finish with success when it is of kind 1 or 3 (a button press), else wait again.
   The result word (ds:0b98) is 1 on success and 0 on time-out; the same value is returned. */
uint16_t w1_wait_for_second_board_press(uint8_t *result)
{
    uint8_t start[4] = {0, 0, 0, 0};
    uint8_t now[4] = {0, 0, 0, 0};
    uint8_t event[16] = {0};
    uint16_t buttons = W1C_CALL(w1c_mouse_buttons_g3)();

    (void)W1C_CALL(w1c_bios_ticks_g5)(0, start);
    now[0] = start[0];
    now[1] = start[1];
    now[2] = start[2];
    now[3] = start[3];
    for (;;) {
        do {
            int16_t difference = (int16_t)(w1b_word(now, 0, 0) - w1b_word(start, 0, 0));
            int16_t magnitude = (int16_t)((difference ^ (difference >> 15)) - (difference >> 15));

            if (magnitude > 5) {
                w1b_put(result, 0x0b98u, 0x0b98u, 0);
                return 0;
            }
            (void)W1C_CALL(w1c_bios_ticks_g5)(0, now);
            W1C_CALL(w1c_refresh_input_cursor_g3)();
            if (W1C_CALL(w1c_mouse_buttons_g3)() == 0) {
                buttons = 0;
            }
        } while (buttons != 0);
        W1C_CALL(w1c_dequeue_window_event_g5)(0xffff, 0xffff, event);
        if (w1b_word(event, 0, 0) == 1 || w1b_word(event, 0, 0) == 3) {
            break;
        }
    }
    w1b_put(result, 0x0b98u, 0x0b98u, 1);
    return 1;
}
