#ifndef WARLORDS1_TILE_INFO_H
#define WARLORDS1_TILE_INFO_H
#include "player_orders.h"

typedef struct {
    char terrain[12][12], sites[5][16], neutral[16];
} W1TileLabels;

typedef enum { W1_INFO_EMPTY, W1_INFO_TERRAIN, W1_INFO_SITE, W1_INFO_CITY } W1InfoKind;
typedef struct {
    int16_t kind, x, y;
    char name[24], region[24], site_status[16], owner[20];
    int16_t defense, income;
} W1TileInfo;

typedef enum { W1_FOCUS_PICK = 3, W1_FOCUS_INFO = 5, W1_FOCUS_TOOL = 7 } W1FocusAction;
W1FocusAction w1_keyboard_focus_action(const W1SavedGame *game, int tool_active);
int w1_read_tile_labels(FILE *file, W1TileLabels *labels);
int w1_inspect_tile(const W1SavedGame *game, const W1PlayerRules *rules,
                    const W1TileLabels *labels, const char regions[8][24],
                    const char factions[9][20], int x, int y, W1TileInfo *info);
int w1_inspect_player_pixel(const W1PlayerOrders *orders, int px, int py, int shift,
                            int16_t *x, int16_t *y);
#endif
