#include "site_orders.h"
#include "player_orders.h"
#include "warlords1.h"
#include <string.h>

static void order_fighters(W1Army **members, int count, int boost_flyer, const int16_t *movement)
{
    int keys[32];
    for (int i = 0; i < count; ++i) {
        W1Army *unit = members[i];
        int key = unit->type;
        if (key == 5) key = 127;
        else if (boost_flyer && movement[key] == 5) { boost_flyer = 0; key += 100; }
        int j = i;
        while (j > 0 && keys[j-1] > key) {
            keys[j] = keys[j-1]; members[j] = members[j-1]; --j;
        }
        keys[j] = key; members[j] = unit;
    }
}

static int item_bonus(W1SavedGame *game, const W1Army *hero, int effect)
{
    W1Inventory *inventory = &game->inventory;
    w1_build_object_list(inventory, W1_CARRIED_ITEMS, 0, 0, game->production.armies,
                         game->production.high_water, hero);
    int total = 0;
    for (int i = 0; i < inventory->list.count; ++i) {
        const W1ItemRecord *item = &inventory->items[inventory->list.ids[i]];
        if (item->effect == effect) total += item->value;
    }
    return total;
}

static int stack_bonus(const W1BattleState *war, W1Army *const *units, int count, int side, int terrain)
{
    int hero = 0, ally = 0, special = 0, magic = 0;
    for (int i = 0; i < count; ++i) {
        const W1Army *unit = units[i];
        int type = unit->type;
        if (type == 15) {
            int strength = unit->strength;
            if (war->edition == W1_RETAIL_210) {
                strength += item_bonus(war->game, unit, 1);
                if (strength > 9) strength = 9;
            }
            if (strength > hero) hero = strength;
            magic += item_bonus(war->game, unit, 2);
        }
        if (type == 8 || type == 9 || type == 12) ally = 1;
        if (type >= 10 && type <= (war->edition == W1_DEMO_102 ? 12 : 14)) special = 1;
    }
    return war->rules->side_terrain[side][terrain] + war->rules->hero_bonus[hero] + ally + special + magic;
}

static void prepare_strengths(const W1BattleState *war, W1Army *const *units, W1Combatant *fighters,
                              int count, int terrain, int extra)
{
    for (int i = 0; i < count; ++i) {
        const W1Army *unit = units[i];
        int strength = unit->strength + war->rules->unit_terrain[unit->type][terrain] + extra;
        if (unit->type == 15) strength += item_bonus(war->game, unit, 1);
        fighters[i].strength = (int16_t)(strength > 9 ? 9 : strength);
        fighters[i].battle_hp = fighters[i].army_hp = unit->hp;
        fighters[i].alive = 1;
    }
}

