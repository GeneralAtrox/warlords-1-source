#include "hero_ai.h"
#include "warlords1.h"

static int in_city(const W1City *city, int16_t x, int16_t y)
{
    return x >= city->x && x <= city->x + 1 && y >= city->y && y <= city->y + 1;
}

int16_t w1_select_ai_city(W1Edition edition, const W1DemoHeroAI *ai, int16_t side, int16_t mode,
                          int fly, int16_t x, int16_t y, int16_t *selected)
{
    const W1StrategyMap *map = ai->map;
    if (!fly && x < 20 && y < 26) {
        if (edition == W1_DEMO_102) return 0;
        *selected = 6;
        return 1;
    }
    if (mode == 2) {
        for (int i = map->army_count - 1; i >= 0; --i) {
            const W1Army *unit = &map->armies[i];
            if (unit->owner == side) continue;
            int16_t dx = (int16_t)((uint16_t)unit->x - (uint16_t)x);
            int16_t dy = (int16_t)((uint16_t)unit->y - (uint16_t)y);
            int16_t distance = (int16_t)((uint16_t)w1_ms_abs(dx) + (uint16_t)w1_ms_abs(dy));
            if (distance < 12) return 0;
        }
    }
    int16_t neighbors[W1_CITY_LINKS], neighbor_count = 0;
    if (*selected >= 0 && *selected < W1_CITY_COUNT)
        w1_list_city_neighbors(ai->city_links[*selected], neighbors, &neighbor_count);
    int16_t best = -1, best_score = 0;
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        const W1City *city = &map->cities[i];
        if (!fly && (i == 2 || i == 6 || i == 10)) continue;
        if ((mode == 1 && city->owner != ai->player) ||
            ((mode == 0 || mode == 2) && city->owner == ai->player)) continue;
        if (w1_is_city_razed(city, ai->tiles, ai->terrain_classes)) continue;
        if (ai->avoid_computer_opponents && mode != 1 && city->owner != 15 && ai->human[city->owner] != 1)
            continue;
        int16_t distance = w1_lords_distance(x, y, city->x, city->y);
        if (!fly && distance > (edition == W1_DEMO_102 ? 40 : 20)) continue;
        int16_t garrison;
        if (edition == W1_DEMO_102) {
            int16_t defense = map->defense_bonuses[map->defense_levels[i]];
            garrison = w1_demo_garrison_strength(city, defense, map->armies, map->army_count);
        } else {
            int16_t count;
            garrison = w1_city_region_strength(map, (int16_t)i, &count, 1);
        }
        int32_t score = 300L - distance / 4 - garrison;
        int neighbor = 0;
        for (int j = 0; j < neighbor_count; ++j)
            if (neighbors[j] == i) { neighbor = 1; break; }
        if (neighbor) score += 10;
        else if (!fly) {
            for (int j = 0; j < 7; ++j)
                if (ai->restricted_cities[j] - 1 == i) score -= 50;
        }
        if ((int8_t)ai->war_targets[side] == (int8_t)city->owner) score += 15;
        if (city->owner == 15)
            score += !fly || (x < 20 && y < 26) ? 10 : -150;
        uint16_t word = (uint16_t)score;
        int16_t candidate = (int16_t)(word <= INT16_MAX ? (int32_t)word : (int32_t)word - 65536);
        if (candidate > best_score) {
            best = (int16_t)i;
            best_score = candidate;
        }
    }
    if (best < 0) return 0;
    *selected = best;
    return 1;
}

int16_t w1_demo_select_ai_city(const W1DemoHeroAI *ai, int16_t side, int16_t mode, int fly,
                               int16_t x, int16_t y, int16_t *selected)
{
    return w1_select_ai_city(W1_DEMO_102, ai, side, mode, fly, x, y, selected);
}

