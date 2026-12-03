#include "tile_info.h"
#include "scenario_extensions.h"
#include <string.h>

int w1_read_tile_labels(FILE *file, W1TileLabels *labels)
{
    int result = w1_read_scenario_extension(file, "W1TILTXT", labels, sizeof *labels);
    if (result != 1) return result;
    for (int i = 0; i < 12; ++i)
        if (!memchr(labels->terrain[i], 0, sizeof labels->terrain[i])) return -1;
    for (int i = 0; i < 5; ++i)
        if (!memchr(labels->sites[i], 0, sizeof labels->sites[i])) return -1;
    return memchr(labels->neutral, 0, sizeof labels->neutral) ? 1 : -1;
}

static void describe_city(W1TileInfo *info, const W1ProductionCity *city,
                          const W1TileLabels *labels, const char factions[9][20])
{
    info->kind = W1_INFO_CITY;
    memcpy(info->name, city->name, sizeof city->name);
    if (city->owner == 15)
        strcpy(info->owner, labels->neutral);
    else if ((unsigned)city->owner < 8)
        memcpy(info->owner, factions[city->owner], sizeof info->owner - 1);
    info->defense = city->defense;
    info->income = city->income;
}

static void describe_site(W1TileInfo *info, const W1SiteRecord *site,
                          const W1TileLabels *labels, uint16_t tile)
{
    info->kind = W1_INFO_SITE;
    memcpy(info->name, site->name, sizeof site->name);
    if ((tile & 127) != 11)
        strcpy(info->site_status, labels->sites[(tile & 0x8000u) != 0]);
    else if (site->type >= 1 && site->type <= 3)
        strcpy(info->site_status, labels->sites[5 - site->type]);
}

static void describe_terrain(W1TileInfo *info, const W1TileLabels *labels, int terrain)
{
    info->kind = W1_INFO_TERRAIN;
    strcpy(info->name, labels->terrain[terrain]);
}

int w1_inspect_tile(const W1SavedGame *game, const W1PlayerRules *rules,
                    const W1TileLabels *labels, const char regions[8][24],
                    const char factions[9][20], int x, int y, W1TileInfo *info)
{
    memset(info, 0, sizeof *info);
    if ((unsigned)x >= W1_MAP_WIDTH || (unsigned)y >= W1_MAP_HEIGHT) return 0;
    const W1Production *world = &game->production;
    uint16_t tile = world->tiles[y * W1_MAP_WIDTH + x];
    int terrain = rules->terrain[tile & 127];
    if ((unsigned)terrain >= 12) return 0;
    info->x = (int16_t)x;
    info->y = (int16_t)y;
    if (terrain == 10) {
        for (int i = 0; i < W1_CITY_COUNT; ++i) {
            const W1ProductionCity *city = &world->cities[i];
            if ((city->x == x || city->x == x - 1) && (city->y == y || city->y == y - 1)) {
                describe_city(info, city, labels, factions);
                break;
            }
        }
        return 1;
    }

    int region = (game->view.y * 2 / W1_MAP_HEIGHT) * 4 + game->view.x * 4 / W1_MAP_WIDTH;
    if ((unsigned)region < 8) memcpy(info->region, regions[region], sizeof info->region - 1);
    if (terrain == 11) {
        for (int i = 0; i < W1_RUIN_COUNT; ++i) {
            const W1SiteRecord *site = &game->inventory.sites[i];
            if (site->x == x && site->y == y) {
                describe_site(info, site, labels, tile);
                return 1;
            }
        }
    }
    describe_terrain(info, labels, terrain);
    return 1;
}

W1FocusAction w1_keyboard_focus_action(const W1SavedGame *game, int tool_active)
{
    int x = game->view.x, y = game->view.y;
    if (tool_active || (unsigned)x >= W1_MAP_WIDTH || (unsigned)y >= W1_MAP_HEIGHT)
        return W1_FOCUS_TOOL;
    uint16_t tile = game->production.tiles[y * W1_MAP_WIDTH + x];
    if ((tile & 0x0800u) && ((tile >> 7) & 15) == game->production.player) return W1_FOCUS_PICK;
    return W1_FOCUS_INFO;
}

int w1_inspect_player_pixel(const W1PlayerOrders *orders, int px, int py, int shift,
                            int16_t *x, int16_t *y)
{
    if (px <= 8 || px >= 367 || py <= 5 || py >= 164) return 0;
    const W1Viewport *view = &orders->game->view;
    const W1Production *world = &orders->game->production;
    int column = view->left + (px - 8) / 40;
    int row = view->top + (py - 5) / 20;
    if ((unsigned)column >= W1_MAP_WIDTH || (unsigned)row >= W1_MAP_HEIGHT) return 0;
    uint16_t tile = world->tiles[row * W1_MAP_WIDTH + column];
    if (!shift && (orders->selection.leader || ((tile & 0x0800u) && ((tile >> 7) & 15) == world->player)))
        return 0;
    *x = (int16_t)(view->left + (px + orders->rules->cursor_hotspots[11][0] - 8) / 40);
    *y = (int16_t)(view->top + (py + orders->rules->cursor_hotspots[11][1] - 5) / 20);
    return (unsigned)*x < W1_MAP_WIDTH && (unsigned)*y < W1_MAP_HEIGHT;
}
