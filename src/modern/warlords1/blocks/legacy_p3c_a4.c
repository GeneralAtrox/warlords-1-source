#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "block_io.h"
#include "block_words.h"
#include "hooks_r10c.h"
#include "hooks_r6_g2.h"
#include "hooks_r7_g7.h"
#include "hooks_r7_g8.h"
#include "turns.h"

/* Block-form wrapper (retail 2.10) over the live end-of-round check. The live code eliminates sides and decides
   the ending; its presenter events (W1TurnPresenter) go to the original's notice, message, sound and exit
   callees, in the order the original calls them. An eliminated side's armies fall through the live
   w1_drop_fallen_hero_items and w1_release_army_slot; the original runs its own 2289:139e and 2b32:0318. */

W1C_CALLEE_HOOK(void, w1c_timed_message_p3c4, (uint8_t *unused_text, int16_t ticks)) /* 29b2:0a6a */
W1C_CALLEE_HOOK(int16_t, w1c_sprintf_won_p3c4, (uint8_t *unused_buffer, uint16_t format, int16_t number,
                                                uint16_t name)) /* 39e5:24c2 */

typedef struct {
    const uint8_t *names; /* ds:7eac: the sides' name pointers */
    uint8_t *won;         /* ds:a9de: the winner's line */
} RoundTextP3c4;

static void notice_at_p3c4(uint16_t text)
{
    W1C_CALL(w1c_notice_r10c)((uint8_t *)w1_near_pointer(text));
}

static void present_p3c4(void *context, enum W1TurnEvent event, int side)
{
    const RoundTextP3c4 *text = context;
    uint8_t line[96] = {0};
    uint16_t name = side >= 0 ? w1b_word(text->names, 0, (uint16_t)(2 * side)) : 0;

    switch (event) {
    case W1_EVENT_HUMAN_ELIMINATED:
        (void)W1C_CALL(w1c_sprintf_r10c)(line, W1C_ADDR(0x344c, 0x2b6e), name);
        W1C_CALL(w1c_notice_r10c)(line);
        break;
    case W1_EVENT_SIDE_ELIMINATED:
        (void)W1C_CALL(w1c_sprintf_r10c)(line, W1C_ADDR(0x3490, 0x2bb2), name);
        W1C_CALL(w1c_notice_r10c)(line);
        break;
    case W1_EVENT_SIDE_ELIMINATED_TIMED:
        (void)W1C_CALL(w1c_sprintf_r10c)(line, W1C_ADDR(0x3475, 0x2b97), name);
        W1C_CALL(w1c_timed_message_p3c4)(line, 100);
        break;
    case W1_EVENT_NO_SURVIVORS:
        notice_at_p3c4(W1C_ADDR(0x34ab, 0x2bcd));
        notice_at_p3c4(W1C_ADDR(0x34cf, 0x2bf1));
        notice_at_p3c4(W1C_ADDR(0x34f4, 0x2c16));
        W1C_CALL(w1c_exit_game_to_dos_g2)();
        break;
    case W1_EVENT_HUMANS_DEFEATED:
        notice_at_p3c4(W1C_ADDR(0x3512, 0x2c34));
        notice_at_p3c4(W1C_ADDR(0x3538, 0x2c5a));
#ifdef W1C_DEMO_102
        notice_at_p3c4(0x2c82);
#else
        notice_at_p3c4(0x355c);
        notice_at_p3c4(0x357a);
        notice_at_p3c4(0x359c);
#endif
        break;
    case W1_EVENT_OBSERVE_ON:
        W1C_CALL(w1c_run_cursor_g8)(0x2086);
        break;
    case W1_EVENT_WAR_WON:
        W1C_CALL(w1c_dispatch_sound_g7)(3);
        (void)W1C_CALL(w1c_sprintf_won_p3c4)(text->won, W1C_ADDR(0x35c1, 0x2c9e), (int16_t)(side + 1), name);
        W1C_CALL(w1c_notice_r10c)(text->won);
        notice_at_p3c4(W1C_ADDR(0x35de, 0x2cbb));
        notice_at_p3c4(W1C_ADDR(0x35fe, 0x2cdb));
        break;
    default:
        break;
    }
}

static W1SavedGame game_p3c4;

static void load_words_p3c4(int16_t *to, const uint8_t *from, int count)
{
    for (int i = 0; i < count; ++i)
        to[i] = (int16_t)w1b_word(from, 0, (uint16_t)(2 * i));
}

static void store_words_p3c4(uint8_t *to, const int16_t *from, int count)
{
    for (int i = 0; i < count; ++i)
        w1b_put(to, 0, (uint16_t)(2 * i), (uint16_t)from[i]);
}

/* The items, hero flags and the object list a fallen hero's drop leaves: items ds:217e, active ds:65be, hero
   count ds:b8c4, list count ds:a86a, ids ds:a97a, name pointers ds:ae34 (into the items). */
