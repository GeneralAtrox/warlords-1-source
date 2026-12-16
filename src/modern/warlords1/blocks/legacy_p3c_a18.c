#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "army_dispatch.h"
#include "block_hooks.h"
#include "block_words.h"

/* Block-form wrapper (retail 2.10) over the live computer march sweep (army_dispatch.c). The city records at
   ds:4632h (100 bytes) match W1ProductionCity, the army records (24 bytes, segment 48f4h) match W1Army, the
   item (ds:217eh) and site (ds:7ec6h) records match W1ItemRecord and W1SiteRecord; the map words start at offset
   42h of segment 409dh. The selection globals run from ds:b2b6h: the hero far pointer, the eight slot far
   pointers at ds:b2bah, the graphics pointer the sweep reads as a ninth slot (ds:b2dah) and the leader at
   ds:b2e2h. The city selector 27ed:144c and the order execution 3257:04c6 are the original callees the live
   sweep reaches through its stand-ins (W1MarchCallees). */

#define ARMY_SEGMENT_P3C18 W1C_ARMY_SEG

W1C_CALLEE_HOOK(int16_t, w1c_select_city_p3c18,
                (int16_t side, int16_t mode, int16_t fly, int16_t x, int16_t y, int16_t *city))
W1C_CALLEE_HOOK(int16_t, w1c_execute_order_p3c18, (int16_t avoid))

typedef struct {
    uint8_t *selection, *group;
    W1Army *pool;
} W1MarchBlocksP3c18;

static W1SavedGame game_p3c18;
static W1ComputerContext context_p3c18;
static W1ComputerRules rules_p3c18;
static W1PlayerRules player_p3c18;
static W1MarchState state_p3c18;
static W1HeroRules heroes_p3c18;

static void put_army_p3c18(uint8_t *cell, const W1Army *pool, const W1Army *army)
{
    w1b_put(cell, 0, 0, (uint16_t)(army ? (army - pool) * 24 : 0));
    w1b_put(cell, 0, 2, army ? ARMY_SEGMENT_P3C18 : 0);
}

static W1Army *army_at_p3c18(const uint8_t *cell, W1Army *pool)
{
    uint16_t offset = w1b_word(cell, 0, 0), segment = w1b_word(cell, 0, 2);

    return offset == 0 && segment == 0 ? NULL : pool + offset / 24;
}

/* The selection as the original keeps it: hero ds:b2b6h, slots ds:b2bah, leader ds:b2e2h, group flag ds:377ch. */
static void put_selection_p3c18(const W1MarchBlocksP3c18 *b, const W1ArmyMarch *m)
{
    int i;

    put_army_p3c18(b->selection, b->pool, m->hero);
    for (i = 0; i < 8; ++i)
        put_army_p3c18(b->selection + 4 + 4 * i, b->pool, m->selected.slot[i]);
    put_army_p3c18(b->selection + W1C_ADDR(0x2c, 0x24), b->pool, m->selected.leader);
    w1b_put(b->group, 0, 0, (uint16_t)m->selected.group_active);
}

static int select_city_p3c18(void *context, int16_t side, int16_t mode, int16_t fly, int16_t x, int16_t y,
                             int16_t *city)
{
    (void)context;
    return W1C_CALL(w1c_select_city_p3c18)(side, mode, fly, x, y, city);
}

/* The order runs on the selection globals; what it leaves there (a destroyed leader) comes back. */
static int execute_p3c18(void *context, W1ArmyMarch *m, int16_t avoid)
{
    const W1MarchBlocksP3c18 *b = context;
    int16_t result;
    int i;

    put_selection_p3c18(b, m);
    result = W1C_CALL(w1c_execute_order_p3c18)(avoid);
    for (i = 0; i < 8; ++i)
        m->selected.slot[i] = army_at_p3c18(b->selection + 4 + 4 * i, b->pool);
    m->selected.leader = army_at_p3c18(b->selection + W1C_ADDR(0x2c, 0x24), b->pool);
    m->hero = army_at_p3c18(b->selection, b->pool);
    m->selected.group_active = (int16_t)w1b_word(b->group, 0, 0);
    return result;
}

/* 27ed:0a3e. Blocks: cities ds:4632h, side ds:7ea6h, high-water ds:acc8h, armies, map, upkeep ds:20beh, serials
   ds:6cc0h (the out-of-table site orders read city fields there), items, sites, Seer and Oracle words ds:2478h,
   war targets ds:cc74h, the cost and terrain-class tables ds:37b4h..3a33h, movement classes ds:4376h, city
   links ds:3f8ah, selection ds:b2b6h, group flag ds:377ch, group travel (count ds:ad5eh, moves ds:b716h, costs
   ds:cfa8h) and `pass_flags`, the byte at +12h of the ninth slot pointer (the spec points it at ds:b000h). */