int16_t w1_prepare_battle(const W1BattleState *war, int16_t x, int16_t y, W1Battlefield *b)
{
    W1Production *world = &war->game->production;
    uint16_t tile = world->tiles[y * W1_MAP_WIDTH + x];
    int terrain = war->rules->terrain_classes[tile & 127u];
    b->attacking_side = world->player;
    b->defending_side = (tile >> 7) & 15;
    b->tile_count = 1;
    b->tile_x[0] = x; b->tile_y[0] = y; b->tile_word[0] = tile;
    if (terrain == 10) {
        int i = 0;
        while (i < W1_CITY_COUNT) {
            W1ProductionCity *c = &world->cities[i];
            if (x >= c->x && x <= c->x+1 && y >= c->y && y <= c->y+1) break;
            ++i;
        }
        if (i == W1_CITY_COUNT) return 0;
        b->city = (int16_t)i;
        b->tile_count = 4;
        for (int j = 0; j < 4; ++j) {
            b->tile_x[j] = world->cities[i].x + world->city_tile_dx[j];
            b->tile_y[j] = world->cities[i].y + world->city_tile_dy[j];
            b->tile_word[j] = world->tiles[b->tile_y[j] * W1_MAP_WIDTH + b->tile_x[j]];
        }
    }
    if (!war->selection->leader) return 0;
    b->attack_count = war->selection->group_active ? war->game->group_count : 1;
    if (b->attack_count < 0 || b->attack_count > 8) return 0;
    for (int i = 0; i < b->attack_count; ++i)
        b->attackers[i] = war->selection->group_active ? war->selection->slot[i] : war->selection->leader;
    b->defend_count = 0;
    for (int j = b->tile_count - 1; j >= 0; --j) {
        for (int i = world->high_water - 1; i >= 0; --i) {
            W1Army *unit = &world->armies[i];
            if (unit->x == b->tile_x[j] && unit->y == b->tile_y[j] && unit->owner != world->player) {
                if (b->defend_count == 32) return 0;
                b->defenders[b->defend_count++] = unit;
            }
        }
    }
    int flyer = war->edition == W1_RETAIL_210 && (terrain == 2 || terrain == 3 || terrain == 6);
    order_fighters(b->attackers, b->attack_count, flyer, war->rules->movement_classes);
    order_fighters(b->defenders, b->defend_count, flyer, war->rules->movement_classes);
    terrain = war->rules->terrain_classes[b->tile_word[0] & 127u];
    int attack = stack_bonus(war, b->attackers, b->attack_count, b->attacking_side, terrain);
    int defense = b->defend_count ?
        stack_bonus(war, b->defenders, b->defend_count, b->defending_side, terrain) : 0;
    if (terrain == 9) defense += 2;
    else if (terrain == 11) defense += 1;
    else if (terrain == 10) defense += war->rules->defense_bonus[world->cities[b->city].defense];
    prepare_strengths(war, b->attackers, b->attack, b->attack_count, terrain, attack);
    prepare_strengths(war, b->defenders, b->defend, b->defend_count, terrain, defense);
    return 1;
}

int16_t w1_relocate_captured_capital(W1SavedGame *game, int16_t side)
{
    if (!game->city_counts[side]) return 0;
    /* The signed 16-bit squared distance is always less than the original
     * 32-bit initial limit of 1,000,000, which the loop never updates. */
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        const W1ProductionCity *c = &game->production.cities[i];
        if (c->owner == side) {
            game->player_records[side].capital_x = c->x;
            game->player_records[side].capital_y = c->y;
            return 1;
        }
    }
    return 0;
}

void w1_update_conquest_priorities(const W1BattleState *war, int16_t city)
{
    W1SavedGame *game = war->game;
    W1Production *world = &game->production;
    int side = world->player;
    if (world->cities[city].reserved82 == 15 || game->diplomacy.human[side] || game->difficulty[side] != 3)
        return;
    for (int i = 0; i < W1_CITY_COUNT; ++i) war->retail_city_priorities[i] = -1;
    int16_t neighbors[W1_CITY_LINKS], count;
    w1_list_city_neighbors(war->rules->city_links[city], neighbors, &count);
    for (int i = 0; i < count; ++i) {
        int owner = world->cities[neighbors[i]].owner;
        if (owner != side && owner != 15) war->retail_city_priorities[neighbors[i]] = 0;
    }
}

static void remove_fallen(W1SavedGame *game, W1Army *const *units, const W1Combatant *fighters,
                          int count, int16_t x, int16_t y)
{
    W1Production *world = &game->production;
    for (int i = 0; i < count; ++i) {
        if (fighters[i].alive) continue;
        W1Army *unit = units[i];
        if (unit->type == 15)
            w1_drop_fallen_hero_items(&game->inventory, world->armies, world->high_water, unit, x, y);
        w1_release_army_slot(unit, world->upkeep);
    }
}

