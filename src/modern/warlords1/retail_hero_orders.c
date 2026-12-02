#include "retail_hero_orders.h"
#include "army_dispatch.h"
#include "warlords1.h"

static int on_city(const W1ProductionCity *c, int x, int y)
{
    return (x == c->x || x == c->x + 1) && (y == c->y || y == c->y + 1);
}

void w1_begin_retail_hero_orders(W1SavedGame *g, W1ComputerContext *ai, uint32_t *rng)
{
    const int side = g->production.player, rival = g->diplomacy.war_target[side];
    if (g->difficulty[side] == 3 && (unsigned)rival < 8 && g->diplomacy.human[rival] == 1) {
        for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
            W1ProductionCity *c = &g->production.cities[i];
            /* Neutral owner 15 indexes the neighboring difficulty[7] word in DOS. */
            int human = c->owner == 15 ? g->difficulty[7] : g->diplomacy.human[c->owner];
            if (c->owner == side || (c->reserved82 == side && human != 1)) c->reserved82 = 15;
        }
    }
    if (ai->preferences[side].use_alternate == UINT8_MAX)
        ai->preferences[side].use_alternate = (uint8_t)w1_dice(rng,1,2,-1);
}

void w1_order_flying_escorts(const W1StrategyMap *map, int16_t side, int16_t slot, int16_t destination)
{
    const W1Army *hero = &map->armies[slot];
    if (hero->flags & 0x80u) return;
    for (int i = map->army_count - 1; i >= 0; --i) {
        W1Army *u = &map->armies[i];
        if (u->owner == side && u->x == hero->x && u->y == hero->y &&
            (u->type == 15 || map->movement_classes[u->type] == 5)) u->destination_x = destination;
    }
}

static void refresh_item_locations(W1ComputerContext *ai)
{
    for (int i = 0; i < W1_MAGIC_ITEMS; ++i) ai->items[i].state = ai->map.inventory->items[i].location;
}

static int carried_items(const W1StrategyMap *map, const W1Army *hero)
{
    w1_build_object_list(map->inventory,W1_CARRIED_ITEMS,0,0,map->armies,map->army_count,hero);
    return map->inventory->list.count;
}

static void share_city_items(W1SavedGame *g, W1ComputerContext *ai, int16_t slot, int16_t city)
{
    W1Production *w = &g->production;
    const W1Army *hero = &w->armies[slot];
    for (int i = 0; i < W1_MAGIC_ITEMS; ++i) {
        W1ItemRecord *item = &g->inventory.items[i];
        if (item->location == W1_ITEM_ON_GROUND && on_city(&w->cities[city],item->x,item->y)) {
            item->location = W1_ITEM_CARRIED;
            item->carrier_slot = slot;
        }
    }
    refresh_item_locations(ai);
    int count = carried_items(&ai->map,hero);
    if (count <= 2) return;
    /* The two original scans collect other heroes in descending order and
     * offer spare items in reverse, up to two per hero on the same tile. */
    int16_t recipients[8], held[8], n = 0;
    for (int i = w->high_water - 1; i >= 0; --i) {
        W1Army *other = &w->armies[i];
        if (i == slot || other->owner != w->player || other->type != 15 ||
            hero->x != other->x || hero->y != other->y || n == 8) continue;
        recipients[n] = (int16_t)i;
        held[n++] = (int16_t)carried_items(&ai->map,other);
    }
    carried_items(&ai->map,hero); /* DOS leaves this list visible, even after the transfers. */
    int item_number = 0;
    for (int j = n - 1; j >= 0 && count > 2; --j) {
        while (held[j] < 2 && count > 2 && item_number < W1_MAGIC_ITEMS) {
            W1ItemRecord *item = &g->inventory.items[item_number++];
            if (item->location != W1_ITEM_CARRIED || item->carrier_slot != slot) continue;
            item->carrier_slot = recipients[j];
            ++held[j];
            --count;
        }
    }
}

