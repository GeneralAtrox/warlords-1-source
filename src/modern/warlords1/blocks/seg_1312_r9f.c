#include <stdint.h>
#include "block_hooks.h"
#include "block_io.h"

/* Round 9 f: the numbered board dialog dispatcher (1312:20d8). Each dialog is a builder in segment 155c that
   returns the dialog's descriptor (kept in the word at DS:9E74h) and a runner in segment 1888; the spec pins
   them to small stubs so the check proves the dispatch and the shared tail. */

W1C_CALLEE_HOOK(void, w1c_open_board_dialog_r9f, (int16_t dialog))

#define BUILD(off) W1C_CALLEE_HOOK(uint16_t, w1c_build_dialog_155c_##off##_r9f, (void))
#define RUN(off) W1C_CALLEE_HOOK(void, w1c_run_dialog_1888_##off##_r9f, (void))
BUILD(007e) BUILD(009a) BUILD(0046) BUILD(010a) BUILD(0142) BUILD(023e)
BUILD(00b6) BUILD(00d2) BUILD(0126) BUILD(017a) BUILD(0196) BUILD(01b2)
RUN(025a) RUN(02e8) RUN(00e8) RUN(038a) RUN(065c) RUN(10a2)
RUN(0404) RUN(05ce) RUN(0a5e) RUN(0c8c) RUN(0dbe) RUN(0eb0)
#undef BUILD
#undef RUN

/* 17f0:0006: the pointer state (0 when no mouse pointer is in use); 1312:23b8: the board's hero-naming
   follow-up (0); 1312:0ed8: focus the pointer on the board button at a near address. */
W1C_CALLEE_HOOK(int16_t, w1c_pointer_state_17f0_0006_r9f, (void))
W1C_CALLEE_HOOK(void, w1c_board_followup_1312_23b8_r9f, (int16_t value))
W1C_CALLEE_HOOK(void, w1c_focus_board_button_word_r9f, (uint16_t button))
W1C_CALLEE(void, w1c_draw_war_notice_g4, (uint16_t text));
W1C_CALLEE(uint16_t, w1c_redraw_tactical_view_g5, (void));
W1C_CALLEE(void, w1c_redraw_command_panel_g3, (void));

typedef uint16_t (*BuildFn)(void);
typedef void (*RunFn)(void);

static void put_word(uint8_t *at, uint16_t value)
{
    at[0] = (uint8_t)value;
    at[1] = (uint8_t)(value >> 8);
}

/* 1312:20d8: open board dialog `dialog` (1..15 through the jump table at 1312:21d0; 6, 9 and 13 are empty). The
   builder's descriptor goes to DS:9E74h (state + 4; state starts at DS:9E70h). Dialog 11 (Hatreds) then posts
   message BAAh and redraws the tactical view and command panel and returns; every other value sets DS:0B94h to 1
   and DS:0B9Ch to 0 (flags = DS:0B94h) and, when no pointer is in use, focuses the pointer on the descriptor's
   first button (descriptor word + 16h) after setting DS:9E70h to 1. */