typedef struct {
    uint8_t *items, *active, *heroes, *list_count, *ids, *names;
} HeroBlocksP3c4;

static void load_heroes_p3c4(W1Inventory *world, const HeroBlocksP3c4 *blocks)
{
    memcpy(world->items, blocks->items, sizeof world->items);
    memcpy(world->hero_active, blocks->active, sizeof world->hero_active);
    world->hero_count = (int16_t)w1b_word(blocks->heroes, 0, 0);
    world->list.count = -1; /* no hero fell: the list globals stay */
    for (int i = 0; i < W1_OBJECT_LIST_CAPACITY; ++i)
        world->list.names[i] = NULL; /* a name marks an entry a drop wrote */
}

static void store_heroes_p3c4(const W1Inventory *world, const HeroBlocksP3c4 *blocks)
{
    memcpy(blocks->items, world->items, sizeof world->items);
    memcpy(blocks->active, world->hero_active, sizeof world->hero_active);
    w1b_put(blocks->heroes, 0, 0, (uint16_t)world->hero_count);
    if (world->list.count < 0) return;
    w1b_put(blocks->list_count, 0, 0, (uint16_t)world->list.count);
    /* Every drop writes its entries over the last; entries past the final count keep an earlier drop's. */
    for (int i = 0; i < W1_OBJECT_LIST_CAPACITY; ++i) {
        if (!world->list.names[i]) continue;
        w1b_put(blocks->ids, 0, (uint16_t)(2 * i), (uint16_t)world->list.ids[i]);
        w1b_put(blocks->names, 0, (uint16_t)(2 * i),
                (uint16_t)(W1C_ADDR(0x217eu, 0x187au) + (uint16_t)(world->list.names[i] - (const char *)world->items)));
    }
}

/* 1b90:0116 finish_war_round. The cities are counted (1b90:03f0); every living side (ds:2322) without a city
   loses its armies (the 24-byte records in segment 48f4h, ds:acc8 of them, last first: a hero, type 0fh, drops
   its items first), its notice (human: ds:344c; computer: ds:3490, or ds:3475 as a timed message when ds:d1c2
   is set), then its living flag and gold (ds:20e0 + 20 * side). No side left: three notices and exit to DOS.
   No living human (humans in play): the war is over (ds:2476), five notices, Observe (ds:2086) on. One living
   human and no living computer side, the war not over: it is, the horn and "Player %d, %s: You have won!"
   (ds:a9de) and two notices. Returns 1. */
uint16_t w1b_finish_war_round(uint8_t *counts, uint8_t *upkeep, uint8_t *players, uint8_t *alive,
                              uint8_t *war_over, uint8_t *observe, const uint8_t *timed, const uint8_t *cities,
                              uint8_t *human, const uint8_t *names, const uint8_t *count, uint8_t *armies,
                              uint8_t *won, uint8_t *items, uint8_t *active, uint8_t *heroes,
                              uint8_t *list_count, uint8_t *ids, uint8_t *list_names)
{
    RoundTextP3c4 text = {names, won};
    HeroBlocksP3c4 hero_blocks = {items, active, heroes, list_count, ids, list_names};
    W1WarEnding ending;
    W1SavedGame *g = &game_p3c4;
    int result;

    memset(g, 0, sizeof *g);
    memset(&ending, 0, sizeof ending);
    g->production.armies = (W1Army *)(void *)armies;
    g->production.high_water = (int16_t)w1b_word(count, 0, 0);
    memcpy(g->production.cities, cities, sizeof g->production.cities);
    load_words_p3c4(g->production.upkeep, upkeep, 8);
    load_words_p3c4(g->city_counts, counts, 8);
    load_words_p3c4(g->alive, alive, 8);
    load_words_p3c4(g->diplomacy.human, human, 8);
    memcpy(g->player_records, players, sizeof g->player_records);
    g->war_over = (int16_t)w1b_word(war_over, 0, 0);
    load_heroes_p3c4(&g->inventory, &hero_blocks);
    ending.winner = -1;
    ending.observe_computers = (uint8_t)(w1b_word(observe, 0, 0) != 0);
    ending.timed_eliminations = (uint8_t)(w1b_word(W1C_ADDR(timed, observe), 0, 0) != 0);
    ending.present = present_p3c4;
    ending.present_context = &text;
    result = w1_finish_war_round(W1C_GAME_EDITION, g, &ending);
    store_words_p3c4(counts, g->city_counts, 8);
    store_words_p3c4(upkeep, g->production.upkeep, 8);
    store_words_p3c4(alive, g->alive, 8);
#ifdef W1C_DEMO_102
    (void)timed;
    store_words_p3c4(human, g->diplomacy.human, 8);
#endif
    memcpy(players, g->player_records, sizeof g->player_records);
    w1b_put(war_over, 0, 0, (uint16_t)g->war_over);
    store_heroes_p3c4(&g->inventory, &hero_blocks);
    return (uint16_t)result;
}
