#include "player_search.h"

static int16_t moves_after_search(int16_t moves, int16_t cost)
{
    return moves > cost ? moves - cost : 0;
}

void w1_spend_search_movement(W1Selection *selection, W1Army *hero, int16_t cost)
{
    if (hero) {
        hero->moves = (int8_t)moves_after_search(hero->moves, cost);
        if (selection->group_active && selection->group_moves > hero->moves)
            selection->group_moves = hero->moves;
    } else if (selection->group_active) {
        selection->group_moves = moves_after_search(selection->group_moves, cost);
        for (int i = 0; i < 8; ++i) {
            W1Army *unit = selection->slot[i];
            if (unit) unit->moves = (int8_t)moves_after_search(unit->moves, cost);
        }
    } else if (selection->leader) {
        selection->leader->moves = (int8_t)moves_after_search(selection->leader->moves, cost);
    }
}

int16_t w1_bless_selected_armies(W1Selection *selection, int16_t site)
{
    /* Each of Illuria's four temples grants a separate, permanent blessing. */
    static const uint8_t blessing[] = {2, 0, 4, 0, 0, 8, 16};
    uint8_t flag = site >= 0 && site < 7 ? blessing[site] : 0;
    int16_t blessed = 0;
    int count = selection->group_active ? 8 : 1;
    for (int i = 0; i < count; ++i) {
        W1Army *unit = selection->group_active ? selection->slot[i] : selection->leader;
        if (!unit) continue;
        if (flag && !(unit->flags & flag)) {
            unit->flags |= flag;
            ++unit->strength;
            ++blessed;
        }
        if (unit->strength > 9) unit->strength = 9;
    }
    return blessed;
}

W1SearchResult w1_search_player_tile(W1PlayerOrders *orders, W1PlayerSearch *result)
{
    W1Army *leader = orders->selection.leader;
    W1SavedGame *game = orders->game;
    W1Inventory *inventory = &game->inventory;
    result->site = -1;
    result->newly_blessed = 0;
    if (!leader) return W1_SEARCH_NO_ARMY;
    if (leader->moves < 1) return W1_SEARCH_EXHAUSTED;
    int x = leader->x, y = leader->y;
    if (x < 0 || x >= W1_MAP_WIDTH || y < 0 || y >= W1_MAP_HEIGHT) return W1_SEARCH_NO_ARMY;
    uint16_t tile = game->production.tiles[(unsigned)y * W1_MAP_WIDTH + x];
    if (orders->rules->terrain[tile & 127] == 11) {
        for (int i = 0; i < W1_RUIN_COUNT; ++i) {
            const W1SiteRecord *site = &inventory->sites[i];
            if (site->x != x || site->y != y) continue;
            result->site = (int16_t)i;
            if (site->type == 3) {
                result->newly_blessed = w1_bless_selected_armies(&orders->selection, (int16_t)i);
                return W1_SEARCH_TEMPLE;
            }
            if (orders->hero && !(tile & 0x8000)) return W1_SEARCH_HERO_ENCOUNTER;
            break;
        }
    }
    w1_build_object_list(inventory, W1_GROUND_ITEMS, (int16_t)x, (int16_t)y,
                         game->production.armies, game->production.high_water, NULL);
    w1_spend_search_movement(&orders->selection, (tile & 0x8000) ? NULL : orders->hero, 4);
    if (orders->selection.group_active) game->group_moves = orders->selection.group_moves;
    return W1_SEARCH_GROUND;
}
