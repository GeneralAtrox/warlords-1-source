#ifndef WARLORDS1_ENDGAME_H
#define WARLORDS1_ENDGAME_H
#include "savegame.h"

enum W1WarOutcome {
    W1_WAR_ONGOING, W1_WAR_WON, W1_HUMANS_DEFEATED, W1_DOMINATION_ACCEPTED,
    W1_DEMO_LIMIT, W1_NO_SURVIVORS
};
typedef struct {
    enum W1WarOutcome outcome;
    int16_t winner;
    uint8_t eliminated, observe_computers, stop_computers, demo_limit_shown;
    uint8_t eliminated_humans, show_demo_limit, timed_eliminations;
    /* Set when a refused surrender runs 1b90:0730; the board shows HEAD and "No Quarter !!!" and clears it. */
    uint8_t no_quarter;
    enum W1WarOutcome round_notice;
} W1WarEnding;

/* The Winning report draws one bar for each side in slot order. */
void w1_winning_scores(const W1SavedGame *game, int16_t scores[8]);
void w1_count_owned_cities(W1SavedGame *game);
/* 1b90:0730: after a refused surrender, every living side's hostility toward each living human
 * is rerolled and each side's war target becomes the refusing human. */
void w1_start_no_quarter_war(W1SavedGame *game, uint32_t *rng);
int w1_finish_war_round(W1Edition edition, W1SavedGame *game, W1WarEnding *ending);
#endif
