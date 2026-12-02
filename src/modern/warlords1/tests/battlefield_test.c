#include "battlefield.h"
#include <stdio.h>

static W1SavedGame game;
static W1Battlefield battle;
static W1Army armies[3];
static uint16_t tiles[W1_MAP_WIDTH*W1_MAP_HEIGHT];
static int16_t terrain[128], costs[12], movement[16], bonus[11], unit_table[16][12], side_table[8][12];
static int16_t links[W1_CITY_COUNT][W1_CITY_LINKS], priorities[W1_CITY_COUNT];
static int8_t defenses[W1_CITY_COUNT];
static W1City points[W1_CITY_COUNT];

int main(void)
{
    W1BattleRules rules = {0};
    W1Selection stack = {0};
    W1BattleState war = {0};
    W1AIMovement move = {0};
    W1PathMap path = {0};
    W1StrategyMap strategy = {0};
    uint32_t seed = 310;
    rules.terrain_classes = terrain; rules.movement_classes = movement;
    rules.hero_bonus = rules.defense_bonus = bonus;
    rules.unit_terrain = unit_table; rules.side_terrain = side_table;
    rules.city_links = links;
    for (int i = 0; i < W1_CITY_COUNT; ++i)
        for (int j = 0; j < W1_CITY_LINKS; ++j) links[i][j] = -1;
    for (int i=90; i<=121; ++i) terrain[i] = 10;
    for (int i=0; i<12; ++i) costs[i] = 2;
    W1Production *world = &game.production;
    world->armies = armies; world->tiles = tiles; world->high_water = 3;
    world->city_tile_dx[1] = world->city_tile_dx[3] = 1;
    world->city_tile_dy[2] = world->city_tile_dy[3] = 1;
    world->cities[2].x = world->cities[2].y = 33;
    world->cities[2].owner = 1; world->cities[2].income = 28;
    world->cities[15].owner = 1; world->cities[15].x = world->cities[15].y = 80;
    game.city_counts[1] = 2; game.income[1] = 40;
    game.player_records[1].gold = 112;
    game.player_records[1].capital_x = game.player_records[1].capital_y = 33;
    game.group_count = 1;
    for (int i=0; i<4; ++i)
        tiles[(33+world->city_tile_dy[i])*109+33+world->city_tile_dx[i]] = (uint16_t)(94+i+128);
    armies[0].x = 30; armies[0].y = 33;
    armies[0].owner = 0; armies[0].type = 1; armies[0].strength = 9;
    armies[0].moves = 10; armies[0].destination_x = 2;
    armies[1].x = armies[1].y = 33; armies[1].owner = 1; armies[1].type = 1;
    armies[1].strength = 0; armies[1].upkeep = 2;
    world->upkeep[1] = 4;
    stack.leader = stack.slot[0] = &armies[0]; stack.group_moves = 10;
    move.selection = &stack; move.armies = armies; move.army_count = 3; move.inventory = &game.inventory;
    move.tiles = tiles; move.terrain_classes = terrain; move.group_costs = costs; move.selected_count = 1;
    path.tiles = tiles; path.terrain_classes = terrain; path.movement_costs = costs; path.rng = &seed;
    war.game = &game; war.selection = &stack; war.rules = &rules; war.retail_city_priorities = priorities;
    strategy.cities = points; strategy.defense_levels = defenses;
    w1_execute_ai_city_order(&war,&move,&path,&strategy,&battle,&seed);
    if (world->cities[2].owner != 0 || game.income[0] != 28 || game.income[1] != 12 ||
        game.city_counts[1] != 1 || game.player_records[1].gold != 56 ||
        game.player_records[0].gold != 28 || game.player_records[1].capital_x != 80 ||
        armies[1].owner != -1 || armies[0].x != 33 || armies[0].destination_x != -1 ||
        world->upkeep[1] != 2 || game.group_count != 1 || battle.casualties.casualty_count != 1) return 1;
    puts("AI marched from its starting tile, fought and captured an enemy capital.");
    return 0;
}
