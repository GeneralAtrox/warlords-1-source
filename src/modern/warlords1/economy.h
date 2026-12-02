#ifndef WARLORDS1_ECONOMY_H
#define WARLORDS1_ECONOMY_H

#include "savegame.h"

void w1_recalculate_side_finances(W1SavedGame *game, int16_t side);
int16_t w1_settle_turn_treasury(W1SavedGame *game, void (*treasury_exhausted)(void *), void *context);

#endif
