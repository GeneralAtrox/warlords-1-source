#ifndef WARLORDS1_AI_MOVEMENT_H
#define WARLORDS1_AI_MOVEMENT_H

#include "inventory.h"

enum { W1_ROUTE_WORDS = 50, W1_ROUTE_END = 255 };
enum W1MoveResult {
    W1_MOVE_AT_TARGET = 1, W1_MOVE_ADJACENT = 2, W1_MOVE_STOPPED = 3,
    W1_MOVE_NO_ROUTE = 4, W1_MOVE_ENEMY_ARMY = 5
};

typedef struct {
    W1Selection *selection;
    W1Army *armies;
    W1Inventory *inventory;
    uint16_t *tiles;
    const int16_t *terrain_classes, *group_costs;
    int16_t army_count, player, selected_count, hero_selected;
    int16_t next_x, next_y;
    const W1Army *found[8]; /* The DOS stack search leaves these available to its caller. */
} W1AIMovement;

/* The original route builder returns up to 50 compass directions terminated by 255. */
typedef void (*W1BuildRoute)(void *context, int16_t x, int16_t y, int16_t route[W1_ROUTE_WORDS]);
typedef void (*W1ShowMove)(void *context);

int16_t w1_claim_nearby_towers(uint16_t *tiles, const int16_t terrain_classes[128],
                               int16_t player, int16_t x, int16_t y);
int16_t w1_move_ai_towards(W1AIMovement *move, int16_t target_x, int16_t target_y,
                           W1BuildRoute build_route, W1ShowMove show_move, void *context);

#endif