void w1_dispatch_board_dialog_r9f(int16_t dialog, uint8_t *state, uint8_t *flags)
{
    BuildFn builds[15] = {
        &W1C_CALL(w1c_build_dialog_155c_007e_r9f), &W1C_CALL(w1c_build_dialog_155c_009a_r9f),
        &W1C_CALL(w1c_build_dialog_155c_0046_r9f), &W1C_CALL(w1c_build_dialog_155c_010a_r9f),
        &W1C_CALL(w1c_build_dialog_155c_0142_r9f), 0,
        &W1C_CALL(w1c_build_dialog_155c_023e_r9f), &W1C_CALL(w1c_build_dialog_155c_00b6_r9f), 0,
        &W1C_CALL(w1c_build_dialog_155c_00d2_r9f), &W1C_CALL(w1c_build_dialog_155c_0126_r9f),
        &W1C_CALL(w1c_build_dialog_155c_017a_r9f), 0,
        &W1C_CALL(w1c_build_dialog_155c_0196_r9f), &W1C_CALL(w1c_build_dialog_155c_01b2_r9f)};
    RunFn runs[15] = {
        &W1C_CALL(w1c_run_dialog_1888_025a_r9f), &W1C_CALL(w1c_run_dialog_1888_02e8_r9f),
        &W1C_CALL(w1c_run_dialog_1888_00e8_r9f), &W1C_CALL(w1c_run_dialog_1888_038a_r9f),
        &W1C_CALL(w1c_run_dialog_1888_065c_r9f), 0,
        &W1C_CALL(w1c_run_dialog_1888_10a2_r9f), &W1C_CALL(w1c_run_dialog_1888_0404_r9f), 0,
        &W1C_CALL(w1c_run_dialog_1888_05ce_r9f), &W1C_CALL(w1c_run_dialog_1888_0a5e_r9f),
        &W1C_CALL(w1c_run_dialog_1888_0c8c_r9f), 0,
        &W1C_CALL(w1c_run_dialog_1888_0dbe_r9f), &W1C_CALL(w1c_run_dialog_1888_0eb0_r9f)};
    uint16_t index = (uint16_t)(dialog - 1);

    if (index <= 14 && builds[index]) {
        put_word(state + 4, builds[index]());
        runs[index]();
        if (dialog == 11) {
            W1C_CALL(w1c_board_followup_1312_23b8_r9f)(0);
            W1C_CALL(w1c_draw_war_notice_g4)(0x0baa);
            W1C_CALL(w1c_redraw_tactical_view_g5)();
            W1C_CALL(w1c_redraw_command_panel_g3)();
        }
    }
    if (dialog == 11)
        return;
    put_word(flags, 1);
    put_word(flags + 8, 0);
    if (W1C_CALL(w1c_pointer_state_17f0_0006_r9f)() == 0) {
        const uint8_t *descriptor = w1_near_pointer((uint16_t)(state[4] | state[5] << 8));
        put_word(state, 1);
        W1C_CALL(w1c_focus_board_button_word_r9f)((uint16_t)(0x16 + (descriptor[0] | descriptor[1] << 8)));
    }
}

/* 1312:1dca callees, pinned by the spec to small stubs: 17f0:0554 pointer event (0 none), 3435:0020 set a
   rectangle (x, y, width, height), 34b7:033c move it by the drawing context, 17f0:051e is the pointer inside it,
   31e1:0004 pointer position (x, y), 31e1:003e menu busy, 1583:012a open the pull-down menu (descriptor, 1),
   1b90:0aee centre the strategic map (x, y), 1312:2404 the selected roster slot, 2f0e:066a pick a production row
   (row, slot), 200c:0ed8 / 200c:2168 tactical orders at (x, y), 200c:1072 a command button (0..3). The original
   passes its uninitialised locals, so those pointer parameters are named unused (not compared). */
W1C_CALLEE_HOOK(int16_t, w1c_pointer_event_17f0_0554_r9f, (void))
W1C_CALLEE_HOOK(void, w1c_set_rect_3435_0020_r9f, (uint8_t *unused_rect[8], int16_t x, int16_t y, int16_t w,
                                                    int16_t h))
W1C_CALLEE_HOOK(void, w1c_offset_rect_34b7_033c_r9f, (uint8_t *unused_rect[8]))
W1C_CALLEE_HOOK(int16_t, w1c_pointer_in_rect_17f0_051e_r9f, (uint8_t *unused_rect[8]))
W1C_CALLEE_HOOK(void, w1c_pointer_position_31e1_0004_r9f, (int16_t *unused_x, int16_t *unused_y))
W1C_CALLEE_HOOK(int16_t, w1c_menu_busy_31e1_003e_r9f, (void))
W1C_CALLEE_HOOK(int16_t, w1c_open_pull_down_1583_012a_r9f, (uint16_t menu, int16_t mode))
W1C_CALLEE_HOOK(int16_t, w1c_centre_strategic_1b90_0aee_r9f, (int16_t x, int16_t y))
W1C_CALLEE_HOOK(int16_t, w1c_roster_slot_1312_2404_r9f, (void))
W1C_CALLEE_HOOK(void, w1c_pick_production_2f0e_066a_r9f, (int16_t row, int16_t slot))
W1C_CALLEE_HOOK(void, w1c_tactical_order_200c_0ed8_r9f, (int16_t x, int16_t y))
W1C_CALLEE_HOOK(void, w1c_command_button_200c_1072_r9f, (int16_t button))
W1C_CALLEE_HOOK(void, w1c_tactical_order_200c_2168_r9f, (int16_t x, int16_t y))

