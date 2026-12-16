#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "battlefield.h"
#include "block_io.h"
#include "block_words.h"
#include "hooks_r10a.h"
#include "hooks_r7_g5.h"
#include "hooks_r7_g7.h"
#include "hooks_r7_g8.h"

/* Block-form wrapper (retail 2.10) over the live human neutral city assault 2491:000a. The game state, the battle
   arrays and the rules are converted by legacy_p3c_a9.c (its header comment lists the globals a spec declares); the
   generator is the DS long at 8fa2h. The original's presentation is pinned and made, in its order, through the live
   W1AssaultPresenter; ds:737eh is the city the review opens. */

W1BattleState *w1b_load_war_p3c9(void);
void w1b_store_war_p3c9(void);
W1Battlefield *w1b_battle_p3c9(void);
void w1b_store_field_p3c9(const W1Battlefield *b, int fought);
uint16_t w1b_deselect_player_army(int16_t redraw_tile, int16_t erase_marker, int16_t redraw_panel, uint8_t *leader,
                                  uint8_t *panel_mode);

W1C_CALLEE(void, w1c_draw_formations_p3c10, (int16_t neutral)); /* 1ae7:021c */
W1C_CALLEE(void, w1c_animate_casualties_p3c10, (int16_t neutral, int16_t defenders_lost)); /* 1ae7:0084 */
W1C_CALLEE(void, w1c_close_dialog_p3c10, (void)); /* 1888:0fca */
W1C_CALLEE_HOOK(void, w1c_attack_prelude_p3c19, (int16_t x, int16_t y)) /* 2289:0653 */
W1C_CALLEE_HOOK(void, w1c_battle_backdrop_p3c19, (int16_t neutral)) /* 1ae7:04d2 */

enum { CITIES_P3C19 = W1C_ADDR(0x4632, 0x3a90), CITY_SIZE_P3C19 = 100 };

static uint8_t *ds_p3c19(uint16_t offset)
{
    return (uint8_t *)w1_near_pointer(offset);
}

/* 2289:0653: the explosion and the WAR sample on the attacked tile. */
static void prelude_p3c19(void *display, int16_t x, int16_t y)
{
    (void)display;
    W1C_CALL(w1c_attack_prelude_p3c19)(x, y);
}

/* The neutral battle window: the focus marker erased (1b90:0caa), the scenery (1ae7:04d2(1)), the formations
   (1ae7:021c(1)), the defenders flashed by the outcome (1ae7:0084(1, won)) and the dialog closed (1888:0fca). */
static void battle_p3c19(void *display, const W1Battlefield *battle, int won)
{
    (void)display;
    (void)battle;
#ifndef W1C_DEMO_102
    W1C_CALL(w1c_erase_strategic_focus_marker_g7)();
#endif
    W1C_CALL(w1c_battle_backdrop_p3c19)(1);
    W1C_CALL(w1c_draw_formations_p3c10)(1);
    W1C_CALL(w1c_animate_casualties_p3c10)(1, (int16_t)won);
    W1C_CALL(w1c_close_dialog_p3c10)();
}

/* 1312:2016 with the capture text (3ddeh) or the defeat text (3df2h). */
static void notice_p3c19(void *display, const W1Battlefield *battle, int won)
{
    (void)display;
    (void)battle;
    W1C_CALL(w1c_war_notice_r10a)(won ? W1C_ADDR(0x3dde, 0x32be) : W1C_ADDR(0x3df2, 0x32d2));
}

/* The strategic map (16c7:0150(1, 1)) and the tactical view (1a12:0214). */
static void redraw_p3c19(void *display)
{
    (void)display;
    W1C_CALL(w1c_prepare_review_r10a)(1, 1);
    (void)W1C_CALL(w1c_redraw_tactical_view_g5)();
}

/* A capture: the city's record becomes ds:737eh, the leader is deselected by the proven 2b32:0918 wrapper with its
   tile and marker redrawn (1, 1, 0; the leader cell still holds the leader here) and the review opens (1312:226a). */
static void review_p3c19(void *display, int16_t city)
{
    uint16_t record = (uint16_t)(CITIES_P3C19 + CITY_SIZE_P3C19 * city);

    (void)display;
    w1b_put(ds_p3c19(W1C_ADDR(0x737e, 0x67e8)), 0, 0, record);
    (void)w1b_deselect_player_army(1, 1, 0, ds_p3c19(W1C_ADDR(0xb2e2, 0xa56a)), (uint8_t *)w1_dos_pointer(W1C_ARMY_SEG, 0xbc14));
    W1C_CALL(w1c_open_review_g8)(record);
}

const W1AssaultPresenter w1b_neutral_presenter_p3c19 = {prelude_p3c19, battle_p3c19, notice_p3c19, redraw_p3c19,
                                                         review_p3c19};

/* 2491:000a. The selected stack (the leader ds:b2e2h, or the group's slots) enters the neutral city's tile with the
   view anchored on the leader (2289:0466), the battle is prepared (23cd:000c) and a d100 (1b90:0026) against
   110 - 10 x defense + the weighted attacker strengths takes the city, its four tiles and its income (33), or loses
   the stack, whose fallen heroes drop their items (1); occupancy is rebuilt (274c:0274) before a capture marks the
   tile occupied. The move, the preparation, the dice, the drops, releases and the occupancy run as original code
   against the live code. */
int16_t w1b_resolve_neutral_assault(int16_t x, int16_t y)
{
    W1BattleState *war = w1b_load_war_p3c9();
    W1Battlefield *b = w1b_battle_p3c9();
    uint32_t state;
    int16_t result;

    memcpy(&state, ds_p3c19(W1C_ADDR(0x8fa2, 0x8478)), sizeof state);
    war->assault_presenter = &w1b_neutral_presenter_p3c19;
    result = w1_resolve_neutral_assault(war, b, &state, x, y);
    memcpy(ds_p3c19(W1C_ADDR(0x8fa2, 0x8478)), &state, sizeof state);
    w1b_store_field_p3c9(b, 0);
    w1b_store_war_p3c9();
    return result;
}
