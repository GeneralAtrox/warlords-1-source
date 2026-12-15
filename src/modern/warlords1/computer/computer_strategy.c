#include "computer_strategy.h"
#include "scenario_extensions.h"
#include <stdlib.h>
#include <string.h>

int w1_read_computer_rules(FILE *file, W1ComputerRules *rules)
{
    return w1_read_scenario_extension(file, "W1AIDATA", rules, sizeof *rules);
}

void w1_open_computer_context(W1ComputerContext *c, const W1ComputerRules *r,
                              const W1PlayerRules *p)
{
    memset(c, 0, sizeof *c);
    memcpy(c->movement, p->movement, sizeof c->movement);
    memcpy(c->bonuses, p->defense_bonus, sizeof p->defense_bonus);
    memcpy(c->bonuses+11, p->hero_bonus, sizeof p->hero_bonus);
    for (int side = 0; side < 8; ++side) {
        W1RuinPreferences *pref = &c->preferences[side];
        pref->use_alternate = r->preferences[side];
        for (int table = 0; table < 2; ++table)
            memcpy(pref->ranked_sites[table], r->ranks[table][side], W1_RUIN_RANKS);
    }
}

void w1_refresh_computer_context(W1ComputerContext *c, const W1ComputerRules *rules,
                                 const W1PlayerRules *p, W1SavedGame *g)
{
    W1Production *w = &g->production;
    int side = w->player;
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        const W1ProductionCity *city = &w->cities[i];
        c->cities[i].x = city->x;
        c->cities[i].y = city->y;
        c->cities[i].owner = (uint8_t)city->owner;
        c->defense[i] = city->defense;
        c->orders[i] = city->ai_target_city;
    }
    for (int i = 0; i < W1_RUIN_COUNT; ++i) {
        const W1SiteRecord *s = &g->inventory.sites[i];
        W1Ruin *ruin = &c->ruins[i];
        ruin->x = s->x;
        ruin->y = s->y;
        ruin->type = s->type;
        ruin->explored = (w->tiles[(long)s->y * W1_MAP_WIDTH + s->x] & 0x8000u) != 0;
    }
    for (int i = 0; i < W1_MAGIC_ITEMS; ++i) {
        const W1ItemRecord *a = &g->inventory.items[i];
        int16_t terrain = 0;
        if (a->location == W1_ITEM_ON_GROUND && (unsigned)a->x < W1_MAP_WIDTH &&
            (unsigned)a->y < W1_MAP_HEIGHT)
            terrain = p->terrain[w->tiles[(long)a->y * W1_MAP_WIDTH + a->x] & 127u];
        W1MagicItem *item = &c->items[i];
        item->x = a->x;
        item->y = a->y;
        item->terrain_class = terrain;
        item->value = a->value;
        item->state = a->location;
    }
    c->map.cities = c->cities;
    c->map.defense_levels = c->defense;
    c->map.armies = w->armies;
    c->map.army_count = w->high_water;
    c->map.movement_classes = c->movement;
    c->map.defense_bonuses = c->bonuses;
    c->map.hero_bonuses = c->bonuses+11;
    c->map.inventory = &g->inventory;
    c->targets.ruins = c->ruins;
    c->targets.preferences = &c->preferences[side];
    c->targets.items = c->items;
    c->targets.seer_used = g->seer_used;
    c->targets.oracle_used = g->oracle_used;
    c->ai.map = &c->map;
    c->ai.exploration = &c->targets;
    c->ai.tiles = w->tiles;
    c->ai.terrain_classes = p->terrain;
    c->ai.human = g->diplomacy.human;
    c->ai.war_targets = g->diplomacy.war_target;
    c->ai.city_links = p->city_links;
    c->ai.city_orders = c->orders;
    c->ai.restricted_cities = rules->restricted;
    c->ai.player = (int16_t)side;
    c->ai.difficulty = g->difficulty[side];
    c->ai.avoid_computer_opponents = g->surrender_offered;
    c->ai.out_of_city_order = rules->outside_order;
}

static int truce_with_rival(W1Edition edition, const W1SavedGame *g, int side, int rival,
                            int *leader, int *living)
{
    int human = 0, max_cities = 0;
    *leader = -1;
    *living = 0;
    if ((unsigned)rival >= 8 || g->difficulty[side] != 3 || g->difficulty[rival] != 3 ||
        g->diplomacy.human[rival] == 1) return 0;
    for (int i = 7; i >= 0; --i) {
        if (g->alive[i]) {
            ++*living;
            if (g->diplomacy.human[i] == 1) human = 1;
        }
        if ((edition == W1_DEMO_102 ? i != side : g->alive[i] != 0) &&
            max_cities < g->city_counts[i]) {
            max_cities = g->city_counts[i];
            *leader = i;
        }
    }
    int a = g->city_counts[side], b = g->city_counts[rival];
    if (abs(a-b) >= 6) return 0;
    if (edition == W1_DEMO_102)
        return *living > 2 && a != max_cities && max_cities > 24 && a > 4 && b > 4 &&
            (human || (!g->player_records[side].aggressor && !g->player_records[rival].aggressor));
    return a > 9 && b > 9 && *leader >= 0 && *leader != side && *leader != rival &&
        g->diplomacy.war_target[rival] == side && !g->player_records[side].reserved10[4] &&
        abs(a-max_cities) > 4 && abs(b-max_cities) > 4;
}

