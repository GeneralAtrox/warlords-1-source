#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "block_io.h"
#include "block_words.h"
#include "hooks_r10a.h"
#include "hooks_r6_g3.h"
#include "hooks_r7_g5.h"
#include "hooks_r7_g7.h"
#include "hooks_r7_g8.h"
#include "player_orders.h"

/* Block-form wrapper (retail 2.10) over the live human attack 2289:0004. The game state, the battle arrays and the
   battle rules are converted by legacy_p3c_a9.c (its header comment lists the globals a spec declares); the order
   rules are read from the same tables: terrain classes ds:3934h, unit costs ds:37b4h, movement classes ds:4376h,
   the bonus tables in segment 3043h and the city links ds:3f8ah; group costs ds:cfa8h, intense combat ds:2088h,
   the generator ds:8fa2h. The original's presentation is pinned and made, in its order, through the live
   W1OrderPresenter; ds:737eh is the city the review opens. */

W1BattleState *w1b_load_war_p3c9(void);
void w1b_store_war_p3c9(void);
W1Battlefield *w1b_battle_p3c9(void);
void w1b_store_field_p3c9(const W1Battlefield *b, int fought);
W1Army *w1b_army_p3c9(uint16_t cell);
uint16_t w1b_deselect_player_army(int16_t redraw_tile, int16_t erase_marker, int16_t redraw_panel, uint8_t *leader,
                                  uint8_t *panel_mode);
extern const W1AssaultPresenter w1b_neutral_presenter_p3c19;

W1C_CALLEE(void, w1c_pointer_position_31e1_0004_r9f, (int16_t *unused_x, int16_t *unused_y)); /* 31e1:0004 */
W1C_CALLEE(void, w1c_clear_attack_marker_l2a, (void)); /* 1b90:0970 */
W1C_CALLEE(void, w1c_attack_prelude_p3c19, (int16_t x, int16_t y)); /* 2289:0653 */
W1C_CALLEE(void, w1c_battle_backdrop_p3c19, (int16_t neutral)); /* 1ae7:04d2 */
W1C_CALLEE(void, w1c_draw_formations_p3c10, (int16_t neutral)); /* 1ae7:021c */
W1C_CALLEE(void, w1c_animate_casualties_p3c10, (int16_t neutral, int16_t defenders_lost)); /* 1ae7:0084 */
W1C_CALLEE(void, w1c_close_dialog_p3c10, (void)); /* 1888:0fca */

/* Demo 1000:dff3 uses BP-50h for the loot notice, SS:df6a when called
   from 1000:da47 in the one-argument comparison frame. */
enum { RULES_P3C20 = W1C_ADDR(0x3043, 0x2b12), TEXT_P3C20 = W1C_ADDR(0xa0ea, 0xdf6a) };

typedef struct {
    int16_t x, y;
    const W1PlayerOrders *orders;
    const W1Army *leader; /* the leader 2289:09c0 left, as the view is redrawn */
} W1bTarget_p3c20;

static uint8_t *ds_p3c20(uint16_t offset)
{
    return (uint8_t *)w1_near_pointer(offset);
}

static void clear_marker_p3c20(void *display)
{
    (void)display;
    W1C_CALL(w1c_clear_attack_marker_l2a)();
}

static void prelude_p3c20(void *display, int16_t x, int16_t y)
{
    (void)display;
    W1C_CALL(w1c_attack_prelude_p3c19)(x, y);
}

/* The battle window: the focus marker erased (1b90:0caa), the scenery (1ae7:04d2(0)), both formations
   (1ae7:021c(0)), the casualties (1ae7:0084(0, won)) and the dialog closed (1888:0fca). */
static void battle_p3c20(void *display, const W1Battlefield *battle, int won)
{
    (void)display;
    (void)battle;
#ifndef W1C_DEMO_102
    W1C_CALL(w1c_erase_strategic_focus_marker_g7)();
#endif
    W1C_CALL(w1c_battle_backdrop_p3c19)(0);
    W1C_CALL(w1c_draw_formations_p3c10)(0);
    W1C_CALL(w1c_animate_casualties_p3c10)(0, (int16_t)won);
    W1C_CALL(w1c_close_dialog_p3c10)();
}

