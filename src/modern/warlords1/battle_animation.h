#ifndef WARLORDS1_BATTLE_ANIMATION_H
#define WARLORDS1_BATTLE_ANIMATION_H

#include "gameplay.h"

typedef struct { int16_t x, y; } W1BattlePoint;

typedef struct {
    void (*sound)(void *context);
    void (*wait)(void *context, int16_t ticks);
    void (*flash)(void *context, W1BattlePoint point);
} W1BattleAnimation;

W1BattlePoint w1_battle_formation_point(int attacking, int count, int index);
/* A negative neutral result denotes a regular battle with recorded losses. */
void w1_animate_battle_casualties(const W1BattleReport *report, int attackers, int defenders,
                                 int neutral_result, int sound, const W1BattleAnimation *animation,
                                 void *context);
#endif
