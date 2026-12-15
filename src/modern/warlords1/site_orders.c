#include "site_orders.h"
#include <stddef.h>

int16_t w1_guardian_kills_hero(const W1BattleState *war, const W1SiteSearch *search,
                               const W1SiteRecord *site, uint32_t *rng)
{
    W1SavedGame *game = war->game;
    W1Army *hero = search->hero;
    int magic = w1_hero_strength_item_bonus(&game->inventory, game->production.armies,
                                            game->production.high_water, hero);
    int stack = 0;
    for (int i = 0; i < game->production.high_water; ++i) {
        const W1Army *unit = &game->production.armies[i];
        if (unit->x == hero->x && unit->y == hero->y) ++stack;
    }
    int16_t odds = (int16_t)((hero->strength - (int32_t)search->guardian_strengths[site->guardian] +
                              magic) * 5 + stack * 3 + (war->edition == W1_RETAIL_210 ? 90 : 75));
    return w1_dice(rng, 1, 100, 0) > odds;
}

W1Army *w1_place_site_ally(W1Production *world, const W1Army *templates,
                           int16_t type, int16_t x, int16_t y, uint32_t *rng)
{
    int16_t candidate_x = x, candidate_y = y;
    for (int tries = 0; tries < 10; ++tries) {
        int16_t count;
        w1_find_army(world->armies, world->high_water, candidate_x, candidate_y, world->found_group, &count);
        if (x == candidate_x && y == candidate_y) ++count;
        /* The original wanders by independent d3-2 offsets after a rejection. */
        int32_t index = (int32_t)candidate_y * W1_MAP_WIDTH + candidate_x;
        if (index >= 0 && index < (int32_t)W1_MAP_WIDTH * W1_MAP_HEIGHT && count < 8 &&
            (count == 0 || ((world->tiles[index] >> 7) & 15u) == (uint16_t)world->player)) {
            W1Army *unit = w1_allocate_army_slot(world->armies, &world->high_water, (int8_t)world->player);
            if (!unit) return NULL;
            const W1Army *model = &templates[type];
            unit->x = candidate_x;
            unit->y = candidate_y;
            unit->type = model->type;
            unit->max_moves = model->max_moves;
            unit->moves = model->moves;
            unit->strength = model->strength;
            unit->home_city = 0;
            unit->serial = 0;
            unit->hp = 1;
            unit->reserved14 = 0;
            unit->upkeep = model->upkeep;
            world->upkeep[world->player] += unit->upkeep;
            w1_mark_army_tile_occupied(world->tiles, unit);
            uint16_t *tile = &world->tiles[index];
            *tile = (uint16_t)((*tile & 0xf87fu) | (world->player << 7));
            return unit;
        }
        candidate_x += w1_dice(rng, 1, 3, -2);
        candidate_y += w1_dice(rng, 1, 3, -2);
    }
    return NULL;
}

int16_t w1_search_observed_ai_site(const W1BattleState *war, const W1SiteSearch *search, uint32_t *rng,
                                   W1ShowMove show, void *view)
{
    W1Army *hero = search->hero;
    if (!war->selection->leader || !hero) return 0;
    W1SavedGame *game = war->game;
    W1Production *world = &game->production;
    int index = 0;
    while (index < W1_RUIN_COUNT &&
           (game->inventory.sites[index].x != hero->x || game->inventory.sites[index].y != hero->y)) ++index;
    if (index == W1_RUIN_COUNT) return 0;
    W1SiteRecord *site = &game->inventory.sites[index];
    uint16_t *tile = &world->tiles[site->y * W1_MAP_WIDTH + site->x];
    if (*tile & 0x8000u) return 0;
    int kind = site->type;
    if (kind != 2 && kind != 8 && w1_guardian_kills_hero(war, search, site, rng)) {
        w1_drop_fallen_hero_items(&game->inventory, world->armies, world->high_water, hero, hero->x, hero->y);
        w1_release_army_slot(hero, world->upkeep);
        /* 1D88:1803 shows no message; a hero lost to the guardian only redraws the map. */
        if (show) show(view);
        return 0;
    }
    if (kind == 2) {
        int reward = w1_dice(rng, 3, 1000, 800);
        if (index == 1) game->seer_used = 1;
        if (index == 7) game->oracle_used = 1;
        game->player_records[world->player].gold += (int16_t)reward;
    } else {
        *tile |= 0x8000u;
        site->type = 0;
        if (kind == 4) {
            int slot = world->high_water - 1;
            while (slot >= 0 && &world->armies[slot] != hero) --slot;
            W1ItemRecord *item = &game->inventory.items[site->item_index];
            item->location = W1_ITEM_CARRIED;
            item->carrier_slot = (int16_t)slot;
        } else if (kind == 5 || kind == 6) {
            int16_t sides = kind == 5 ? 2 : 3, offset = kind == 5 ? -1 : -2;
            if (hero->strength + w1_dice(rng, 1, sides, offset) >= 10) hero->strength = 9;
            else hero->strength += (int8_t)w1_dice(rng, 1, sides, offset);
            if (kind == 6 && hero->strength < 1) hero->strength = 1;
        } else if (kind == 7) {
            game->player_records[world->player].gold += w1_dice(rng, 3, 1000, 500);
        } else if (kind == 8) {
            int count = w1_dice(rng, 1, 3, 0) == 3 ? 2 : 1;
            int16_t target = search->initial_ally_city;
            W1StrategyMap army_map = *search->ai_cities->map;
            W1DemoHeroAI ai = *search->ai_cities;
            ai.map = &army_map;
            for (int i = 0; i < count; ++i) {
                W1Army *ally = w1_place_site_ally(world, search->ally_templates,
                                                  (int16_t)(site->guardian - 5), hero->x, hero->y, rng);
                if (!ally) continue;
                army_map.army_count = world->high_water;
                ally->destination_x = -1;
                int fly = army_map.movement_classes[ally->type] == 5;
                if (w1_select_ai_city(war->edition, &ai, world->player, 0, fly,
                                      ally->x, ally->y, &target)) {
                    ally->flags |= 0x80u;
                    ally->destination_x = target;
                }
            }
        }
    }
    hero->moves = 0;
    hero->destination_x = -1;
    return 1;
}

