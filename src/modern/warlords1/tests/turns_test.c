#include "turns.h"
#include <string.h>

static W1SavedGame game;
static W1HeroRules heroes;
static W1Army armies[W1_ARMY_SLOTS];
static uint16_t tiles[W1_MAP_WIDTH * W1_MAP_HEIGHT];

static int production_choices(W1Edition edition)
{
    static W1ProductionText text;
    W1HumanProduction dialog;
    memset(&game, 0, sizeof game);
    memset(armies, 0, sizeof armies);
    memset(tiles, 0, sizeof tiles);
    for (int i = 0; i < W1_ARMY_SLOTS; ++i) armies[i].owner = -1;
    game.production.armies = armies;
    game.production.tiles = tiles;
    game.enhance[0] = 1;
    strcpy(text.units[0], "Test unit");
    strcpy(text.messages[5], "Insufficient funds");
    if (!w1_open_production_dialog(&dialog, &text)) return 0;
    for (int i = 78; i < W1_CITY_COUNT; ++i) {
        W1ProductionCity *city = &game.production.cities[i];
        city->x = (int16_t)i;
        city->y = 10;
        city->remaining = 1;
        city->cost[0] = i == 78 ? 5 : 0;
        city->build_time[0] = 5;
    }
    if (!w1_begin_production_reports(&dialog, edition, &game) || dialog.report.selected_city != 78 ||
        dialog.map_mark_count != 1 || dialog.map_cities[0] != 78 || dialog.map_markers[0] != 0)
        return 0;
    if (!w1_answer_production_report(&dialog, edition, &game, W1_REPEAT_REMAINING) ||
        !dialog.notice || dialog.map_mark_count || strcmp(dialog.message, "Insufficient funds")) return 0;
    if (w1_answer_production_report(&dialog, edition, &game, W1_ACKNOWLEDGE_NOTICE)) return 0;
    if (game.production.cities[78].remaining != 0 || game.production.high_water != 2 ||
        game.production.cities[79].remaining != (edition == W1_RETAIL_210 ? 3 : 5)) return 0;
    W1ProductionCity *source = &game.production.cities[78];
    source->remaining = 1;
    source->vector_enabled = 1;
    source->vector_x = game.production.cities[79].x;
    source->vector_y = game.production.cities[79].y;
    if (!w1_begin_production_reports(&dialog, edition, &game) || dialog.map_mark_count != 2 ||
        dialog.map_cities[0] != 78 || dialog.map_markers[0] != 1 ||
        dialog.map_cities[1] != 79 || dialog.map_markers[1] != 0) return 0;
    return !w1_answer_production_report(&dialog, edition, &game, W1_STOP_PRODUCTION) &&
           !dialog.map_mark_count && !source->vector_enabled;
}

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
        if (!production_choices((W1Edition)edition)) return 6;
    }
    return 0;
}
