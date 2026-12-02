#include "economy.h"

/* The DOS code checks its limits after the 16-bit addition or subtraction. */
static int16_t signed_word(uint16_t value)
{
    return (int16_t)(value <= INT16_MAX ? (int32_t)value : (int32_t)value - 65536L);
}

void w1_recalculate_side_finances(W1SavedGame *game, int16_t side)
{
    W1Production *world = &game->production;
    uint16_t upkeep = 0, income = 0;
    for (int i = 0; i < world->high_water; ++i) {
        if (world->armies[i].owner == side)
            upkeep += (uint16_t)world->armies[i].upkeep;
    }
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        if (world->cities[i].owner == side)
            income += (uint16_t)world->cities[i].income;
    }
    world->upkeep[side] = signed_word(upkeep);
    game->income[side] = signed_word(income);
}

int16_t w1_settle_turn_treasury(W1SavedGame *game, void (*treasury_exhausted)(void *), void *context)
{
    int16_t side = game->production.player;
    w1_recalculate_side_finances(game, side);
    int16_t gold = signed_word((uint16_t)game->player_records[side].gold + (uint16_t)game->income[side]);
    if (gold > 30000)
        gold = 30000;
    gold = signed_word((uint16_t)gold - (uint16_t)game->production.upkeep[side]);
    game->player_records[side].gold = gold < 0 ? 0 : gold;
    if (game->diplomacy.human[side] == 1 && game->player_records[side].gold == 0 && treasury_exhausted)
        treasury_exhausted(context);
    return 1;
}