int w1_rally_hero_escort(W1SavedGame *g, W1ComputerContext *ai, int16_t slot,
                         int16_t city, int16_t heroes, uint32_t *rng)
{
    W1Production *w = &g->production;
    const W1ProductionCity *home = &w->cities[city];
    const W1Army *hero = &w->armies[slot];
    if (home->ai_target_city != -1) return 0;
    int incoming = 0, escort = 0, ordinary_fliers = 0;
    for (int i = w->high_water - 1; i >= 0; --i) {
        const W1Army *u = &w->armies[i];
        if (u->owner != w->player || ai->movement[u->type] != 5) continue;
        if (u->destination_x == city || ((u->x == home->x || hero->x + 1 == home->x) &&
            (u->y == home->y || hero->y + 1 == home->y))) incoming = 1;
        if (!(u->flags & 0x40u) && u->destination_x == -1 && u->x == hero->x && u->y == hero->y) {
            escort = 1;
            if (u->type < 10) ++ordinary_fliers;
        }
    }
    int best = 10000;
    int16_t target = -1;
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        const W1ProductionCity *c = &w->cities[i];
        if (c->owner != w->player || c->ai_target_city == -1) continue;
        /* 0cbe adds the island word before branching: every nonzero sum
         * scores exactly 20, so equal candidates retain the earlier city. */
        int distance = w1_lords_distance(home->x,home->y,c->x,c->y);
        int score = (uint16_t)(distance + (uint16_t)c->preferred_units[0]) ? 20 : 0;
        if (score < best) { best = score; target = (int16_t)i; }
    }
    if (target == -1) return 0;
    if (!escort) {
        if (incoming) return 0;
        best = 10000;
        int source = -1;
        for (int i = 0; i < W1_CITY_COUNT; ++i) {
            const W1ProductionCity *c = &w->cities[i];
            if (c->owner != w->player || c->ai_target_city == -1 ||
                ai->movement[c->preferred_units[1]] != 5) continue;
            int distance = w1_lords_distance(home->x,home->y,c->x,c->y);
            if (distance < best) { best = distance; source = i; }
        }
        if (source < 0) return 0;
        const W1ProductionCity *c = &w->cities[source];
        for (int i = w->high_water - 1; i >= 0; --i) {
            W1Army *u = &w->armies[i];
            if (u->owner == w->player && !(u->flags & 0x40u) && u->destination_x == -1 &&
                ai->movement[u->type] == 5 && u->x == c->x && u->y == c->y) {
                u->destination_x = city;
                break;
            }
        }
        return 0;
    }
    if (home->preferred_units[2] < ordinary_fliers + 2) return 1;
    int16_t order = -1, distance, index;
    if (!carried_items(&ai->map,hero)) {
        if (w1_select_ai_item(ai->items,hero->x,hero->y,1,&distance,&index) && distance < 40)
            order = (int16_t)(200 + index);
        else if (w1_select_ai_ruin(ai->ruins,ai->targets.preferences,g->seer_used,g->oracle_used,
                                  hero->x,hero->y,0,rng,&distance,&index) && distance < 40)
            order = (int16_t)(100 + index);
    }
    if (order == -1) {
        if (g->surrender_offered || heroes > 5 || w1_dice(rng,1,100,0) > 95) {
            best = 10000;
            for (int i = 0; i < W1_CITY_COUNT; ++i) {
                if (w->cities[i].owner != g->diplomacy.war_target[w->player]) continue;
                int16_t troops;
                int strength = w1_city_region_strength(&ai->map,(int16_t)i,&troops,1);
                if (strength < best) { best = strength; target = (int16_t)i; }
            }
        }
        order = target;
    }
    w1_order_flying_escorts(&ai->map,w->player,slot,order);
    return 1;
}

void w1_support_city_assault(W1SavedGame *g, W1ComputerContext *ai, int16_t slot, int16_t city,
                            int special, int16_t heroes, uint32_t *rng)
{
    W1Production *w = &g->production;
    W1Army *u = &w->armies[slot];
    W1ProductionCity *home = &w->cities[city];
    int flies = ai->movement[u->type] == 5;
    if (home->preferred_units[2] <= 2 ||
        (home->ai_target_city != -1 && !(home->preferred_units[0] && special && !flies))) return;
    int16_t neighbors[W1_CITY_LINKS], count, target = -1;
    w1_list_city_neighbors(ai->ai.city_links[city],neighbors,&count);
    int connected = !home->preferred_units[0] || flies;
    /* 09b6..09d2 reads the source count and source list a second time,
     * although 09ae has just filled a different list with the neighbor's links. */
    for (int j = 0; !connected && j < count; ++j) connected = neighbors[j] == city;
    if (connected) {
        for (int j = 0; j < count; ++j) {
            const W1ProductionCity *c = &w->cities[neighbors[j]];
            if (c->owner == w->player && c->ai_target_city != -1 &&
                (!c->preferred_units[0] || !special || flies)) { target = neighbors[j]; break; }
        }
    }
    if (target != -1) u->destination_x = target;
    else if (!special) w1_rally_hero_escort(g,ai,slot,city,heroes,rng);
}

