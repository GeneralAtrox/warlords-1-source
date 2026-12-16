#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "battlefield.h"
#include "block_io.h"
#include "block_words.h"
#include "hooks_r10a.h"
#include "hooks_r10c.h"

/* Block-form wrappers (retail 2.10) over the live AI assaults: 2491:0341 (a neutral city) and 2289:119e (an
   enemy stack or city). The game state, the battle arrays and the rules are converted by legacy_p3c_a9.c (its
   header comment lists the globals a spec declares); the generator is the DS long at 8fa2h. */

W1BattleState *w1b_load_war_p3c9(void);
void w1b_store_war_p3c9(void);
W1Battlefield *w1b_battle_p3c9(void);
void w1b_store_field_p3c9(const W1Battlefield *b, int fought);
W1Army *w1b_army_p3c9(uint16_t cell);
void w1b_present_loot_p3c9(void *context, int gold);
uint16_t w1b_center_board_focus(int16_t x, int16_t y, uint8_t *marker, uint8_t *focus_x, uint8_t *focus_y, uint8_t *top,
                                uint8_t *left, uint8_t *right, uint8_t *bottom);

W1C_CALLEE_HOOK(void, w1c_timed_message_p3c10, (uint8_t *unused_text, int16_t ticks)) /* 29b2:0a6a */
W1C_CALLEE_HOOK(void, w1c_draw_formations_p3c10, (int16_t neutral)) /* 1ae7:021c */
W1C_CALLEE_HOOK(void, w1c_animate_casualties_p3c10, (int16_t neutral, int16_t defenders_lost)) /* 1ae7:0084 */
W1C_CALLEE_HOOK(void, w1c_close_dialog_p3c10, (void)) /* 1888:0fca */

typedef struct {
    const W1BattleState *war;
    const W1Battlefield *battle;
    int16_t x, y;
} W1bShow_p3c10;

static uint8_t *ds_p3c10(uint16_t offset)
{
    return (uint8_t *)w1_near_pointer(offset);
}

/* 2491:0341 redraws the strategic map (16c7:0150(1, 1)) once a captured city is settled. */
static void present_capture_p3c10(void *context, const W1Battlefield *battle, int won)
{
    (void)context;
    (void)battle;
    if (won)
        W1C_CALL(w1c_prepare_review_r10a)(1, 1);
}

/* 2491:0341. The AI's stack enters the neutral city's tile (2289:0466 with no view anchor), the battle is
   prepared (23cd:000c) and a d100 (1b90:0026) against 110 - 10 x defense + the weighted attacker strengths takes
   the city, its four tiles and its income, or loses the stack (fallen heroes drop their items); occupancy is
   rebuilt (274c:0274). The move, the preparation, the dice, the drops, releases and the occupancy run as original
   code against the live code; the map redraw is pinned and logged. */
int16_t w1b_attack_neutral_city(int16_t x, int16_t y)
{
    W1BattleState *war = w1b_load_war_p3c9();
    W1Battlefield *b = w1b_battle_p3c9();
    uint32_t state;
    int16_t result;

    memcpy(&state, ds_p3c10(W1C_ADDR(0x8fa2, 0x8478)), sizeof state);
    war->present_assault = present_capture_p3c10;
    result = w1_attack_neutral_city(war, b, &state, x, y);
    memcpy(ds_p3c10(W1C_ADDR(0x8fa2, 0x8478)), &state, sizeof state);
    w1b_store_field_p3c9(b, 0);
    w1b_store_war_p3c9();
    return result;
}

/* The shown attack's notices: "%s: you are being attacked!" (3d70h) after the board focus moves to the tile
   (1b90:0aee, the proven wrapper over live w1_center_board_focus) and ds:b8e4h is set; then "%s: you are
   victorious!" (3d8ch), "%s: you have lost!" (3dbbh) or "%s has won the battle!" (3da4h, the hero's name at
   cc88h + 20 x serial), with the strategic map redrawn (16c7:0150(1, 1)) when a city fell. Side names are the
   pointers at ds:7each; the text is formatted (39e5:24c2) at ds:a0eah and shown for 30 ticks (29b2:0a6a). */