static int16_t select_ruin(const W1DemoHeroAI *ai, const W1Army *hero, int preferred,
                           uint32_t *rng, int16_t *distance, int16_t *index)
{
    const W1ExplorationTargets *e = ai->exploration;
    return w1_select_ai_ruin(e->ruins, e->preferences, e->seer_used, e->oracle_used,
                             hero->x, hero->y, preferred, rng, distance, index);
}

int16_t w1_demo_assign_hero_errand(const W1DemoHeroAI *ai, W1Army *hero, uint32_t *rng)
{
    const W1StrategyMap *map = ai->map;
    int16_t escorts[8], count = 0, dragon = 0;
    for (int i = map->army_count - 1; i >= 0; --i) {
        const W1Army *unit = &map->armies[i];
        if (unit->owner == ai->player && unit->x != -1 && unit->x == hero->x && unit->y == hero->y &&
            unit->type >= 10 && unit->type != 15) {
            if (count < 8) escorts[count++] = (int16_t)i;
            if (unit->type == 12) dragon = 1;
        }
    }
    if (!dragon && hero->x < 19 && hero->y < 25) return 0;
    int16_t order = -1, distance, index;
    if (ai->difficulty) {
        if (select_ruin(ai, hero, 0, rng, &distance, &index) && distance < (dragon ? 50 : 15)) {
            order = (int16_t)(100 + index);
        } else {
            W1MagicItem items[W1_MAGIC_ITEMS];
            for (int i = 0; i < W1_MAGIC_ITEMS; ++i) {
                const W1ItemRecord *item = &map->inventory->items[i];
                items[i].x = item->x;
                items[i].y = item->y;
                items[i].value = item->value;
                items[i].state = item->location;
                items[i].terrain_class = item->location == W1_ITEM_ON_GROUND
                    ? ai->terrain_classes[ai->tiles[item->y * W1_MAP_WIDTH + item->x] & 127u] : 0;
            }
            if (w1_select_ai_item(items, hero->x, hero->y, dragon, &distance, &index) &&
                distance < (dragon ? 50 : 30))
                order = (int16_t)(200 + index);
        }
    }
    if (order != -1) {
        hero->secondary_flags |= 8;
    } else if (w1_demo_select_ai_city(ai, ai->player, 0, dragon, hero->x, hero->y, &order)) {
        int i = W1_CITY_COUNT - 1;
        while (i >= 0 && !in_city(&map->cities[i], hero->x, hero->y)) --i;
        if ((i >= 0 ? ai->city_orders[i] : ai->out_of_city_order) != -1) order = -1;
    }
    if (order != -1) {
        for (int i = 0; i < count; ++i) map->armies[escorts[i]].destination_x = order;
        hero->destination_x = order;
    }
    return 1;
}

int16_t w1_demo_plan_hero_turn(const W1DemoHeroAI *ai, int16_t slot, int16_t city,
                               int16_t turn, uint32_t *rng)
{
    const W1StrategyMap *map = ai->map;
    W1Army *hero = &map->armies[slot];
    if (city != -1) {
        for (int i = 0; i < W1_MAGIC_ITEMS; ++i) {
            W1ItemRecord *item = &map->inventory->items[i];
            if (item->location == W1_ITEM_ON_GROUND && in_city(&map->cities[city], item->x, item->y)) {
                item->location = W1_ITEM_CARRIED;
                item->carrier_slot = slot;
            }
        }
    }
    if (hero->destination_x != -1) return 0;
    if (hero->secondary_flags & 8u) {
        hero->secondary_flags &= (uint8_t)~8u;
        w1_demo_assign_hero_errand(ai, hero, rng);
        return 0;
    }
    int16_t distance, index;
    if (turn < 15 && select_ruin(ai, hero, 1, rng, &distance, &index)) {
        hero->destination_x = (int16_t)(100 + index);
        return 1;
    }
    if (city == -1) {
        /* At BF9C the CRT's far stack-allocation call leaves its caller CS in
         * [BP-2]. A DOS load segment is outside the 80-city neighbor table. */
        int16_t target = -1;
        if (w1_demo_select_ai_city(ai, ai->player, 1, 0, hero->x, hero->y, &target))
            hero->destination_x = target;
    } else if (ai->city_orders[city] == -1) {
        int16_t neighbors[W1_CITY_LINKS], count;
        w1_list_city_neighbors(ai->city_links[city], neighbors, &count);
        for (int i = count - 1; i >= 0; --i) {
            int neighbor = neighbors[i];
            if (map->cities[neighbor].owner == ai->player && ai->city_orders[neighbor] != -1) {
                hero->destination_x = (int16_t)neighbor;
                break;
            }
        }
    }
    return 0;
}