/* The outcome (1312:2016): a win formatted at ds:a0eah (39e5:24c2) as the empty-field text (3cf0h), the hero's
   (3d12h, the name of the hero far pointer ds:b2b6h at cc88h + 20 x serial) or the plain one (3d29h); a defeat is
   3d3dh. Then the strategic map is redrawn (16c7:0150(1, 1)). */
static void notice_p3c20(void *display, const W1Battlefield *battle, int won)
{
#ifdef W1C_DEMO_102
    /* 1000:d9ea..da2c uses three fixed messages, even for a hero. */
    (void)display;
    W1C_CALL(w1c_war_notice_r10a)(won ? (battle->casualties.empty_battle ? 0x31fe : 0x3220) : 0x3234);
#else
    const W1Army *hero = w1b_army_p3c9(W1C_ADDR(0xb2b6, 0xa546));

    (void)display;
    if (won) {
        if (battle->casualties.empty_battle)
            (void)W1C_CALL(w1c_sprintf0_g3)(TEXT_P3C20, 0x3cf0);
        else if (hero)
            (void)W1C_CALL(w1c_sprintf1_g3)(TEXT_P3C20, 0x3d12, (uint16_t)(W1C_ADDR(0xcc88, 0xbeb4) + 20 * hero->serial));
        else
            (void)W1C_CALL(w1c_sprintf0_g3)(TEXT_P3C20, 0x3d29);
        W1C_CALL(w1c_war_notice_r10a)(TEXT_P3C20);
    } else {
        W1C_CALL(w1c_war_notice_r10a)(0x3d3d);
    }
#endif
    W1C_CALL(w1c_prepare_review_r10a)(1, 1);
}

static void redraw_p3c20(void *display)
{
    W1bTarget_p3c20 *target = display;

    target->leader = target->orders->selection.leader;
    (void)W1C_CALL(w1c_redraw_tactical_view_g5)();
}

/* A capture: the city record at the tile (1b90:00b6) becomes ds:737eh, the leader 2289:09c0 left (put in the
   leader cell, which the original holds by then) is deselected by the proven 2b32:0918 wrapper (1, 1, 0) and the
   review opens (1312:226a). */
static void review_p3c20(void *display, int16_t city)
{
    const W1bTarget_p3c20 *target = display;
    uint16_t record = W1C_CALL(w1c_city_at_tile_g8)((uint16_t)target->x, (uint16_t)target->y);
    const uint8_t *pool = (const uint8_t *)w1_dos_pointer(W1C_ARMY_SEG, 0);

    (void)city;
    w1b_put(ds_p3c20(W1C_ADDR(0x737e, 0x67e8)), 0, 0, record);
    w1b_put(ds_p3c20(W1C_ADDR(0xb2e2, 0xa56a)), 0, 0, target->leader ? (uint16_t)((const uint8_t *)target->leader - pool) : 0);
    w1b_put(ds_p3c20(W1C_ADDR(0xb2e2, 0xa56a)), 0, 2, target->leader ? W1C_ARMY_SEG : 0);
    (void)w1b_deselect_player_army(1, 1, 0, ds_p3c20(W1C_ADDR(0xb2e2, 0xa56a)), (uint8_t *)w1_dos_pointer(W1C_ARMY_SEG, 0xbc14));
    W1C_CALL(w1c_open_review_g8)(record);
}

static void panel_p3c20(void *display)
{
    (void)display;
    W1C_CALL(w1c_redraw_panel_r10a)();
}

/* 2289:09c0's notice to the conqueror: "Your armies pillage %d gp!" (3d55h) at ds:a0eah. */
static void loot_p3c20(void *display, int gold)
{
    (void)display;
    (void)W1C_CALL(w1c_sprintf1_g3)(TEXT_P3C20, W1C_ADDR(0x3d55, 0x324c), (uint16_t)gold);
    W1C_CALL(w1c_war_notice_r10a)(TEXT_P3C20);
}

static const W1AssaultPresenter attack_p3c20 = {prelude_p3c20, battle_p3c20, notice_p3c20, redraw_p3c20,
                                                review_p3c20};