int16_t w1_apply_battle_result(const W1BattleState *war, W1Battlefield *b, int won, int16_t x, int16_t y)
{
    W1SavedGame *game = war->game;
    W1Production *world = &game->production;
    W1Selection *selection = war->selection;
    game->group_count = 0;
    memset(selection->slot, 0, sizeof(selection->slot));
    for (int i = 0; i < b->attack_count; ++i)
        if (b->attack[i].alive) selection->slot[game->group_count++] = b->attackers[i];
    selection->leader = selection->slot[0];
    remove_fallen(game, b->attackers, b->attack, b->attack_count, x, y);
    remove_fallen(game, b->defenders, b->defend, b->defend_count, x, y);
    int attacker = b->attacking_side, defender = b->defending_side;
    uint16_t *tile = &world->tiles[b->tile_y[0]*W1_MAP_WIDTH + b->tile_x[0]];
    *tile = (uint16_t)((*tile & 0xf87fu) | ((won ? attacker : defender) << 7));
    if (!won) return 1;
    int terrain = war->rules->terrain_classes[b->tile_word[0] & 127u];
    if (terrain == 9) {
        tile = &world->tiles[y*W1_MAP_WIDTH+x];
        *tile = (uint16_t)((*tile & 0xff80u) | (attacker+2));
    }
    if (terrain != 10) return 1;
    if (!game->diplomacy.human[defender]) game->diplomacy.hostility[defender][attacker] += 2;
    int gold = game->player_records[defender].gold;
    if (game->city_counts[defender] >= 2) gold /= game->city_counts[defender];
    int loot = gold > 0 ? gold/2 : 0;
    if (game->diplomacy.human[attacker] == 1 && loot > 0 && war->present_loot) war->present_loot(war->display, loot);
    game->player_records[attacker].gold += (int16_t)loot;
    game->player_records[defender].gold -= (int16_t)(2*loot);
    W1ProductionCity *city = &world->cities[b->city];
    if (war->edition == W1_RETAIL_210)
        city->reserved82 = city->reserved82 == world->player ? 15 : city->owner;
    city->owner = (int8_t)attacker; city->remaining = 0;
    if (city->defense > 0) --city->defense;
    for (int i = 3; i >= 0; --i) { /* the original order: a tile listed twice keeps the lower index */
        tile = &world->tiles[b->tile_y[i]*W1_MAP_WIDTH+b->tile_x[i]];
        *tile = (uint16_t)((*tile & 0xf000u) | (attacker << 7) | (90 + attacker*4 + i));
    }
    game->income[attacker] += city->income; ++game->city_counts[attacker];
    game->income[defender] -= city->income; --game->city_counts[defender];
    if (game->player_records[defender].capital_x == b->tile_x[0] &&
        game->player_records[defender].capital_y == b->tile_y[0])
        w1_relocate_captured_capital(game, (int16_t)defender);
    if (city->vector_enabled) { city->vector_enabled = 0; city->ai_target_city = -1; }
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        W1ProductionCity *source = &world->cities[i];
        if (source->vector_enabled && source->vector_x == city->x && source->vector_y == city->y) {
            source->remaining = 0; source->vector_enabled = source->vector_x = source->vector_y = 0;
            source->unit_type = -1;
        }
    }
    if (war->edition == W1_RETAIL_210) w1_update_conquest_priorities(war, b->city);
    return 33;
}

int w1_fight_prepared_battle(const W1BattleState *war, W1Battlefield *b, uint32_t *rng)
{
    int won = w1_resolve_battle(war->edition, rng, war->game->intense_combat, b->attack, b->attack_count,
                                b->defend, b->defend_count, &b->casualties);
    for (int i = 0; i < b->attack_count; ++i) b->attackers[i]->hp = b->attack[i].army_hp;
    for (int i = 0; i < b->defend_count; ++i) b->defenders[i]->hp = b->defend[i].army_hp;
    return won;
}

