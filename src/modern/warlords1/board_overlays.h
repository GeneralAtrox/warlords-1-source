#ifndef WARLORDS1_BOARD_OVERLAYS_H
#define WARLORDS1_BOARD_OVERLAYS_H

#include "picture.h"
#include "savegame.h"

typedef struct {
    const W1Picture *army_sheet;
    W1Picture *viewport;
    uint8_t transparent_color;
} W1BoardSprites;

int16_t w1_draw_ground_items(const W1SavedGame *game, const W1BoardSprites *sprites,
                             int tile_x, int tile_y);
void w1_draw_selection_cursor(const W1Picture *cursor, W1Picture *screen, int column, int row,
                              unsigned cell, unsigned color);
void w1_draw_army_stack(const W1BoardSprites *sprites, W1Picture *army_layer, int owner,
                        int unit_type, int count, int column, int row);
int16_t w1_draw_visible_armies(const W1SavedGame *game, const W1BoardSprites *sprites,
                               const W1Army *selected, int show_selected, int tile_x, int tile_y);

#endif
