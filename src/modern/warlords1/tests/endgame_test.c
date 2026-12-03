#include "turns.h"
#include "war_report.h"
#include <string.h>

static W1SavedGame game;
static W1HeroRules heroes;
static W1Army units[8];
static uint16_t tiles[W1_MAP_HEIGHT*W1_MAP_WIDTH];

static void start(void)
{
    memset(&game, 0, sizeof game);
    memset(units, 0, sizeof units);
    game.production.armies = units;
    game.production.tiles = tiles;
    for (int i = 0; i < W1_CITY_COUNT; ++i) game.production.cities[i].owner = 15;
    for (int i = 0; i < 2; ++i) {
        game.alive[i] = game.diplomacy.human[i] = 1;
        game.production.cities[i].owner = (int8_t)i;
    }
}

static int scores_match(void)
{
    int16_t scores[8];
    start();
    game.player_records[0].gold = 165;
    game.production.upkeep[0] = 15;
    game.income[0] = 24;
    game.production.cities[0].defense = 4;
    game.production.cities[0].income = 15;
    game.player_records[1].gold = 32767;
    game.production.upkeep[1] = 1;
    w1_winning_scores(&game, scores);
    if (scores[0] != 12 || scores[1] != 1 || scores[2]) return 0;
    game.production.cities[0].defense = 100;
    game.production.cities[0].income = 400;
    game.income[1] = 22000;
    w1_winning_scores(&game, scores);
    return scores[0] == 1 && scores[1] == 500;
}

static int notice_order(void)
{
    static W1WarNoticeText text;
    static W1WarNotices pages;
    static const char factions[8][20]={"First kingdom","Second kingdom"};
    W1WarEnding end={0};
    strcpy(text.line[0],"Fallen %s");
    strcpy(text.line[1],"%s defeated");
    strcpy(text.line[10],"Player %d, %s wins");
    strcpy(text.line[11],"Victory");
    strcpy(text.line[12],"Inspect");
    end.eliminated=3;
    end.eliminated_humans=1;
    end.timed_eliminations=1;
    end.round_notice=W1_WAR_WON;
    end.winner=1;
    w1_collect_war_notices(&pages,&end,&text,factions);
    return pages.count==5 && pages.timed_pages==2 && !end.eliminated && !end.round_notice &&
           !strcmp(pages.messages[0],"Fallen First kingdom") && !strcmp(pages.messages[1],"Second kingdom defeated") &&
           !strcmp(pages.messages[2],"Player 2, Second kingdom wins") && !strcmp(pages.messages[4],"Inspect");
}

int main(void)
{
    uint32_t rng = 71;
    if (!scores_match()) return 1;
    if (!notice_order()) return 10;
    for (int edition = 0; edition < 2; ++edition) {
        W1TurnController t;
        start();
        game.turn = 40;
        game.surrender_offered = 1;
        game.player_records[1].capital_x = 23;
        game.player_records[1].capital_y = 72;
        game.production.cities[0].x = 23;
        game.production.cities[0].y = 72;
        game.production.cities[1].x = 42;
        game.production.cities[1].y = 83;
        game.production.cities[79].owner = 1;
        game.production.cities[79].x = 47;
        game.production.cities[79].y = 95;
        game.city_counts[1] = 2;
        w1_open_turns(&t, (W1Edition)edition, &game, &heroes, &rng);
        if (w1_end_human_turn(&t) != W1_TURN_HUMAN) return 11;
        int x = edition == W1_RETAIL_210 ? 47 : 23;
        int y = edition == W1_RETAIL_210 ? 95 : 72;
        if (game.player_records[1].capital_x != x || game.player_records[1].capital_y != y ||
            game.view.x != x || game.view.y != y) return 12;
        if (edition == W1_DEMO_102) {
            if (!game.diplomacy.human[7] || !t.ending.show_demo_limit) return 13;
            game.diplomacy.human[7] = 0;
            game.alive[2] = 1;
            t.ending.show_demo_limit = 0;
            if (w1_end_human_turn(&t) != W1_TURN_HUMAN || game.production.player != 2 ||
                game.diplomacy.human[7] || t.ending.show_demo_limit) return 14;
        }
    }
    for (int edition = 0; edition < 2; ++edition) {
        W1TurnController t;
        start();
        w1_open_turns(&t, (W1Edition)edition, &game, &heroes, &rng);
        game.production.cities[0].owner = 15;
        if (!w1_finish_war_round(t.edition, &game, &t.ending) || !game.war_over ||
            t.ending.outcome != W1_WAR_WON || t.ending.winner != 1 || t.ending.eliminated != 1) return 2;
        game.production.cities[1].owner = 15;
        if (w1_finish_war_round(t.edition, &game, &t.ending) || t.ending.outcome != W1_NO_SURVIVORS) return 3;
        start();
        game.turn = 2;
        game.diplomacy.human[1] = 0;
        game.production.cities[0].owner = 15;
        w1_open_turns(&t, (W1Edition)edition, &game, &heroes, &rng);
        w1_end_human_turn(&t);
        if (t.ending.outcome != W1_HUMANS_DEFEATED || t.ending.winner != -1 || !game.war_over) return 4;
        if (edition == W1_RETAIL_210) {
            if (!t.ending.observe_computers || t.phase != W1_TURN_COMPUTER || game.diplomacy.human[1]) return 5;
            t.ending.stop_computers = 1;
            t.phase = W1_TURN_COMPUTER_STRATEGY;
            if (w1_finish_computer_turn(&t) != W1_TURN_OBSERVER_CONFIRM || game.diplomacy.human[1])
                return 9;
            w1_answer_observer(&t,1);
        }
        if (t.phase != W1_TURN_HUMAN || t.ending.observe_computers != (edition == W1_RETAIL_210) ||
            t.ending.stop_computers || game.production.player != 1) return 6;
        for (int side = 0; side < 8; ++side)
            if (game.diplomacy.human[side] != 1) return 7;
        if (edition == W1_DEMO_102) {
            game.turn = 39;
            w1_end_human_turn(&t);
            if (game.turn != 40 || t.ending.outcome != W1_DEMO_LIMIT ||
                !t.ending.demo_limit_shown || !game.surrender_offered) return 8;
        }
    }
    return 0;
}