int16_t w1_attack_observed_ai_target(const W1BattleState *war, W1Battlefield *b, uint32_t *rng, int16_t x, int16_t y, int observe)
{
    W1SavedGame *game = war->game;
    if (!w1_prepare_battle(war, x, y, b)) return 0;
    w1_move_attacking_stack(war->selection, &game->view, x, y, -1, -1);
    game->group_moves = war->selection->group_moves;
    int visible = observe || (b->defending_side < 8 && game->diplomacy.human[b->defending_side] == 1);
    if (visible) {
        game->view.x = x;
        game->view.y = y;
        w1_center_viewport(&game->view);
        if (war->present_message) war->present_message(war->display,W1_DEFENDER_ATTACKED,b->defending_side);
    }
    int won = w1_fight_prepared_battle(war, b, rng);
    if (visible && war->present_ai_combat) war->present_ai_combat(war->display, b, won);
    w1_apply_battle_result(war, b, won, x, y);
    if (won) game->production.tiles[y*W1_MAP_WIDTH+x] |= 0x0800u;
    if (visible && war->present_message) {
        if (won && war->edition == W1_RETAIL_210 && war->attacking_hero)
            war->present_message(war->display,W1_HERO_WON,war->attacking_hero->serial);
        else
            war->present_message(war->display,won ? W1_DEFENDER_LOST : W1_DEFENDER_WON,b->defending_side);
    }
    w1_rebuild_army_occupancy(game->production.tiles, game->production.armies, game->production.high_water);
    return 1;
}

int16_t w1_attack_ai_target(const W1BattleState *war, W1Battlefield *b, uint32_t *rng, int16_t x, int16_t y)
{
    return w1_attack_observed_ai_target(war,b,rng,x,y,0);
}

/* The d100 both neutral assaults roll (2491:000a, 2491:0341) against 110 - 10 x the city's defense + the
   attackers' strengths weighted by their place in the fight order. */
static int roll_neutral_assault(const W1BattleState *war, const W1Battlefield *b, uint32_t *rng)
{
    int total = 0;
    for (int i = 0; i < b->attack_count; ++i) total += (i+1)*b->attack[i].strength;
    return w1_dice(rng, 1, 100, 0) <= 110 - 10*war->game->production.cities[b->city].defense + total;
}

/* A won assault takes the city, its four tiles, income and count; a lost one releases the stack and leader. */
static void settle_neutral_assault(const W1BattleState *war, W1Battlefield *b, int won, int16_t x, int16_t y)
{
    W1SavedGame *game = war->game;
    W1Production *world = &game->production;
    W1ProductionCity *city = &world->cities[b->city];
    int side = world->player;
    if (!won) {
        for (int i = 0; i < b->attack_count; ++i) {
            W1Army *unit = b->attackers[i];
            if (unit->type == 15)
                w1_drop_fallen_hero_items(&game->inventory, world->armies, world->high_water, unit, x, y);
            w1_release_army_slot(unit, world->upkeep);
        }
        war->selection->leader = NULL;
        return;
    }
    city->owner = (int8_t)side;
    for (int i = 3; i >= 0; --i) { /* the original order: a tile listed twice keeps the lower index */
        uint16_t *tile = &world->tiles[b->tile_y[i]*W1_MAP_WIDTH+b->tile_x[i]];
        *tile = (uint16_t)((*tile & 0xf800u) | (side << 7) | (90 + side*4 + i));
    }
    game->income[side] += city->income; ++game->city_counts[side];
}

int16_t w1_resolve_neutral_assault(const W1BattleState *war, W1Battlefield *b, uint32_t *rng,
                                   int16_t x, int16_t y)
{
    const W1AssaultPresenter *show = war->assault_presenter;
    W1SavedGame *game = war->game;
    W1Production *world = &game->production;
    W1Army *leader = war->selection->leader;
    if (!leader) return 0;
    if (show && show->prelude) show->prelude(war->display, x, y);
    w1_move_attacking_stack(war->selection, &game->view, x, y, leader->x, leader->y);
    game->group_moves = war->selection->group_moves;
    if (!w1_prepare_battle(war, x, y, b)) return 0;
    int won = roll_neutral_assault(war, b, rng);
    if (war->present_combat) war->present_combat(war->display, b, won); /* the board draws the stack before it falls */
    settle_neutral_assault(war, b, won, x, y);
    if (show && show->battle) show->battle(war->display, b, won);
    w1_rebuild_army_occupancy(world->tiles, world->armies, world->high_water);
    if (won) world->tiles[y*W1_MAP_WIDTH+x] |= 0x0800u; /* after the rebuild, as the original */
    if (show && show->notice) show->notice(war->display, b, won);
    if (show && show->redraw) show->redraw(war->display);
    else w1_center_viewport(&game->view);
    game->selected_army_offset = 0;
    if (!won) return 1;
    war->selection->leader = NULL; /* 2b32:0918 */
    if (show && show->review) show->review(war->display, b->city);
    return 33;
}

