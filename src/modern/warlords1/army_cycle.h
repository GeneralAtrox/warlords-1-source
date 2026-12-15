#ifndef WARLORDS1_ARMY_CYCLE_H
#define WARLORDS1_ARMY_CYCLE_H

#include "player_orders.h"

/* The two coordinates live outside the original save record. A fresh process
 * starts at (0,0); beginning a human turn installs that side's search origin. */
typedef struct { int16_t x, y; } W1ArmyCycle;

void w1_set_cycle_origin(W1ArmyCycle *cycle, int16_t side);
void w1_begin_group_cycle(W1Production *world);
/* The nearest unvisited ready group of the side, or NULL; checked directly against 1c8b:013e. */
W1Army *find_next_group(W1Production *world, W1ArmyCycle *cycle);
/* Selects the whole stack on the unit's tile, marks its members visited and centres the view (1c8b:02c0). */
int w1_select_cycle_group(W1PlayerOrders *orders, const W1Army *unit);
int w1_next_group(W1PlayerOrders *orders, W1ArmyCycle *cycle);
void w1_quit_group(W1PlayerOrders *orders, W1ArmyCycle *cycle);
int w1_defend_group(W1PlayerOrders *orders, W1ArmyCycle *cycle);
#endif
