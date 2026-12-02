#include "offensive_orders.h"
#include "demo_offensive_orders.h"
#include <string.h>

static W1SavedGame game;
static W1ComputerContext ai;
static W1CityPlanning plan;
static W1OffensiveSearch search;
static W1ComputerRules computer;
static W1PlayerRules player;
static W1Army army[3];
static uint16_t tiles[W1_MAP_WIDTH * W1_MAP_HEIGHT];

int main(void)
{
    W1Production *w = &game.production;
    w->armies = army; w->high_water = 3; w->tiles = tiles; w->player = 0;
    game.difficulty[0] = 3;
    game.alive[0] = game.alive[1] = game.alive[2] = 1;
    game.city_counts[0] = 10; game.city_counts[1] = 20; game.city_counts[2] = 13;
    game.diplomacy.human[1] = 1;
    for (int j = 0; j < 8; ++j) game.diplomacy.war_target[j] = -1;
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        W1ProductionCity *c = &w->cities[i];
        c->x = (int16_t)(5 + i); c->y = 20; c->owner = 15;
        c->reserved82 = 15; c->ai_target_city = -1;
        for (int j = 0; j < W1_CITY_LINKS; ++j) player.city_links[i][j] = -1;
    }
    player.movement[0] = 0; player.movement[9] = 5;
    W1ProductionCity *home = &w->cities[5], *remote = &w->cities[25];
    home->owner = remote->owner = 0;
    home->available[0] = remote->available[0] = 1;
    home->strength[0] = remote->strength[0] = 4;
    player.city_links[5][0] = player.city_links[25][0] = 30;
    w->cities[29].owner = 1;
    plan.orders[5] = plan.orders[25] = 3;
    w1_open_computer_context(&ai,&computer,&player);
    w1_refresh_computer_context(&ai,&computer,&player,&game);
    int16_t source = -6, target = -9, leader;
    uint32_t rng = 119;
    if (w1_measure_city_lead(&game,&leader) != 7 || leader != 1) return 1;
    if (!w1_find_frontier_assault(&game,&ai,&plan,&search,&source,&target,&rng) ||
        source != 5 || target != 29 || game.diplomacy.war_target[0] != 1) return 2;
    w1_start_city_assault(&game,&ai,&plan,source,target);
    if (home->ai_target_city != 29 || plan.orders[5] != 5 || home->preferred_units[1] != 0) return 3;
    plan.orders[5] = 6;
    army[0].x = army[1].x = home->x; army[0].y = army[1].y = home->y;
    army[2].x = home->x + 1; army[2].y = home->y;
    for (int j = 0; j < 3; ++j) { army[j].flags = 0x48; army[j].destination_x = -1; }
    game.player_records[0].gold = 10;
    w1_launch_ready_assaults(&game,&ai,&plan,&rng);
    if (home->ai_target_city != -1 || army[0].destination_x != 29 || army[1].destination_y != 5 ||
        army[0].flags != 8 || army[2].flags != 0x48 || army[2].destination_x != -1) return 4;
    home->preferred_units[0] = 1;
    home->ai_target_city = 29;
    w1_choose_assault_unit(&game,&ai,5,-1);
    if (home->ai_target_city != -1) return 5;
    game.alive[1] = game.alive[2] = 0;
    source = -6; target = -9;
    if (w1_find_frontier_assault(&game,&ai,&plan,&search,&source,&target,&rng) ||
        source != -6 || target != -9) return 6;

    memset(&plan,0,sizeof plan);
    game.difficulty[0] = 0;
    game.city_counts[0] = 4;
    game.player_records[0].gold = 50;
    home->preferred_units[1] = remote->preferred_units[1] = 0;
    remote->vector_enabled = 0;
    remote->cost[0] = 1;
    plan.orders[25] = 2;
    if (!w1_vector_demo_assault_units(&game,&ai,&plan,5,0) || remote->vector_enabled) return 7;
    game.player_records[0].gold = 51;
    if (!w1_vector_demo_assault_units(&game,&ai,&plan,5,0) || !remote->vector_enabled ||
        remote->vector_x != home->x || remote->vector_y != home->y) return 8;
    for (int i = 6; i < 10; ++i) {
        plan.orders[i] = 3;
        w->cities[i].vector_x = home->x;
        w->cities[i].vector_y = home->y;
    }
    if (w1_vector_demo_assault_units(&game,&ai,&plan,5,0)) return 9;
    home->ai_target_city = 29;
    plan.orders[5] = 5;
    army[0].flags = 0x48;
    army[0].destination_x = -1;
    army[0].destination_y = 66;
    if (!w1_launch_demo_assaults(&game,&ai,&plan,&rng) || army[0].destination_x != 29 ||
        army[0].destination_y != 66 || army[0].flags != 0x48 || remote->vector_enabled ||
        home->ai_target_city != -1) return 10;
    return 0;
}