/* A demo truce uses the city owner byte even for a site order. Orders
 * 100..114 land in the live city production serial numbers at DS:612a. */
static int demo_truce_order_owner(const W1Production *world, int16_t order, const uint8_t *data)
{
    uint16_t offset = (uint16_t)(0x3aa9u + 100u * (uint16_t)order);
    if (data) return data[offset];
    if (offset >= 0x612au && offset - 0x612au < sizeof(world->serials))
        return ((const uint8_t *)world->serials)[offset - 0x612au];
    /* Order 115 reads a zero byte in the city UI's linked label at DS:6792.
     * Orders 117 and 118 read the high bytes of picture
     * coordinates. Orders 119 and 120 read a message terminator and padding.
     * The two other bytes are printable characters, outside the side range. */
    /* Order 122 reads the high byte of the raze picture's parent descriptor.
     * This independently loaded picture has no parent. */
    if (order >= 115 && order <= 122)
        return order == 116 || order == 121 ? 15 : 0;
    /* These ruin orders index fixed library and encounter text. */
    if (order >= 123 && order <= 139)
        return order == 129 ? 0 : 15;
    /* The first five item orders reach the DOS runtime's error messages
     * and their identifiers. Only the identifier at DS:892d is a side. */
    if (order >= 200 && order <= 204)
        return order == 201 ? 1 : 15;
    /* The demo's EGA startup leaves these bytes zero: one beside the save
     * dialog buffer and eight in the unused packed-display font table. */
    if (order >= 205 && order < 200 + W1_MAGIC_ITEMS)
        return 0;
    return -1;
}

static void cancel_rival_orders(W1Edition edition, W1SavedGame *g, int side, int rival,
                                const uint8_t *demo_data)
{
    W1Production *w = &g->production;
    for (int i = W1_CITY_COUNT-1; i >= 0; --i) {
        W1ProductionCity *city = &w->cities[i];
        int other = city->owner == side ? rival : side;
        if (city->owner != side && city->owner != rival) continue;
        if (edition == W1_RETAIL_210 && city->reserved82 == other) city->reserved82 = 15;
        int target = city->ai_target_city;
        if ((unsigned)target >= W1_CITY_COUNT || w->cities[target].owner != other) continue;
        city->ai_target_city = -1;
        /* A vector referencing this city's coordinates cancels this city's own flag. */
        for (int j = 0; j < W1_CITY_COUNT; ++j)
            if (w->cities[j].vector_x == city->x && w->cities[j].vector_y == city->y) {
                city->vector_enabled = 0;
                break;
            }
    }
    for (int i = w->high_water-1; i >= 0; --i) {
        W1Army *a = &w->armies[i];
        int order = a->destination_x;
        if ((a->owner != side && a->owner != rival) || a->x == -1 || order == -1) continue;
        int owner;
        if ((unsigned)order < W1_CITY_COUNT) owner = w->cities[order].owner;
        else if (edition == W1_DEMO_102)
            owner = demo_truce_order_owner(w, (int16_t)order, demo_data);
        else continue;
        if (owner != (a->owner == side ? rival : side)) continue;
        if (edition == W1_RETAIL_210) a->destination_x = a->destination_y;
        else if (a->type == 15) a->destination_x = -1;
        else w1_release_army_slot(a, w->upkeep);
    }
}

int w1_consider_ai_truce(W1Edition edition, W1SavedGame *g, const W1ComputerRules *rules,
                        const uint8_t *demo_data, uint32_t *rng)
{
    uint32_t next = *rng;
    int side = g->production.player, rival = g->diplomacy.war_target[side], leader, living;
    if (w1_dice(&next, 1, 4, -1) != 0 || !truce_with_rival(edition, g, side, rival, &leader, &living)) {
        *rng = next;
        return 0;
    }
    if (edition == W1_DEMO_102 && !demo_data)
        for (int i = 0; i < g->production.high_water; ++i) {
            W1Army *a = &g->production.armies[i];
            if ((a->owner == side || a->owner == rival) && a->x != -1 && a->destination_x != -1 &&
                (unsigned)a->destination_x >= W1_CITY_COUNT &&
                demo_truce_order_owner(&g->production, a->destination_x, NULL) < 0) return -1;
        }
    *rng = next;
    if (edition == W1_RETAIL_210) ++g->player_records[side].reserved10[4];
    for (int n = 0; n < 2; ++n) {
        int who = n ? rival : side;
        int16_t *hostility = g->diplomacy.hostility[who];
        if (edition == W1_RETAIL_210) {
            hostility[n ? side : rival] = 0;
            hostility[leader] = (int16_t)((uint16_t)hostility[leader] + 10u);
        } else {
            int16_t bonus = rules->peace_hostility[living];
            for (int j = 0; j < 8; ++j) {
                int16_t sum = (int16_t)((uint16_t)hostility[j] + (uint16_t)bonus);
                hostility[j] = j == side || j == rival ? 0 : sum < bonus ? bonus : sum;
            }
        }
    }
    cancel_rival_orders(edition, g, side, rival, demo_data);
    g->diplomacy.war_target[side] = g->diplomacy.war_target[rival] = -1;
    return 1;
}