void w1_demo_pick_up_tile_items(const W1StrategyMap *map, int16_t x, int16_t y)
{
    w1_pick_up_tile_items(map->inventory, map->armies, map->army_count, x, y);
}

static uint16_t segment_word(const uint8_t *segment, uint16_t offset)
{
    return (uint16_t)(segment[offset] | (uint16_t)segment[(uint16_t)(offset + 1u)] << 8);
}

/* In both DOS editions the item-order index extends past the site table.
 * These are the resulting word indices relative to the first map tile.
 * Demo item 2 reads the relocated pointer 214e:4c6c in the reference
 * DOSBox launch. Supplied coordinates preserve other DOS load layouts. */
int16_t w1_order_alias_explored(W1Edition edition, int16_t order, const W1DemoOrderMemory *memory,
                                const uint16_t *tiles, const W1Army *armies, int16_t army_count)
{
    static const int16_t demo_indices[W1_MAGIC_ITEMS] = {
        8144, 3522, 31394, 23568, 31916, 6684, 27230, 19996, 6684, 23676, 16998, 6104, 5670, 32244
    };
    static const int16_t retail_indices[W1_MAGIC_ITEMS] = {
        7264, 3082, 111, 6684, 23676, 16998, 6104, 5670, 6684, 5646, 1516, 26564, 23794, 26866
    };
    uint16_t offset;
    if (memory && memory->data_segment) {
        uint16_t sites_base = edition == W1_DEMO_102 ? 0x7398u : 0x7ec6u;
        uint16_t pos = (uint16_t)(sites_base + 28u * (uint16_t)(order - 100));
        uint16_t x = segment_word(memory->data_segment, pos);
        uint16_t y = segment_word(memory->data_segment, (uint16_t)(pos + 2u));
        offset = (uint16_t)(0x42u + 2u * x + 218u * y);
    } else {
        if (order < 200 || order >= 200 + W1_MAGIC_ITEMS) return -1;
        int16_t index = edition == W1_DEMO_102 ? demo_indices[order-200] : retail_indices[order-200];
        offset = (uint16_t)(0x42u + 2u * (uint16_t)index);
    }
    if (edition == W1_DEMO_102 && memory && memory->map_segment) return (segment_word(memory->map_segment, offset) & 0x8000u) != 0;
    if (offset >= 0x42u && (offset-0x42u)/2u < W1_MAP_WIDTH * W1_MAP_HEIGHT)
        return (tiles[(offset-0x42u)/2u] & 0x8000u) != 0;
    if (memory && memory->map_segment) return (segment_word(memory->map_segment, offset) & 0x8000u) != 0;
    /* Both DOS executables link their army pool at map-segment offset 0x8570. */
    if (offset >= 0x8570u) {
        unsigned byte = offset - 0x8570u;
        unsigned capacity = memory && memory->army_capacity ? memory->army_capacity : army_count;
        if (byte / sizeof(W1Army) < capacity)
            return (((const uint8_t *)armies)[byte+1] & 0x80u) != 0;
    }
    return -1;
}

