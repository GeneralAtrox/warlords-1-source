#include "tile_info.h"
#include <string.h>

static W1SavedGame game;
static W1PlayerRules rules;
static W1TileLabels labels;
static char regions[8][24], factions[9][20];
static uint16_t tiles[W1_MAP_WIDTH * W1_MAP_HEIGHT];

int main(void)
{
    W1TileInfo info;
    W1PlayerOrders orders;
    int16_t x, y;
    game.production.tiles = tiles;
    game.production.player = 1;
    game.view.x = 100;
    game.view.y = 100;
    strcpy(labels.terrain[11], "terrain");
    strcpy(labels.sites[1], "explored");
    strcpy(labels.sites[4], "library");
    strcpy(labels.neutral, "neutral");
    strcpy(regions[7], "region 7");
    strcpy(factions[1], "side 1");
    rules.terrain[11] = rules.terrain[17] = 11;
    rules.terrain[86] = 10;
    tiles[109 + 1] = 17;
    if (!w1_inspect_tile(&game,&rules,&labels,regions,factions,1,1,&info) ||
        info.kind != W1_INFO_TERRAIN || strcmp(info.name, "terrain") ||
        strcmp(info.region, "region 7")) return 1;
    game.inventory.sites[7].x = game.inventory.sites[7].y = 1;
    strcpy(game.inventory.sites[7].name, "library site");
    game.inventory.sites[7].type = 1;
    tiles[110] = 11 | 0x8000;
    w1_inspect_tile(&game,&rules,&labels,regions,factions,1,1,&info);
    if (info.kind != W1_INFO_SITE || strcmp(info.site_status,"library")) return 2;
    tiles[110] = 17 | 0x8000;
    w1_inspect_tile(&game,&rules,&labels,regions,factions,1,1,&info);
    if (strcmp(info.site_status,"explored") || strcmp(info.name,"library site")) return 3;
    tiles[110] = 86;
    game.production.cities[0].x = game.production.cities[0].y = 1;
    game.production.cities[0].defense = -4;
    game.production.cities[0].income = 67;
    game.production.cities[0].owner = 15;
    game.production.cities[1].owner = 1;
    w1_inspect_tile(&game,&rules,&labels,regions,factions,1,1,&info);
    if (info.kind != W1_INFO_CITY || strcmp(info.owner,"neutral") ||
        info.defense != -4 || info.income != 67 || info.region[0]) return 4;
    tiles[100*109+100] = 0x0880;
    if (w1_keyboard_focus_action(&game,0) != W1_FOCUS_PICK ||
        w1_keyboard_focus_action(&game,1) != W1_FOCUS_TOOL) return 5;
    tiles[100*109+100] = 0x8100;
    if (w1_keyboard_focus_action(&game,0) != W1_FOCUS_INFO) return 6;
    w1_open_player_orders(&orders,W1_RETAIL_210,&game,&rules,NULL);
    rules.cursor_hotspots[11][0] = 5;
    rules.cursor_hotspots[11][1] = 6;
    tiles[0] = 0x0880;
    if (w1_inspect_player_pixel(&orders,45,23,0,&x,&y) ||
        !w1_inspect_player_pixel(&orders,45,23,1,&x,&y) || x != 1 || y != 1 ||
        w1_inspect_player_pixel(&orders,8,23,1,&x,&y)) return 7;
    return 0;
}
