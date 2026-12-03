#include "strategy.h"

int16_t w1_region_army_strength(const W1StrategyMap *map, int16_t x, int16_t y,
                                int8_t owner, int16_t *count)
{
    int16_t hero_strength = 0, command_items = 0, special = 0, flyer = 0;
    int32_t strength = 0;
    *count = 0;
    for (int i = map->army_count - 1; i >= 0; --i) {
        const W1Army *unit = &map->armies[i];
        if (unit->owner != owner || unit->strength <= 3 ||
            unit->x < x - 4 || unit->x > x + 5 || unit->y < y - 4 || unit->y > y + 5)
            continue;
        ++*count;
        strength += unit->strength;
        if (map->movement_classes[unit->type] == 5)
            flyer = 1;
        if (unit->type >= 10 && unit->type != 15)
            special = 1;
        if (unit->type == 15) {
            hero_strength = unit->strength;
            w1_build_object_list(map->inventory, W1_CARRIED_ITEMS, 0, 0,
                                 map->armies, map->army_count, unit);
            const W1ObjectList *list = &map->inventory->list;
            for (int j = 0; j < list->count; ++j) {
                const W1ItemRecord *item = &map->inventory->items[list->ids[j]];
                if (item->effect == 2)
                    command_items += item->value;
                else if (item->effect == 1)
                    hero_strength += item->value;
            }
        }
    }
    if (hero_strength > 9)
        hero_strength = 9;
    return (int16_t)(strength + (int32_t)(map->hero_bonuses[hero_strength] + special + flyer + command_items) * *count);
}

int16_t w1_city_region_strength(const W1StrategyMap *map, int16_t city_number,
                                int16_t *count, int include_defense)
{
    const W1City *city = &map->cities[city_number];
    int16_t strength = w1_region_army_strength(map, city->x, city->y, (int8_t)city->owner, count);
    int16_t bonus = include_defense ? map->defense_bonuses[map->defense_levels[city_number]] : 0;
    return (int16_t)(strength + (int32_t)bonus * *count);
}

int16_t w1_assign_warlord_strike(const W1StrategyMap *map, W1Army *hero, uint8_t player,
                                 int16_t difficulty, int16_t war_target, const int16_t human[8],
                                 uint32_t *rng)
{
    if (difficulty != 3 || war_target == -1)
        return 0;
    int16_t flying_escort = 0;
    for (int i = map->army_count - 1; i >= 0; --i) {
        const W1Army *unit = &map->armies[i];
        if (unit->owner != player || unit->x == -1 || unit->x != hero->x || unit->y != hero->y)
            continue;
        if (map->movement_classes[unit->type] == 5) {
            flying_escort = 1;
            break;
        }
    }
    if (!flying_escort)
        return 0;
    int16_t best = 1000, target = -1;
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        uint8_t owner = map->cities[i].owner;
        if (owner == 15 || (owner != war_target && human[owner] != 1))
            continue;
        int16_t troops;
        int16_t roll = w1_dice(rng, 1, 10, 0);
        int16_t strength = w1_city_region_strength(map, (int16_t)i, &troops, 1);
        /* The die modifies the comparison. DOS stores the unmodified strength as the next threshold. */
        if ((int16_t)(roll + (uint16_t)strength) < best) {
            best = strength;
            target = (int16_t)i;
        }
    }
    if (target == -1)
        return 0;
    int departure = W1_CITY_COUNT - 1;
    while (departure >= 0) {
        const W1City *city = &map->cities[departure];
        if ((hero->x == city->x || hero->x == city->x + 1) &&
            (hero->y == city->y || hero->y == city->y + 1))
            break;
        --departure;
    }
    for (int i = 0; i < map->army_count; ++i) {
        W1Army *unit = &map->armies[i];
        if (unit->owner == player && unit->x != -1 && unit->x == hero->x && unit->y == hero->y &&
            (unit->type == 15 || map->movement_classes[unit->type] == 5)) {
            unit->destination_x = target;
            unit->destination_y = (int16_t)departure;
        }
    }
    hero->destination_x = target;
    hero->destination_y = (int16_t)departure;
    return 1;
}

int16_t w1_assign_hero_errand(const W1StrategyMap *map, const W1ExplorationTargets *targets,
                              W1Army *hero, uint8_t player, int16_t difficulty,
                              int16_t war_target, const int16_t human[8], uint32_t *rng)
{
    int allies = 0, dragon = 0, escort = -1;
    for (int i = map->army_count - 1; i >= 0; --i) {
        const W1Army *unit = &map->armies[i];
        if (unit->owner != player || unit->x == -1 || unit->x != hero->x || unit->y != hero->y ||
            unit->type < 10 || unit->type == 15)
            continue;
        ++allies;
        escort = i;
        if (unit->type == 12)
            dragon = 1;
        /* A dragon and two allies settle the strike branch. It never uses escort. */
        if (dragon && allies >= 2)
            break;
    }
    if (!dragon && hero->x < 19 && hero->y < 25)
        return 0;
    if (allies >= 2) {
        if (dragon)
            w1_assign_warlord_strike(map, hero, player, difficulty, war_target, human, rng);
        return 0;
    }
    if (difficulty != 0) {
        int16_t distance, index, destination;
        if (w1_select_ai_ruin(targets->ruins, targets->preferences, targets->seer_used,
                              targets->oracle_used, hero->x, hero->y, 0, rng, &distance, &index)
            && distance < (dragon ? 50 : 15))
            destination = 100 + index;
        else if (w1_select_ai_item(targets->items, hero->x, hero->y, dragon, &distance, &index)
                 && distance < (dragon ? 50 : 30))
            destination = 200 + index;
        else
            return 1;
        if (escort >= 0)
            map->armies[escort].destination_x = destination;
        hero->destination_x = destination;
        hero->secondary_flags |= 8;
    }
    return 1;
}
