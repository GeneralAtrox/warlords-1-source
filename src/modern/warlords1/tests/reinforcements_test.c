#include "city_reinforcements.h"
#include <string.h>

static W1SavedGame game;
static W1ComputerContext ai;
static W1CityPlanning plan;
static W1CityStrategyRules rules;
static W1Reinforcements supply;
static uint16_t tiles[W1_MAP_HEIGHT*W1_MAP_WIDTH];

int main(void)
{
    for (int edition = 0; edition < 2; ++edition) {
        memset(&game,0,sizeof game);
        memset(&plan,0,sizeof plan);
        game.production.tiles = tiles;
        game.production.player = 1;
        game.player_records[1].gold = 200;
        game.turn = 12;
        for (int i = 0; i < W1_CITY_COUNT; ++i) {
            game.production.cities[i].owner = 15;
            game.production.cities[i].ai_target_city = -1;
        }
        W1ProductionCity *city = &game.production.cities[0];
        city->owner = 1;
        city->x = 50;
        city->y = 50;
        city->available[1] = city->available[3] = city->available[5] = 1;
        city->strength[1] = 6; city->strength[3] = 7; city->strength[5] = 9;
        city->build_time[1] = city->build_time[3] = 3;
        city->build_time[5] = 1;
        city->cost[1] = 7; city->cost[3] = 8; city->cost[5] = 12;
        city->preferred_units[2] = 1;
        ai.movement[5] = 3;
        uint32_t seed = 53;
        W1TurnController turn;
        memset(&turn,0,sizeof turn);
        turn.edition = (W1Edition)edition; turn.game = &game; turn.rng = &seed;
        turn.phase = W1_TURN_COMPUTER_OFFENSIVES;
        plan.seek_target = 1;
        plan.orders[0] = edition == W1_RETAIL_210 ? 6 : 5;
        if (w1_issue_computer_production(&turn,&ai,&rules,&plan,&supply) != W1_TURN_COMPUTER_OFFENSIVES ||
            game.player_records[1].gold != 200 || seed != 53) return 1;
        plan.seek_target = 0;
        plan.orders[0] = 0;
        if (w1_issue_computer_production(&turn,&ai,&rules,&plan,&supply) != W1_TURN_COMPUTER_SPECIAL_ORDERS ||
            city->unit_type != (edition == W1_DEMO_102 ? 1 : 3) || city->remaining != 3) return 2;
        w1_fill_unguarded_city_production(turn.edition,&game,&ai,&supply);
        if (city->unit_type != (edition == W1_DEMO_102 ? 5 : 3) ||
            game.player_records[1].gold != (edition == W1_DEMO_102 ? 181 : 184)) return 3;
        tiles[city->y * W1_MAP_WIDTH + city->x] |= 0x800;
        city->remaining = 0;
        int16_t gold = game.player_records[1].gold;
        w1_fill_unguarded_city_production(turn.edition,&game,&ai,&supply);
        if (city->remaining || game.player_records[1].gold != gold) return 4;
        tiles[city->y * W1_MAP_WIDTH + city->x] = 0;
    }
    W1TurnController turn;
    uint32_t seed = 53, expected = seed;
    memset(&turn,0,sizeof turn);
    turn.game = &game; turn.rng = &seed;
    game.difficulty[1] = 2;
    ai.preferences[1].use_alternate = UINT8_MAX;
    uint8_t choice = (uint8_t)w1_dice(&expected,1,2,-1);
    if (!w1_prepare_retail_special_orders(&turn,&ai) ||
        ai.preferences[1].use_alternate != choice || seed != expected) return 5;
    if (!w1_prepare_retail_special_orders(&turn,&ai) || seed != expected) return 6;
    return 0;
}