static uint16_t word_at(const uint8_t *at)
{
    return (uint16_t)(at[0] | at[1] << 8);
}

/* The pointer position in map cells: x = (x - 19Bh) / 2 (signed, toward zero), y - 7. */
static void pointer_cell(int16_t *x, int16_t *y)
{
    W1C_CALL(w1c_pointer_position_31e1_0004_r9f)(x, y);
    *x = (int16_t)((int16_t)(uint16_t)(*x - 0x19b) / 2);
    *y = (int16_t)(uint16_t)(*y - 7);
}

/* 1312:1dca: when no modal state is busy (DS:0B96h) and a pointer event is pending, try the active panel's areas
   last to first (the descriptor at word DS:9E74h: +2 the 14-byte area table, +6 a pointer to the count). An
   enabled area (+2 == 1) whose rectangle (+4..+0Ah, moved by the context unless +0Ch) holds the pointer runs its
   kind (+0, jump table 1312:1f62): 1 centre the strategic map then redraw the tactical view, 3 open the pull-down
   menu when it is free (returning its result), 4..9 production rows, 10 and 15 tactical orders, 11..14 command
   buttons. Returns 0 otherwise. */
int16_t w1_dispatch_pointer_board_area_r9f(const uint8_t *busy, const uint8_t *state)
{
    const uint8_t *descriptor, *area;
    uint16_t count, kind;
    uint8_t rect[8] = {0};
    int16_t x = 0, y = 0;

    if (word_at(busy) != 0 || W1C_CALL(w1c_pointer_event_17f0_0554_r9f)() == 0)
        return 0;
    descriptor = w1_near_pointer(word_at(state));
    count = word_at((const uint8_t *)w1_near_pointer(word_at(descriptor + 6)));
    while (count-- != 0) {
        area = (const uint8_t *)w1_near_pointer((uint16_t)(word_at(descriptor + 2) + count * 14u));
        if (word_at(area + 2) != 1)
            continue;
        W1C_CALL(w1c_set_rect_3435_0020_r9f)((uint8_t **)rect, (int16_t)word_at(area + 4),
            (int16_t)word_at(area + 6), (int16_t)word_at(area + 8), (int16_t)word_at(area + 10));
        if (word_at(area + 12) == 0)
            W1C_CALL(w1c_offset_rect_34b7_033c_r9f)((uint8_t **)rect);
        if (W1C_CALL(w1c_pointer_in_rect_17f0_051e_r9f)((uint8_t **)rect) == 0)
            continue;
        kind = word_at(area);
        if (kind == 1) {
            pointer_cell(&x, &y);
            if (W1C_CALL(w1c_centre_strategic_1b90_0aee_r9f)(x, y) != 0)
                W1C_CALL(w1c_redraw_tactical_view_g5)();
        } else if (kind == 3) {
            if (W1C_CALL(w1c_menu_busy_31e1_003e_r9f)() == 0)
                return W1C_CALL(w1c_open_pull_down_1583_012a_r9f)(0x1f50, 1);
        } else if (kind >= 4 && kind <= 9) {
            int16_t slot = W1C_CALL(w1c_roster_slot_1312_2404_r9f)();
            W1C_CALL(w1c_pick_production_2f0e_066a_r9f)((int16_t)(kind - 4), slot);
        } else if (kind == 10 || kind == 15) {
            pointer_cell(&x, &y);
            if (kind == 10)
                W1C_CALL(w1c_tactical_order_200c_0ed8_r9f)(x, y);
            else
                W1C_CALL(w1c_tactical_order_200c_2168_r9f)(x, y);
        } else if (kind >= 11 && kind <= 14) {
            W1C_CALL(w1c_command_button_200c_1072_r9f)((int16_t)(kind - 11));
        }
    }
    return 0;
}