static void present_message_p3c10(void *context, enum W1BattleMessage kind, int name_index)
{
    const W1bShow_p3c10 *show = context;
    uint16_t name = w1b_word(ds_p3c10(W1C_ADDR(0x7eac, 0x737e)), 0, (uint16_t)(2 * name_index));
    int city = show->war->rules->terrain_classes[show->battle->tile_word[0] & 127u] == 10;

#ifdef W1C_DEMO_102
    /* 1000:e79b formats the defender messages in SS:BP-50h. */
    uint8_t message[80] = {0};
#else
    uint8_t *message = ds_p3c10(0xa0ea);
#endif
    switch (kind) {
    case W1_DEFENDER_ATTACKED:
        w1b_put(ds_p3c10(W1C_ADDR(0xb8e4, 0xab10)), 0, 0, 1);
        (void)w1b_center_board_focus(show->x, show->y, ds_p3c10(W1C_ADDR(0xae26, 0xa0be)), ds_p3c10(W1C_ADDR(0xaf00, 0xa194)), ds_p3c10(W1C_ADDR(0xaf04, 0xa198)),
                                     ds_p3c10(W1C_ADDR(0xad60, 0x9ffe)), ds_p3c10(W1C_ADDR(0xb712, 0xa940)), ds_p3c10(W1C_ADDR(0xb6f6, 0xa920)), ds_p3c10(W1C_ADDR(0xd1ca, 0xc3a8)));
        (void)W1C_CALL(w1c_sprintf_r10c)(message, W1C_ADDR(0x3d70, 0x3267), name);
        break;
    case W1_DEFENDER_WON:
        (void)W1C_CALL(w1c_sprintf_r10c)(message, W1C_ADDR(0x3d8c, 0x3283), name);
        break;
    case W1_DEFENDER_LOST:
    case W1_HERO_WON:
        if (kind == W1_HERO_WON)
            (void)W1C_CALL(w1c_sprintf_r10c)(message, W1C_ADDR(0x3da4, 0x329b), (uint16_t)(W1C_ADDR(0xcc88, 0xbeb4) + W1C_ADDR(20, 18) * name_index));
        else
            (void)W1C_CALL(w1c_sprintf_r10c)(message, W1C_ADDR(0x3dbb, 0x329b), name);
        if (city)
            W1C_CALL(w1c_prepare_review_r10a)(1, 1);
        break;
    }
    W1C_CALL(w1c_timed_message_p3c10)(message, 30);
}

/* The shown battle: the formations (1ae7:021c(0)), a 10-tick wait (1c65:01bf), the casualties (1ae7:0084(0, won))
   and the dialog closed (1888:0fca). */
static void present_combat_p3c10(void *context, const W1Battlefield *battle, int won)
{
    (void)context;
    (void)battle;
    W1C_CALL(w1c_draw_formations_p3c10)(0);
    W1C_CALL(w1c_wait_message_r10a)(10);
    W1C_CALL(w1c_animate_casualties_p3c10)(0, (int16_t)won);
    W1C_CALL(w1c_close_dialog_p3c10)();
}

/* 2289:119e, through live w1_attack_observed_ai_target (the AI's attack on an enemy stack or city; the observe
   word ds:d1c2h or a human defender shows it). The preparation (23cd:000c), the stack's move (2289:0466), the
   battle (2289:067a, intense combat ds:2088h), its result (2289:09c0) and the occupancy (274c:0274) run as
   original code against the live code; the hero is the far pointer ds:b2b6h. */
int16_t w1b_attack_ai_target(int16_t x, int16_t y)
{
    W1BattleState *war = w1b_load_war_p3c9();
    W1Battlefield *b = w1b_battle_p3c9();
    W1bShow_p3c10 show;
    uint32_t state;
    int16_t result;

    show.war = war;
    show.battle = b;
    show.x = x;
    show.y = y;
    memcpy(&state, ds_p3c10(W1C_ADDR(0x8fa2, 0x8478)), sizeof state);
    war->game->intense_combat = (int16_t)w1b_word(ds_p3c10(0x2088), 0, 0);
    war->display = &show;
    war->present_message = present_message_p3c10;
    war->present_ai_combat = present_combat_p3c10;
    war->present_loot = w1b_present_loot_p3c9;
    war->attacking_hero = w1b_army_p3c9(W1C_ADDR(0xb2b6, 0xa546));
    result = w1_attack_observed_ai_target(war, b, &state, x, y, w1b_word(ds_p3c10(W1C_ADDR(0xd1c2, 0x17a6)), 0, 0) != 0);
    memcpy(ds_p3c10(W1C_ADDR(0x8fa2, 0x8478)), &state, sizeof state);
    w1b_store_field_p3c9(b, 1);
    w1b_store_war_p3c9();
    return result;
}