/* 2491:0341: the computer's stack enters the city with no view anchor. */
int16_t w1_attack_neutral_city(const W1BattleState *war, W1Battlefield *b, uint32_t *rng,
                               int16_t x, int16_t y)
{
    W1Production *world = &war->game->production;
    w1_move_attacking_stack(war->selection, &war->game->view, x, y, -1, -1);
    war->game->group_moves = war->selection->group_moves;
    if (!w1_prepare_battle(war, x, y, b)) return 0;
    int won = roll_neutral_assault(war, b, rng);
    settle_neutral_assault(war, b, won, x, y);
    if (won) world->tiles[y*W1_MAP_WIDTH+x] |= 0x0800u;
    if (war->present_assault) war->present_assault(war->display, b, won);
    w1_rebuild_army_occupancy(world->tiles, world->armies, world->high_water);
    return 1;
}

int16_t w1_approach_city_corner(int16_t x, int16_t y, int16_t *target_x, int16_t *target_y)
{
    if (*target_x < x) ++*target_x;
    if (*target_y < y) ++*target_y;
    return 1;
}

int16_t w1_reconsider_city_assault(const W1BattleState *war, const W1StrategyMap *strategy)
{
    W1SavedGame *game = war->game;
    if (game->turn < 20) return 1;
    W1Army *leader = war->selection->leader;
    int side = game->production.player, home = leader->destination_y, target = leader->destination_x;
    if (home == -1) {
        for (int i = W1_CITY_COUNT-1; i >= 0; --i) {
            const W1City *c = &strategy->cities[i];
            if (c->x == game->player_records[side].capital_x && c->y == game->player_records[side].capital_y) {
                leader->destination_y = (int16_t)i;
                home = i;
                break;
            }
        }
    }
    if (home < 0 || home == target || target < 0 || target >= W1_CITY_COUNT ||
        game->production.cities[target].preferred_units[0]) return 1;
    const W1City *origin = &strategy->cities[home], *goal = &strategy->cities[target];
    int at_goal = w1_lords_distance(origin->x, origin->y, goal->x, goal->y);
    int16_t strength_count;
    int total = w1_region_army_strength(strategy, leader->x, leader->y, (int8_t)side, &strength_count);
    int defense = w1_city_region_strength(strategy, (int16_t)target, &strength_count, 1) - 10;
    if (defense < 0) defense = 0;
    if (total > (defense*3)/2) return 1;
    int16_t neighbors[W1_CITY_LINKS], count;
    w1_list_city_neighbors(war->rules->city_links[target], neighbors, &count);
    int best = -1;
    for (int j = count-1; j >= 0; --j) {
        int i = neighbors[j];
        const W1City *c = &strategy->cities[i];
        if (c->owner == side || (game->production.cities[i].reserved82 != side &&
            c->owner != (uint8_t)game->diplomacy.war_target[side])) continue;
        int by_goal = w1_lords_distance(goal->x, goal->y, c->x, c->y);
        int by_home = w1_lords_distance(origin->x, origin->y, c->x, c->y);
        int value = w1_city_region_strength(strategy, (int16_t)i, &strength_count, 1);
        if (value < defense && at_goal + by_goal < by_home + 6) { defense = value; best = i; }
    }
    if (best < 0) return 1;
    for (int j = 0; j < 8; ++j)
        if (war->selection->slot[j]) war->selection->slot[j]->destination_x = (int16_t)best;
    return 0;
}

int16_t w1_execute_ai_city_order(const W1BattleState *war, W1AIMovement *move, const W1PathMap *path,
                                 const W1StrategyMap *strategy, W1Battlefield *battle, uint32_t *rng)
{
    W1Army *unit = war->selection->leader;
    if (!unit || unit->destination_x < 0 || unit->destination_x >= W1_CITY_COUNT) return 0;
    return w1_execute_ai_order(war, move, path, strategy, battle, NULL, rng);
}