int16_t w1_demo_order_expired(const W1DemoHeroAI *ai, const W1DemoOrderMemory *memory, int16_t order)
{
    if (order <= 80) return 0;
    if (order >= 200) {
        if (order >= 200 + W1_MAGIC_ITEMS && (!memory || !memory->data_segment)) return -1;
        uint8_t location = order < 200 + W1_MAGIC_ITEMS
            ? ai->map->inventory->items[order - 200].location
            : memory->data_segment[(uint16_t)(30u * (uint16_t)order + 0x120u)];
        if (location != W1_ITEM_ON_GROUND) return 1;
    }
    int site = order - 100;
    if (site >= 0 && site < W1_RUIN_COUNT)
        return ai->exploration->ruins[site].explored ||
            (site == 1 && ai->exploration->seer_used) || (site == 7 && ai->exploration->oracle_used);
    return w1_order_alias_explored(W1_DEMO_102, order, memory, ai->tiles, ai->map->armies, ai->map->army_count);
}

int16_t w1_demo_plan_special_army(const W1DemoHeroAI *ai, const int16_t city_unit_types[W1_CITY_COUNT],
                                  int16_t slot, int16_t city, int16_t turn, uint32_t *rng)
{
    const W1StrategyMap *map = ai->map;
    W1Army *unit = &map->armies[slot];
    if (unit->destination_x != -1) return 0;
    if (city != -1 && unit->type == 12 && map->movement_classes[city_unit_types[city]] == 5) return 0;
    if (turn >= 15 && city != -1 && !(unit->secondary_flags & 4u) &&
        (unit->type != 12 || w1_dice(rng, 1, 20, 0) != 1)) return 0;
    int16_t target = -1;
    if (!w1_demo_select_ai_city(ai, ai->player, 0, map->movement_classes[unit->type] == 5,
                                unit->x, unit->y, &target)) return 0;
    unit->flags |= 0x80u;
    unit->destination_x = target;
    return 1;
}

int16_t w1_demo_plan_special_and_hero_orders(const W1DemoHeroAI *ai, const W1DemoOrderMemory *memory,
                                             const int16_t city_unit_types[W1_CITY_COUNT],
                                             W1RuinPreferences *preferences, int16_t *current_city,
                                             int16_t turn, uint32_t *rng)
{
    const W1StrategyMap *map = ai->map;
    if (!memory || !memory->data_segment || !memory->map_segment) {
        for (int i = 0; i < map->army_count; ++i) {
            const W1Army *unit = &map->armies[i];
            if (unit->owner != ai->player || unit->x == -1 || (unit->flags & 0x40u) ||
                (unit->type < 10 && !(unit->secondary_flags & 4u))) continue;
            if (unit->destination_x > 80 && w1_demo_order_expired(ai, memory, unit->destination_x) < 0)
                return -1;
        }
    }
    if (preferences->use_alternate == 255)
        preferences->use_alternate = (uint8_t)w1_dice(rng, 1, 2, -1);
    W1ExplorationTargets targets = *ai->exploration;
    targets.preferences = preferences;
    W1DemoHeroAI active = *ai;
    active.exploration = &targets;
    for (int i = map->army_count - 1; i >= 0; --i) {
        W1Army *unit = &map->armies[i];
        if (unit->owner != ai->player || unit->x == -1 || (unit->type < 10 && !(unit->secondary_flags & 4u)) ||
            (unit->flags & 0x40u)) continue;
        if (unit->type == 15) w1_demo_pick_up_tile_items(map, unit->x, unit->y);
        if (w1_demo_order_expired(&active, memory, unit->destination_x)) unit->destination_x = -1;
        if (map->movement_classes[unit->type] != 5 && unit->x < 19 && unit->y < 25) continue;
        int16_t city = W1_CITY_COUNT - 1;
        while (city >= 0 && !in_city(&map->cities[city], unit->x, unit->y)) --city;
        *current_city = city;
        if (unit->type == 15)
            w1_demo_plan_hero_turn(&active, (int16_t)i, city, turn, rng);
        else
            w1_demo_plan_special_army(&active, city_unit_types, (int16_t)i, city, turn, rng);
    }
    return 1;
}
