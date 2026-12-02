#include "turns.h"
#include <string.h>

static W1SavedGame game;
static W1HeroRules heroes;
static W1Army armies[W1_ARMY_SLOTS];
static uint16_t tiles[W1_MAP_WIDTH * W1_MAP_HEIGHT];

int main(void)
{
    for (int edition = 0; edition < 2; ++edition) {
        W1TurnController t;
        W1Production *w = &game.production;
        uint32_t seed = 71;
        memset(&game,0,sizeof(game));
        memset(armies,0,sizeof(armies));
        memset(tiles,0,sizeof(tiles));
        for (int i = 0; i < W1_ARMY_SLOTS; ++i) armies[i].owner = armies[i].type = -1;
        w->armies = armies;
        w->tiles = tiles;
        for (int i = 0; i < W1_CITY_COUNT; ++i) {
            W1ProductionCity *c = &w->cities[i];
            c->owner = i < 8 ? (int8_t)i : 15;
            c->x = (int16_t)(10 + i);
            c->y = 30;
            if (i < 8) {
                game.diplomacy.human[i] = game.alive[i] = game.city_counts[i] = 1;
                game.player_records[i].capital_x = c->x;
                game.player_records[i].capital_y = c->y;
                c->income = 10;
            }
        }
        w->cities[1].unit_type = 0;
        w->cities[1].remaining = 1;
        w->cities[1].moves[0] = 6;
        game.surrender_offered = 1;
        game.turn = 2;
        w1_open_turns(&t,(W1Edition)edition,&game,&heroes,&seed);
        if (w1_end_human_turn(&t) != W1_TURN_HUMAN || w->player != 1 || w->high_water != 1 ||
            armies[0].owner != 1 || armies[0].moves != 6 || game.player_records[1].gold != 10) return 1;
        for (int side = 2; side < 8; ++side)
            if (w1_end_human_turn(&t) != W1_TURN_HUMAN || w->player != side) return 2;
        w->cities[6].owner = 7;
        game.diplomacy.human[2] = 0;
        if (w1_end_human_turn(&t) != W1_TURN_COMPUTER || w->player != 2 ||
            game.turn != 3 || game.alive[6] || game.player_records[6].gold) return 3;
        if (w1_end_human_turn(&t) != W1_TURN_COMPUTER ||
            w1_finish_computer_turn(&t) != W1_TURN_COMPUTER) return 4;
        if (w1_begin_computer_strategy(&t,NULL) != W1_TURN_COMPUTER_STRATEGY ||
            game.player_records[2].gold != 20) return 5;
    }
    return 0;
}