static const W1OrderPresenter presenter_p3c20 = {NULL, NULL, NULL, NULL, NULL, clear_marker_p3c20, &attack_p3c20,
                                                 &w1b_neutral_presenter_p3c19, panel_p3c20, loot_p3c20};

static void load_rules_p3c20(W1PlayerRules *r)
{
    memset(r, 0, sizeof *r);
    memcpy(r->terrain, ds_p3c20(W1C_ADDR(0x3934, 0x2fc6)), sizeof r->terrain);
    memcpy(r->costs, ds_p3c20(W1C_ADDR(0x37b4, 0x2e46)), sizeof r->costs);
    memcpy(r->movement, ds_p3c20(W1C_ADDR(0x4376, 0x3842)), sizeof r->movement);
    memcpy(r->defense_bonus, w1_dos_pointer(RULES_P3C20, 0), sizeof r->defense_bonus);
    memcpy(r->hero_bonus, w1_dos_pointer(RULES_P3C20, 0x16), sizeof r->hero_bonus);
    memcpy(r->unit_terrain, w1_dos_pointer(RULES_P3C20, 0x2a), sizeof r->unit_terrain);
    memcpy(r->side_terrain, w1_dos_pointer(RULES_P3C20, 0x1aa), sizeof r->side_terrain);
    memcpy(r->city_links, ds_p3c20(W1C_ADDR(0x3f8a, 0x3456)), sizeof r->city_links);
}

/* 2289:0004(direction). The pointer (31e1:0004, the hotspot added) gives the target tile when it is next to the
   leader, else the leader's neighbour in the attack cursor's direction (live w1_board_pointer_tile and
   w1_attack_target, as the board's click does). ds:24b4h says a mouse is present: the spec seeds it so, because
   without a mouse the original divides the focus words by 40, which the live game has no counterpart for. The
   attack checks the moves, the cost and the owner, assaults a neutral city through 2491:000a (live
   w1_resolve_neutral_assault) or fights the stack or city there: the move (2289:0466), preparation (23cd:000c),
   battle (2289:067a), occupancy (274c:0274) and result (2289:09c0) run as original code against the live code. */
int16_t w1b_attack_player_tile(int16_t direction)
{
    static W1PlayerRules rules;
    W1PlayerOrders orders;
    W1BattleState *war = w1b_load_war_p3c9();
    W1Battlefield *b = w1b_battle_p3c9();
    W1SavedGame *game = war->game;
    W1bTarget_p3c20 target = {0, 0, NULL, NULL};
    int16_t px = 0, py = 0, x = 0, y = 0, result = 0;
    uint32_t state;

    load_rules_p3c20(&rules);
    memcpy(&state, ds_p3c20(W1C_ADDR(0x8fa2, 0x8478)), sizeof state);
    memcpy(game->group_costs, ds_p3c20(W1C_ADDR(0xcfa8, 0xc184)), sizeof game->group_costs);
    game->intense_combat = (int16_t)w1b_word(ds_p3c20(0x2088), 0, 0);
    memset(&orders, 0, sizeof orders);
    orders.edition = W1C_GAME_EDITION;
    orders.game = game;
    orders.rules = &rules;
    orders.rng = &state;
    orders.selection = *war->selection;
    orders.hero = w1b_army_p3c9(W1C_ADDR(0xb2b6, 0xa546));
    orders.display = &target;
    target.orders = &orders;
    orders.presenter = &presenter_p3c20;
    orders.battle = b;
    W1C_CALL(w1c_pointer_position_31e1_0004_r9f)(&px, &py);
    if (orders.selection.leader) {
        w1_board_pointer_tile(&game->view, px, py, &x, &y);
        if (w1_attack_target(&orders, direction, &x, &y)) {
            target.x = x;
            target.y = y;
            result = w1_attack_player_tile(&orders, x, y);
        }
    }
    *war->selection = orders.selection;
    memcpy(ds_p3c20(W1C_ADDR(0x8fa2, 0x8478)), &state, sizeof state);
    if (b->tile_count)
        w1b_store_field_p3c9(b, result == 1);
    w1b_store_war_p3c9();
    return result;
}
