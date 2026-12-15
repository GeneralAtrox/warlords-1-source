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
void w1_draw_report_army_icon(W1Picture *frame, const W1Picture *sheet, unsigned side, unsigned type,
                             unsigned x, unsigned y, unsigned transparent);
void w1_draw_battle_flash(W1Picture *frame, const W1Picture *sheet, unsigned x, unsigned y);
void w1_draw_city_production_unit_icon(const W1BoardSprites *sprites, W1Picture *destination,
                                       int owner, int unit_type, int x, int y);
void w1_draw_army_stack(const W1BoardSprites *sprites, W1Picture *army_layer, int owner,
                        int unit_type, int count, int column, int row);
int16_t w1_draw_visible_armies(const W1SavedGame *game, const W1BoardSprites *sprites,
                               const W1Army *selected, int show_selected, int tile_x, int tile_y);

void w1_draw_focus_marker(const W1Picture *sprites, W1Picture *frame, int anchor_x, int anchor_y,
                          unsigned transparent);

/* Strategic map markers occupy six by three pixels on the 224 by 160 map. */
void w1_draw_strategic_marker(const W1Picture *sprites, W1Picture *frame, int left, int top,
                              int tile_x, int tile_y, int marker);
void w1_draw_strategic_cities(const W1Production *world, const W1Picture *sprites,
                              W1Picture *frame, int left, int top);
void w1_draw_city_vector_route(const W1Production *world, const W1Picture *sprites,
                               W1Picture *frame, int left, int top, int city);
void w1_draw_city_vector_targets(const W1Production *world, const W1Picture *sprites,
                                 W1Picture *frame, int left, int top, int city);
/* The same through a marker callback: the source city first (kind 1), then the others of the side from the last
   (kind 0, or 3 once four routes end there). */
typedef void (*W1CityMarker)(void *context, int city, int kind);
void w1_draw_city_vector_targets_with(const W1Production *world, int city, W1CityMarker marker, void *context);
#endif
