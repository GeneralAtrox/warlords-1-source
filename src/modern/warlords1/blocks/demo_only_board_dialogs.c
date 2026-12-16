#include <stdint.h>

#include "block_hooks.h"
#include "block_words.h"
#include "hooks_r5g1.h"
#include "hooks_r6_g3.h"
#include "hooks_r7_g4.h"
#include "hooks_r7_g5.h"
#include "hooks_r7_g7.h"

/* Warlords I Demo 1.02 board dialog openers (segment 1000). `ctl` is the block from DGROUP 932c (the focused
   button index at 932c, the current control descriptor address at 9330), `modal` the block from 0960 (the modal
   flag at 0960, the mode word at 0968), `desc` the block from 1282 where every Demo control-table getter
   (1000:454c..46f0) builds the descriptor it returns (word 0 the button table address). */

W1C_CALLEE(void, w1c_focus_board_button_word_r9f, (uint16_t button));
W1C_CALLEE_HOOK(void, w1c_dequeue_window_event_d3b, (uint16_t selector, uint16_t filter, uint8_t *event))
W1C_CALLEE_HOOK(void, w1c_dismiss_board_dialog_d3b, (int16_t redraw))

#define GET(off) W1C_CALLEE_HOOK(uint16_t, w1c_controls_1000_##off##_d3b, (void))
#define RUN(off) W1C_CALLEE_HOOK(void, w1c_run_dialog_1000_##off##_d3b, (void))
GET(4584) GET(45a0) GET(454c) GET(4610) GET(4648) GET(46f0) GET(45bc)
GET(45d8) GET(462c) GET(4680) GET(469c) GET(46b8) GET(4664) GET(45f4)
RUN(7942) RUN(79d0) RUN(77d0) RUN(7a72) RUN(7d44) RUN(86a6) RUN(7aec)
RUN(7cb6) RUN(8146) RUN(8350) RUN(8482) RUN(8574)
#undef GET
#undef RUN

#define CTL(address) w1b_word(ctl, 0x932cu, (uint16_t)(address))
#define CTL_PUT(address, value) w1b_put(ctl, 0x932cu, (uint16_t)(address), (uint16_t)(value))
#define MODAL_PUT(address, value) w1b_put(modal, 0x0960u, (uint16_t)(address), (uint16_t)(value))

typedef uint16_t (*GetFn)(void);
typedef void (*RunFn)(void);

/* The common end of a dialog opener: the modal flag on, the mode off and, with the mouse unavailable, button 1
   of the current descriptor focused and given the pointer (1000:3286). */
static void finish_board_dialog(uint8_t *ctl, uint8_t *modal, const uint8_t *desc)
{
    MODAL_PUT(0x0960u, 1);
    MODAL_PUT(0x0968u, 0);
    if (W1C_CALL(w1c_board_mouse_available_g7)() == 0) {
        CTL_PUT(0x932cu, 1);
        W1C_CALL(w1c_focus_board_button_word_r9f)((uint16_t)(0x16u + w1b_word(desc, 0x1282u, CTL(0x9330u))));
    }
}

/* 1000:428a (70 bytes). The city production notice (message address `message`): its control table (1000:4664)
   becomes current, the notice is drawn (1000:7eaa) and the dialog is finished. */
void w1_demo_open_city_production_notice(uint16_t message, uint8_t *ctl, uint8_t *modal, const uint8_t *desc)
{
    CTL_PUT(0x9330u, W1C_CALL(w1c_controls_1000_4664_d3b)());
    W1C_CALL(w1c_draw_city_production_notice_g5)(message);
    finish_board_dialog(ctl, modal, desc);
}

/* 1000:43d4 (73 bytes). The paid hero offer (two values): control table 1000:45f4, drawn by 1000:7b66. */
void w1_demo_open_paid_hero_offer(uint16_t first, uint16_t second, uint8_t *ctl, uint8_t *modal, const uint8_t *desc)
{
    CTL_PUT(0x9330u, W1C_CALL(w1c_controls_1000_45f4_d3b)());
    W1C_CALL(w1c_draw_paid_hero_offer_g5)(first, second);
    finish_board_dialog(ctl, modal, desc);
}

/* 1000:413e (297 bytes). Opens board dialog `dialog` (1..15 through the jump table at 1000:4236; 6, 9 and 13
   are empty): its control-table getter's descriptor goes to 9330 and its runner draws it. Dialog 11 (Hatreds)
   then dismisses itself (1000:441e), posts the war notice at 09b2, redraws the tactical view and the command
   panel and returns; every other value finishes the dialog. */