int16_t w1_search_ai_site(const W1BattleState *war, const W1SiteSearch *search, uint32_t *rng)
{
    return w1_search_observed_ai_site(war, search, rng, NULL, NULL);
}

int16_t w1_execute_observed_ai_order(const W1BattleState *war, W1AIMovement *move, const W1PathMap *path,
                            const W1StrategyMap *strategy, W1Battlefield *battle,
                            const W1SiteSearch *search, uint32_t *rng, W1ShowMove show, void *view)
{
    return w1_execute_ai_order_with(war, move, path, strategy, battle, search, rng, show, view, NULL);
}

int16_t w1_execute_ai_order_with(const W1BattleState *war, W1AIMovement *move, const W1PathMap *path,
                                 const W1StrategyMap *strategy, W1Battlefield *battle, const W1SiteSearch *search,
                                 uint32_t *rng, W1ShowMove show, void *view, const W1AIOrderCallees *callees)
{
    W1Selection *stack = war->selection;
    if (!stack->leader || stack->group_moves < 4) return 0;
    int id = stack->leader->destination_x;
    enum { CITY, SITE, ITEM } kind;
    int16_t x, y;
    W1ProductionCity *city = NULL;
    if (id >= 0 && id < W1_CITY_COUNT) {
        kind = CITY;
        city = &war->game->production.cities[id];
        x = city->x; y = city->y;
        if (city->owner == move->player) {
            ++x;
            ++y;
        } else {
            w1_approach_city_corner(stack->leader->x, stack->leader->y, &x, &y);
        }
    } else if (id >= 100 && id < 100 + W1_RUIN_COUNT) {
        kind = SITE;
        const W1SiteRecord *site = &war->game->inventory.sites[id - 100];
        x = site->x; y = site->y;
    } else if (id >= 200 && id < 200 + W1_MAGIC_ITEMS) {
        kind = ITEM;
        const W1ItemRecord *item = &war->game->inventory.items[id - 200];
        x = item->x; y = item->y;
        /* The original uses the item's ordinal as a city index if a city
         * interrupts the journey and the movement result is adjacent. */
        city = &war->game->production.cities[id - 200];
    } else return 0;
    int status = w1_execute_ai_move(move, path, x, y, show, view);
    war->game->group_moves = stack->group_moves;
    if (status == W1_MOVE_NO_ROUTE) {
        int16_t nearest = callees ? callees->nearest_city(callees->context, stack->leader->x, stack->leader->y) :
            w1_nearest_ai_target_city(war->edition, strategy->cities, (uint8_t)move->player,
                                      stack->leader->x, stack->leader->y);
        for (int j = 0; j < 8; ++j) if (stack->slot[j]) stack->slot[j]->destination_x = nearest;
        return 0;
    }
    if (status == W1_MOVE_ENEMY_ARMY) {
        if (show) show(view);
        if (callees) callees->attack(callees->context, move->next_x, move->next_y);
        else w1_attack_observed_ai_target(war, battle, rng, move->next_x, move->next_y, show != NULL);
        return 1;
    }
    if (status == W1_MOVE_AT_TARGET && kind == CITY && city->owner != move->player) status = W1_MOVE_ADJACENT;
    int clear = status == W1_MOVE_AT_TARGET;
    if (kind == SITE && (status == W1_MOVE_AT_TARGET || status == W1_MOVE_ADJACENT)) {
        if (callees) callees->search_site(callees->context);
        else w1_search_observed_ai_site(war, search, rng, show, view);
    }
    else if (status == W1_MOVE_ADJACENT && stack->group_moves > 1 &&
        move->terrain_classes[move->tiles[move->next_y * W1_MAP_WIDTH + move->next_x] & 127u] == 10) {
        if (city->owner == 15) {
            if (show) show(view);
            if (callees) callees->attack_neutral(callees->context, move->next_x, move->next_y);
            else w1_attack_neutral_city(war, battle, rng, move->next_x, move->next_y);
            if (show) show(view);
        } else if (city->owner != move->player) {
            if (show) show(view);
            if (war->edition == W1_RETAIL_210 &&
                !(callees ? callees->reconsider_assault(callees->context) : w1_reconsider_city_assault(war, strategy)))
                return 1;
            if (callees) callees->attack(callees->context, move->next_x, move->next_y);
            else w1_attack_observed_ai_target(war, battle, rng, move->next_x, move->next_y, show != NULL);
        }
        clear = 1;
    }
    if (clear) {
        for (int j = 0; j < 8; ++j) {
            if (!stack->slot[j]) continue;
            stack->slot[j]->destination_x = -1;
            if (war->edition == W1_RETAIL_210) stack->slot[j]->destination_y = -1;
        }
    }
    return war->edition == W1_DEMO_102;
}

int16_t w1_execute_ai_order(const W1BattleState *war, W1AIMovement *move, const W1PathMap *path,
                            const W1StrategyMap *strategy, W1Battlefield *battle,
                            const W1SiteSearch *search, uint32_t *rng)
{
    return w1_execute_observed_ai_order(war,move,path,strategy,battle,search,rng,NULL,NULL);
}