uint16_t w1b_run_ai_marches(uint8_t *cities, const uint8_t *side, const uint8_t *high_water, uint8_t *armies,
                            uint8_t *tiles, uint8_t *upkeep, const uint8_t *serials, const uint8_t *items,
                            const uint8_t *sites, const uint8_t *seer, const uint8_t *war_targets,
                            const uint8_t *tables, const uint8_t *movement, const uint8_t *links,
                            uint8_t *selection, uint8_t *group, uint8_t *count, uint8_t *moves,
                            uint8_t *group_costs, const uint8_t *pass_flags)
{
    W1MarchBlocksP3c18 b;
    W1MarchCallees callees;
    W1SavedGame *g = &game_p3c18;
    W1Production *w = &g->production;
    W1ArmyMarch *m = &state_p3c18.march;
    uint32_t rng = 0;
    int16_t result;
    int i;

    b.selection = selection;
    b.group = group;
    b.pool = (W1Army *)(void *)armies;
    memcpy(w->cities, cities, sizeof w->cities);
    memcpy(w->serials, serials, sizeof w->serials);
    memcpy(g->inventory.items, items, sizeof g->inventory.items);
    memcpy(g->inventory.sites, sites, sizeof g->inventory.sites);
    memcpy(player_p3c18.costs, tables, sizeof player_p3c18.costs);
    memcpy(player_p3c18.terrain, tables + 0x180, sizeof player_p3c18.terrain);
    memcpy(player_p3c18.city_links, links, sizeof player_p3c18.city_links);
    memcpy(context_p3c18.movement, movement, sizeof context_p3c18.movement);
    for (i = 0; i < 8; ++i) {
        w->upkeep[i] = (int16_t)w1b_word(upkeep, 0, (uint16_t)(2 * i));
        g->diplomacy.war_target[i] = (int16_t)w1b_word(war_targets, 0, (uint16_t)(2 * i));
    }
    for (i = 0; i < 12; ++i)
        g->group_costs[i] = (int16_t)w1b_word(group_costs, 0, (uint16_t)(2 * i));
    g->group_count = (int16_t)w1b_word(count, 0, 0);
    g->group_moves = (int16_t)w1b_word(moves, 0, 0);
    g->seer_used = (int16_t)w1b_word(seer, 0, 0);
    g->oracle_used = (int16_t)w1b_word(seer, 0, 2);
    w->armies = b.pool;
    w->tiles = (uint16_t *)(void *)(tiles + 0x42);
    w->high_water = (int16_t)w1b_word(high_water, 0, 0);
    w->player = (int16_t)w1b_word(side, 0, 0);
    memset(&state_p3c18, 0, sizeof state_p3c18);
    callees.select_city = select_city_p3c18;
    callees.execute = execute_p3c18;
    callees.context = &b;
    m->callees = &callees;
    m->first_pass_flags = pass_flags[0];
    m->hero = army_at_p3c18(selection, b.pool);
    for (i = 0; i < 8; ++i)
        m->selected.slot[i] = army_at_p3c18(selection + 4 + 4 * i, b.pool);
    m->selected.leader = army_at_p3c18(selection + W1C_ADDR(0x2c, 0x24), b.pool);
    m->selected.group_active = (int16_t)w1b_word(group, 0, 0);
    result = (int16_t)w1_run_ai_marches(W1C_GAME_EDITION, g, &heroes_p3c18, NULL, &context_p3c18, &rules_p3c18,
                                        &player_p3c18, &state_p3c18, NULL, &rng);
    memcpy(cities, w->cities, sizeof w->cities);
    for (i = 0; i < 8; ++i)
        w1b_put(upkeep, 0, (uint16_t)(2 * i), (uint16_t)w->upkeep[i]);
    for (i = 0; i < 12; ++i)
        w1b_put(group_costs, 0, (uint16_t)(2 * i), (uint16_t)g->group_costs[i]);
    w1b_put(count, 0, 0, (uint16_t)g->group_count);
    w1b_put(moves, 0, 0, (uint16_t)g->group_moves);
    put_selection_p3c18(&b, m);
    m->callees = NULL;
    return (uint16_t)result;
}
