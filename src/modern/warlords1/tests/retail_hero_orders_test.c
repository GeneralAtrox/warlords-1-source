#include "retail_hero_orders.h"
#include <string.h>

static W1SavedGame game;
static W1ComputerContext ai;
static W1ComputerRules computer;
static W1PlayerRules player;
static W1FirstTurnOrders first;
static W1Army armies[6];
static uint16_t tiles[W1_MAP_HEIGHT * W1_MAP_WIDTH];

int main(void)
{
    W1Production *w = &game.production;
    w->player = 2;
    w->armies = armies;
    w->high_water = 6;
    w->tiles = tiles;
    game.turn = 1;
    game.difficulty[2] = 2;
    game.diplomacy.war_target[2] = -1;
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        w->cities[i].owner = 15;
        w->cities[i].ai_target_city = -1;
        for (int j = 0; j < W1_CITY_LINKS; ++j) player.city_links[i][j] = -1;
    }
    W1ProductionCity *home = &w->cities[7];
    home->x = 43; home->y = 51; home->owner = 2;
    for (int j = 0; j < 6; ++j) {
        armies[j].owner = 2; armies[j].type = j == 4 ? 12 : 15;
        armies[j].x = 43; armies[j].y = 51;
        armies[j].destination_x = j == 5 ? -1 : 7;
    }
    player.movement[12] = 5;
    computer.preferences[2] = UINT8_MAX;
    w1_open_computer_context(&ai,&computer,&player);
    w1_refresh_computer_context(&ai,&computer,&player,&game);
    W1RetailHeroPhase phase;
    memset(&phase,0,sizeof phase);
    phase.current_city = -17;
    uint32_t seed = 37, expected = seed;
    if (w1_plan_retail_special_orders(&game,&ai,&phase,NULL,NULL,&seed) != -1 ||
        phase.active || seed != expected || ai.preferences[2].use_alternate != UINT8_MAX) return 1;
    for (int j = 0; j < 4; ++j) {
        first.chance[2][j] = 4;
        first.destination[2][j] = (int16_t)(40 + j);
    }
    uint8_t alternate = (uint8_t)w1_dice(&expected,1,2,-1);
    int choice = w1_dice(&expected,1,4,-1);
    w1_dice(&expected,1,4,0);
    if (w1_plan_retail_special_orders(&game,&ai,&phase,&first,NULL,&seed) != 0 ||
        phase.active || phase.current_city != -17 || phase.heroes != 5 || seed != expected ||
        armies[5].destination_x != 39 + choice || !(armies[5].flags & 0x80u) ||
        ai.preferences[2].use_alternate != alternate) return 2;
    for (int j = 0; j < 7; ++j) {
        W1ItemRecord *item = &game.inventory.items[j];
        item->location = W1_ITEM_ON_GROUND;
        item->x = 44; item->y = 52;
    }
    w1_plan_retail_hero_order(&game,&ai,5,7,5,&seed);
    for (int i = 0; i < 7; ++i) {
        W1ItemRecord *item = &game.inventory.items[i];
        int slot = i < 5 ? i / 2 : 5;
        if (item->location != W1_ITEM_CARRIED || item->carrier_slot != slot) return 3;
    }
    w1_order_flying_escorts(&ai.map,2,5,24);
    if (armies[4].destination_x != 7) return 4;
    armies[5].flags = 0;
    w1_order_flying_escorts(&ai.map,2,5,24);
    if (armies[4].destination_x != 24 || armies[0].destination_x != 24) return 5;
    game.turn = 8;
    armies[5].destination_x = 211;
    game.inventory.items[11].x = 80; game.inventory.items[11].y = 90;
    game.inventory.items[11].location = W1_ITEM_ON_GROUND;
    if (w1_plan_retail_special_orders(&game,&ai,&phase,NULL,NULL,&seed) != -1 ||
        !phase.active || phase.remaining != 6 || !phase.picked_up || seed != expected) return 6;
    game.inventory.items[11].location = W1_ITEM_CARRIED;
    if (w1_plan_retail_special_orders(&game,&ai,&phase,NULL,NULL,&seed) != 1 ||
        phase.active || phase.current_city != 7 || phase.heroes != 5) return 7;
    return 0;
}