int w1_prepare_ai_strategy(W1Edition edition, W1SavedGame *g, W1ComputerContext *context,
                           const W1ComputerRules *rules, const uint8_t *demo_data, uint32_t *rng)
{
    int side = g->production.player;
    W1SavedPlayer *p = &g->player_records[side];
    if (w1_consider_ai_truce(edition, g, rules, demo_data, rng) < 0) return 0;
    if (edition == W1_RETAIL_210) {
        if (side & 1) p->reserved10[2] = 1;
        memcpy(context->movement, rules->movement[g->difficulty[side] == 3], sizeof context->movement);
    }
    int any_aggressor = 0, living = 0;
    for (int i = 0; i < 8; ++i) {
        living += g->alive[i];
        if (g->alive[i] && g->player_records[i].aggressor && !g->diplomacy.human[i]) any_aggressor = 1;
    }
    if (!any_aggressor) {
        if (edition == W1_RETAIL_210) context->first_march_city = (int16_t)*rng;
        int selected = w1_dice(rng, 1, 8, -1);
        if (selected < 8) g->player_records[selected].aggressor = 1;
        else {
            /* A maximum CRT roll addresses the word just after the eight records. */
            g->inventory.items[0].name[4] = 1;
            g->inventory.items[0].name[5] = 0;
        }
    }
    if (living < 2)
        for (int i = 0; i < 8; ++i) g->diplomacy.human[i] = 1;
    int16_t *reserve = &p->reserved10[3];
    if (g->city_counts[side] > 3 && p->gold < 500) {
        int heroes = 0;
        for (int i = 0; i < g->production.high_water && heroes < 2; ++i) {
            const W1Army *army = &g->production.armies[i];
            if (army->owner == side && army->type == 15) ++heroes;
        }
        /* DOS rolls even when there are no heroes or the reserve is already full.
         * As in the aggressor roll, 39E5:2C9E pushes the low seed word over
         * the march local before the CRT advances the generator. */
        if (heroes < 2) {
            if (edition == W1_RETAIL_210) context->first_march_city = (int16_t)*rng;
            if ((w1_dice(rng, 1, 8, -1) == 0 || !heroes) && *reserve < 3) ++*reserve;
        }
    }
    if (p->gold > 1000) *reserve = 0;
    if ((unsigned)*reserve <= 3 && p->gold < rules->reserve_gold[*reserve] &&
        g->income[side] < (int16_t)((uint16_t)g->production.upkeep[side] + 20u) && *reserve < 3)
        ++*reserve;
    return 1;
}

enum W1TurnPhase w1_start_computer_orders(W1TurnController *t, W1ComputerContext *c,
                                         const W1ComputerRules *rules, const W1PlayerRules *player_rules,
                                         const W1DemoOrderMemory *memory)
{
    W1SavedGame *g = t->game;
    if (!w1_city_ai_indices_valid(t->edition,g)) return t->phase;
    if (t->phase == W1_TURN_COMPUTER) {
        w1_refresh_computer_context(c, rules, player_rules, g);
        if (w1_begin_computer_strategy(t, &c->ai) != W1_TURN_COMPUTER_STRATEGY) return t->phase;
    }
    if (t->phase == W1_TURN_COMPUTER_STRATEGY) {
        /* 2CAD:0006's one-die hero offer leaves the die count (1B90:005C)
         * where the first march takes its previous city. Creating a hero
         * overwrites it with a non-city pointer (2CAD:05C8). */
        if (t->edition == W1_RETAIL_210) c->first_march_city = t->offer.price ? 1 : -1;
        if (!w1_prepare_ai_strategy(t->edition, g, c, rules, memory ? memory->data_segment : NULL, t->rng))
            return t->phase;
        t->phase = W1_TURN_COMPUTER_HERO_ORDERS;
    }
    if (t->phase != W1_TURN_COMPUTER_HERO_ORDERS) return t->phase;
    w1_refresh_computer_context(c, rules, player_rules, g);
    if (t->edition == W1_DEMO_102 && g->difficulty[g->production.player] != 0) {
        int16_t types[W1_CITY_COUNT], current_city = -1;
        for (int i = 0; i < W1_CITY_COUNT; ++i)
            types[i] = g->production.cities[i].preferred_units[1];
        if (w1_demo_plan_special_and_hero_orders(&c->ai, memory, types, &c->preferences[g->production.player],
                                                 &current_city, g->turn, t->rng) < 0) return t->phase;
    }
    return t->phase = W1_TURN_COMPUTER_ARMIES;
}
