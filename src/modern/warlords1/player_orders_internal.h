#ifndef WARLORDS1_PLAYER_ORDERS_INTERNAL_H
#define WARLORDS1_PLAYER_ORDERS_INTERNAL_H

#include "player_orders.h"

static inline int w1_valid_tile(int x, int y)
{
    return x >= 0 && x < W1_MAP_WIDTH && y >= 0 && y < W1_MAP_HEIGHT;
}

#endif
