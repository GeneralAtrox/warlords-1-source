#include "city_strategy.h"
#include <string.h>

static W1SavedGame game;
static W1ComputerContext ai;
static W1ComputerRules computer;
static W1PlayerRules player;
static W1CityStrategyRules rules;
static W1Army armies[34];
static uint16_t tiles[W1_MAP_WIDTH * W1_MAP_HEIGHT];

static void set_up(void)
{
    memset(&game, 0, sizeof game);
    memset(&rules, 0, sizeof rules);
    memset(&player, 0, sizeof player);
    memset(armies, 0, sizeof armies);
    memset(tiles, 0, sizeof tiles);
    game.production.armies = armies;
    game.production.tiles = tiles;
    game.production.player = 1;
    game.production.high_water = 12;
    game.city_counts[1] = 1;
    game.diplomacy.war_target[1] = 2;
    game.player_records[1].gold = 450;
    player.terrain[7] = 10;
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        W1ProductionCity *c = &game.production.cities[i];
        c->x = 2 + (i%10)*8;
        c->y = 4 + (i/10)*10;
        c->ai_target_city = -1;
        c->owner = 15;
        for (int j = 0; j < 6; ++j) player.city_links[i][j] = -1;
        tiles[c->y*W1_MAP_WIDTH+c->x] = 7;
    }
    W1ProductionCity *home = &game.production.cities[60];
    home->owner = 1;
    home->income = 20;
    game.production.cities[20].owner = 2;
    player.city_links[60][0] = 20 + 1;
    player.city_links[60][1] = 21 + 1;
    player.city_links[60][2] = 22 + 1;
    rules.priority_city[0] = 22 + 1;
    rules.priority_city[1] = 21 + 1;
    rules.corner_x[1] = rules.corner_x[3] = 1;
    rules.corner_y[2] = rules.corner_y[3] = 1;
    for (int i = 0; i < 34; ++i) {
        armies[i].owner = 1;
        armies[i].x = home->x;
        armies[i].y = home->y;
        armies[i].type = 1;
        armies[i].strength = 5;
        armies[i].destination_x = -1;
    }
    w1_open_computer_context(&ai, &computer, &player);
}

int main(void)
{
    for (int edition = 0; edition < 2; ++edition) {
        W1TurnController turn;
        W1CityPlanning plan;
        uint32_t seed = 1;
        set_up();
        memset(&turn, 0, sizeof turn);
        turn.edition = (W1Edition)edition;
        turn.phase = W1_TURN_COMPUTER_CITIES;
        turn.game = &game;
        turn.rng = &seed;
        W1ProductionCity *from_save = &game.production.cities[60];
        from_save->ai_target_city = W1_CITY_COUNT;
        if (w1_plan_computer_expansion(&turn,&ai,&computer,&player,&rules,&plan) != W1_TURN_COMPUTER_CITIES ||
            seed != 1 || armies[9].destination_x != -1) return 6;
        from_save->ai_target_city = -2;
        if (w1_city_ai_indices_valid(turn.edition,&game)) return 7;
        from_save->ai_target_city = -1;
        from_save->preferred_units[1] = -1;
        if (w1_city_ai_indices_valid(turn.edition,&game)) return 8;
        from_save->preferred_units[1] = 0;
        from_save->preferred_units[2] = 32;
        if (w1_city_ai_indices_valid(turn.edition,&game) != (edition == W1_RETAIL_210)) return 9;
        from_save->preferred_units[2] = 0;
        game.difficulty[1] = 4;
        if (w1_city_ai_indices_valid(turn.edition,&game)) return 10;
        game.difficulty[1] = 0;
        if (edition == W1_DEMO_102) {
            game.production.high_water = 34;
            if (w1_plan_computer_expansion(&turn,&ai,&computer,&player,&rules,&plan) != W1_TURN_COMPUTER_CITIES ||
                seed != 1 || armies[9].destination_x != -1) return 1;
            game.production.high_water = 12;
        }
        if (w1_plan_computer_expansion(&turn,&ai,&computer,&player,&rules,&plan) != W1_TURN_COMPUTER_CITY_ORDERS ||
            plan.expansions != 1 || plan.orders[60] != 0 || plan.orders[21] != -1) return 2;
        int enemy = 0, neutral = 0;
        for (int i = 0; i < 12; ++i) {
            enemy += armies[i].destination_x == 20;
            neutral += armies[i].destination_x == 22;
            if (armies[i].destination_x == 21) return 3;
        }
        if (enemy != 1 || !neutral) return 4;
        set_up();
        W1OffensiveRules offensive = {0};
        for (int i = 0; i < 4; ++i) offensive.active_limit[i] = 6;
        for (int i = 0; i < W1_CITY_COUNT; ++i) plan.orders[i] = -1;
        plan.expansions = 0;
        game.production.cities[60].ai_target_city = 20;
        w1_refresh_computer_context(&ai,&computer,&player,&game);
        if (w1_review_city_orders(&turn,&ai,&computer,&rules,&offensive,&plan) != W1_TURN_COMPUTER_OFFENSIVES ||
            plan.assaults != 1 || plan.seek_target || plan.orders[60] != (edition == W1_DEMO_102 ? 5 : 6))
            return 5;
    }
    return 0;
}