int w1_plan_retail_hero_order(W1SavedGame *g, W1ComputerContext *ai, int16_t slot, int16_t city,
                              int16_t heroes, uint32_t *rng)
{
    W1Production *w = &g->production;
    W1Army *hero = &w->armies[slot];
    int side = w->player;
    if (city != -1) share_city_items(g,ai,slot,city);
    if (hero->destination_x != -1) return 0;
    if (hero->secondary_flags & 8u) {
        hero->secondary_flags &= (uint8_t)~8u;
        w1_assign_hero_errand(&ai->map,&ai->targets,hero,(uint8_t)side,g->difficulty[side],
                              g->diplomacy.war_target[side],g->diplomacy.human,rng);
        return 0;
    }
    int16_t distance, index;
    if (g->turn < 15 && w1_select_ai_ruin(ai->ruins,ai->targets.preferences,g->seer_used,g->oracle_used,
                                         hero->x,hero->y,1,rng,&distance,&index)) {
        hero->destination_x = (int16_t)(100 + index);
        w1_order_flying_escorts(&ai->map,w->player,slot,hero->destination_x);
        return 1;
    }
    if (city != -1) w1_support_city_assault(g,ai,slot,city,0,heroes,rng);
    else if (!w1_assign_warlord_strike(&ai->map,hero,(uint8_t)side,g->difficulty[side],
                                      g->diplomacy.war_target[side],g->diplomacy.human,rng)) {
        int16_t target = -1;
        if (w1_select_ai_city(W1_RETAIL_210,&ai->ai,w->player,1,0,hero->x,hero->y,&target) ||
            w1_select_ai_city(W1_RETAIL_210,&ai->ai,w->player,0,0,hero->x,hero->y,&target))
            w1_order_flying_escorts(&ai->map,w->player,slot,target);
    }
    return 0;
}

int w1_plan_retail_special_army(W1SavedGame *g, W1ComputerContext *ai, int16_t slot, int16_t city,
                                int16_t heroes, uint32_t *rng)
{
    W1Production *w = &g->production;
    W1Army *u = &w->armies[slot];
    if (u->destination_x != -1) return 0;
    if (city != -1) {
        w1_support_city_assault(g,ai,slot,city,1,heroes,rng);
        return 0;
    }
    /* Its local at BP-2 aliases the far CRT stack probe's return CS,
     * outside the 80-city range when passed to the city selector. */
    int16_t target = -1;
    if (!w1_select_ai_city(W1_RETAIL_210,&ai->ai,w->player,0,ai->movement[u->type] == 5,u->x,u->y,&target)) return 0;
    u->flags |= 0x80u;
    u->destination_x = target;
    return 1;
}

int w1_plan_retail_special_orders(W1SavedGame *g, W1ComputerContext *ai, W1RetailHeroPhase *phase,
                                 const W1FirstTurnOrders *opening, const W1DemoOrderMemory *memory, uint32_t *rng)
{
    W1Production *w = &g->production;
    if (!phase->active) {
        if (g->turn == 1 && !opening) {
            for (int i = 0; i < w->high_water; ++i) {
                const W1Army *u = &w->armies[i];
                if (u->owner == w->player && u->x != -1 && u->type >= 10 && !(u->flags & 0x40u)) return -1;
            }
        }
        w1_begin_retail_hero_orders(g,ai,rng);
        phase->remaining = w->high_water;
        phase->heroes = 0;
        for (int i = 0; i < w->high_water; ++i)
            if (w->armies[i].owner == w->player && w->armies[i].type == 15) ++phase->heroes;
        phase->active = 1;
        phase->picked_up = 0;
    }
    while (phase->remaining) {
        int16_t i = (int16_t)(phase->remaining - 1);
        W1Army *u = &w->armies[i];
        if (u->owner == w->player && u->x != -1 && u->type >= 10 && !(u->flags & 0x40u)) {
            if (!phase->picked_up) {
                if (g->turn == 1) {
                    int choice = w1_dice(rng,1,4,-1);
                    int first = opening->destination[w->player][choice];
                    if (first) {
                        u->destination_x = (int16_t)(first - 1);
                        if (w1_dice(rng,1,4,0) <= opening->chance[w->player][choice]) u->flags |= 0x80u;
                        phase->active = 0;
                        return 0;
                    }
                }
                if (u->type == 15) {
                    w1_pick_up_tile_items(&g->inventory,w->armies,w->high_water,u->x,u->y);
                    refresh_item_locations(ai);
                }
                phase->picked_up = 1;
            }
            int expired = w1_retail_march_order_expired(g,&ai->ai,u->destination_x,memory);
            if (expired < 0) return -1;
            if (expired) u->destination_x = -1;
            int16_t city = W1_CITY_COUNT - 1;
            while (city >= 0 && !on_city(&w->cities[city],u->x,u->y)) --city;
            phase->current_city = city;
            if (u->type == 15) w1_plan_retail_hero_order(g,ai,i,city,phase->heroes,rng);
            else w1_plan_retail_special_army(g,ai,i,city,phase->heroes,rng);
        }
        --phase->remaining;
        phase->picked_up = 0;
    }
    phase->active = 0;
    return 1;
}
