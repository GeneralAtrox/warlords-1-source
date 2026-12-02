#include "economy.h"

static W1SavedGame game;
static W1Army pool[3];

static void note_exhaustion(void *count)
{
    ++*(int *)count;
}

int main(void)
{
    int notices = 0;
    game.production.armies = pool;
    game.production.high_water = 2;
    game.production.player = 6;
    game.diplomacy.human[6] = 1;
    game.production.cities[42].owner = 6;
    game.production.cities[42].income = 20;
    pool[0].owner = pool[2].owner = 6;
    pool[0].upkeep = 7;
    pool[2].upkeep = 20;
    game.player_records[6].gold = 29990;
    if (w1_settle_turn_treasury(&game, note_exhaustion, &notices) != 1 ||
        game.player_records[6].gold != 29993 || game.production.upkeep[6] != 7 ||
        game.income[6] != 20 || notices)
        return 1;
    game.player_records[6].gold = 32760;
    w1_settle_turn_treasury(&game, note_exhaustion, &notices);
    if (game.player_records[6].gold != 0 || notices != 1)
        return 2;
    game.diplomacy.human[6] = 0;
    game.production.cities[42].owner = 1;
    w1_settle_turn_treasury(&game, note_exhaustion, &notices);
    if (game.player_records[6].gold != 0 || game.income[6] != 0 || notices != 1)
        return 3;
    return 0;
}
