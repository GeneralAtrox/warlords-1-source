#ifndef WARLORDS1_LEGACY_P3C_B3_H
#define WARLORDS1_LEGACY_P3C_B3_H
#include <stdint.h>

#include "pathfinding.h"

/* Shared helpers of the lane 4B route wrappers (legacy_p3c_b3a.c) and march wrappers (legacy_p3c_b3b.c). */
typedef struct {
    W1PathMap map;
    int16_t classes[128], costs[16];
    uint32_t rng;
} RouteMapP3c3;

void load_words_p3c3(int16_t *out, const uint8_t *bytes, int count);
void load_map_p3c3(RouteMapP3c3 *route, const uint8_t *tiles, const uint8_t *costs, const uint8_t *classes,
                   const uint8_t *dice, int16_t player, int16_t avoid, int16_t water);
void store_dice_p3c3(uint8_t *dice, uint32_t state);
void pick_costs_p3c3(uint8_t *costs, const uint8_t *group, const uint8_t *group_costs, const uint8_t *types,
                     uint16_t type);
int16_t route_p3c3(const W1Army *leader, int16_t sx, int16_t sy, int16_t tx, int16_t ty, int16_t water,
                   uint8_t *route, const uint8_t *tiles, const uint8_t *costs, const uint8_t *classes,
                   const uint8_t *avoid, const uint8_t *player, uint8_t *dice);
#endif