void w1_demo_dispatch_board_dialog(int16_t dialog, uint8_t *ctl, uint8_t *modal, const uint8_t *desc)
{
    GetFn gets[15] = {
        &W1C_CALL(w1c_controls_1000_4584_d3b), &W1C_CALL(w1c_controls_1000_45a0_d3b),
        &W1C_CALL(w1c_controls_1000_454c_d3b), &W1C_CALL(w1c_controls_1000_4610_d3b),
        &W1C_CALL(w1c_controls_1000_4648_d3b), 0,
        &W1C_CALL(w1c_controls_1000_46f0_d3b), &W1C_CALL(w1c_controls_1000_45bc_d3b), 0,
        &W1C_CALL(w1c_controls_1000_45d8_d3b), &W1C_CALL(w1c_controls_1000_462c_d3b),
        &W1C_CALL(w1c_controls_1000_4680_d3b), 0,
        &W1C_CALL(w1c_controls_1000_469c_d3b), &W1C_CALL(w1c_controls_1000_46b8_d3b)};
    RunFn runs[15] = {
        &W1C_CALL(w1c_run_dialog_1000_7942_d3b), &W1C_CALL(w1c_run_dialog_1000_79d0_d3b),
        &W1C_CALL(w1c_run_dialog_1000_77d0_d3b), &W1C_CALL(w1c_run_dialog_1000_7a72_d3b),
        &W1C_CALL(w1c_run_dialog_1000_7d44_d3b), 0,
        &W1C_CALL(w1c_run_dialog_1000_86a6_d3b), &W1C_CALL(w1c_run_dialog_1000_7aec_d3b), 0,
        &W1C_CALL(w1c_run_dialog_1000_7cb6_d3b), &W1C_CALL(w1c_run_dialog_1000_8146_d3b),
        &W1C_CALL(w1c_run_dialog_1000_8350_d3b), 0,
        &W1C_CALL(w1c_run_dialog_1000_8482_d3b), &W1C_CALL(w1c_run_dialog_1000_8574_d3b)};
    uint16_t index = (uint16_t)(dialog - 1);

    if (index <= 14u && gets[index] != 0) {
        CTL_PUT(0x9330u, gets[index]());
        runs[index]();
        if (dialog == 11) {
            W1C_CALL(w1c_dismiss_board_dialog_d3b)(0);
            W1C_CALL(w1c_draw_war_notice_g4)(0x09b2u);
            (void)W1C_CALL(w1c_redraw_tactical_view_g5)();
            W1C_CALL(w1c_redraw_command_panel_g3)();
        }
    }
    if (dialog != 11) {
        finish_board_dialog(ctl, modal, desc);
    }
}

/* 1000:446a (168 bytes). After a first board press, waits up to three BIOS ticks (2fac:7f2e, low words compared)
   for a second one: while the first press is still held (1000:72b0 nonzero, then none) the input cursor is
   refreshed (1fb6:e790); then the next window event is taken (1fb6:da24) and a press (kind 1 or 3) succeeds,
   anything else waits again. The result word (0964, `result`) is 1 on success and 0 after four ticks; the same
   value is returned. Retail 2.10 waits five ticks. */
uint16_t w1_demo_wait_for_second_board_press(uint8_t *result)
{
    uint8_t start[4] = {0, 0, 0, 0};
    uint8_t now[4];
    uint8_t event[16] = {0};
    uint16_t buttons = W1C_CALL(w1c_mouse_buttons_g3)();

    (void)W1C_CALL(w1c_bios_ticks_g5)(0, start);
    for (int i = 0; i < 4; ++i) {
        now[i] = start[i];
    }
    for (;;) {
        do {
            int16_t difference = (int16_t)(w1b_word(now, 0, 0) - w1b_word(start, 0, 0));
            int16_t sign = difference < 0 ? -1 : 0;
            int16_t magnitude = (int16_t)((uint16_t)(difference ^ sign) - (uint16_t)sign);

            if (magnitude >= 4) {
                w1b_put(result, 0x0964u, 0x0964u, 0);
                return 0;
            }
            (void)W1C_CALL(w1c_bios_ticks_g5)(0, now);
            W1C_CALL(w1c_refresh_input_cursor_g3)();
            if (W1C_CALL(w1c_mouse_buttons_g3)() == 0) {
                buttons = 0;
            }
        } while (buttons != 0);
        W1C_CALL(w1c_dequeue_window_event_d3b)(0xffffu, 0xffffu, event);
        if (w1b_word(event, 0, 0) == 1u || w1b_word(event, 0, 0) == 3u) {
            break;
        }
    }
    w1b_put(result, 0x0964u, 0x0964u, 1);
    return 1;
}
