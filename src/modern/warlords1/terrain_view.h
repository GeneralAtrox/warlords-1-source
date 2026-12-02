#ifndef WARLORDS1_TERRAIN_VIEW_H
#define WARLORDS1_TERRAIN_VIEW_H

#include "picture.h"

enum { W1_TERRAIN_VIEW_WIDTH = 360, W1_TERRAIN_VIEW_HEIGHT = 160 };

/* Draw the ground beneath cities, armies and other map overlays. The origin
 * is the upper-left tile in the current game, in map coordinates. */
int16_t w1_draw_viewport_terrain(const uint16_t *map, int left, int top,
                                 const W1Picture *scenery, W1Picture *destination);

#endif
