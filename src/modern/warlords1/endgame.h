#ifndef WARLORDS1_ENDGAME_H
#define WARLORDS1_ENDGAME_H
#include "savegame.h"

enum W1WarOutcome {
    W1_WAR_ONGOING, W1_WAR_WON, W1_HUMANS_DEFEATED, W1_DOMINATION_ACCEPTED,
    W1_DEMO_LIMIT, W1_NO_SURVIVORS
};
/* What the original shows at fixed points of the turn flow (1b90:0116, 1b90:0434, 1b90:0666): notices, pictures
 * and sounds, each reached once its game state is set. The board shows its own pages from W1WarEnding; a
 * presenter, when set, gets every event as the original reaches it (the side, or -1). */
enum W1TurnEvent {
    W1_EVENT_HUMAN_ELIMINATED, W1_EVENT_SIDE_ELIMINATED, W1_EVENT_SIDE_ELIMINATED_TIMED,
    W1_EVENT_NO_SURVIVORS, W1_EVENT_HUMANS_DEFEATED, W1_EVENT_OBSERVE_ON, W1_EVENT_WAR_WON,
    W1_EVENT_WAR_CONTINUES, W1_EVENT_SURRENDER_OFFERED, W1_EVENT_SURRENDER_ACCEPTED
};
typedef void (*W1TurnPresenter)(void *context, enum W1TurnEvent event, int side);

typedef struct {
    enum W1WarOutcome outcome;
    int16_t winner;
    uint8_t eliminated, observe_computers, stop_computers, demo_limit_shown;
    uint8_t eliminated_humans, show_demo_limit, timed_eliminations;
    /* Set when a refused surrender runs 1b90:0730; the board shows HEAD and "No Quarter !!!" and clears it. */
    uint8_t no_quarter;
    enum W1WarOutcome round_notice;
    W1TurnPresenter present;
    void *present_context;
} W1WarEnding;

static inline void w1_present_turn_event(const W1WarEnding *ending, enum W1TurnEvent event, int side)
{
    if (ending->present) ending->present(ending->present_context, event, side);
}

/* The Winning report draws one bar for each side in slot order. */
void w1_winning_scores(const W1SavedGame *game, int16_t scores[8]);
void w1_count_owned_cities(W1SavedGame *game);
/* 1b90:0730: after a refused surrender, every living side's hostility toward each living human
 * is rerolled and each side's war target becomes the refusing human. */
void w1_start_no_quarter_war(W1SavedGame *game, uint32_t *rng);
/* 1b90:0116. ending->timed_eliminations (ds:d1c2, set by the caller's computer pass) picks how a computer
 * side's elimination is shown. */
int w1_finish_war_round(W1Edition edition, W1SavedGame *game, W1WarEnding *ending);
#endif
