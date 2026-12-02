#ifndef WARLORDS1_ARMY_H
#define WARLORDS1_ARMY_H
#include <stdint.h>

enum { W1_MAP_WIDTH = 109, W1_MAP_HEIGHT = 156, W1_ARMY_SLOTS = 2000 };

typedef struct {
    int16_t x, y;
    int8_t type, owner, max_moves, moves, strength, home_city;
    int16_t serial;
    int8_t hp;
    uint8_t reserved13;
    int16_t reserved14;
    int8_t upkeep;
    uint8_t reserved17, flags, secondary_flags;
    int16_t destination_x, destination_y;
} W1Army;

typedef struct {
    int16_t x, y, left, right, top, bottom;
} W1Viewport;

typedef struct {
    W1Army *leader, *slot[8];
    int16_t group_active, group_moves;
} W1Selection;

W1Army *w1_allocate_army_slot(W1Army armies[W1_ARMY_SLOTS], int16_t *high_water, int8_t owner);
int16_t w1_release_army_slot(W1Army *army, int16_t upkeep[8]);
int16_t w1_rebuild_army_occupancy(uint16_t *tiles, const W1Army *armies, int16_t high_water);
int16_t w1_move_attacking_stack(W1Selection *selection, W1Viewport *view, int16_t x, int16_t y,
                                int16_t anchor_x, int16_t anchor_y);

#endif
