#include "site_orders.h"
#include <stdio.h>
#include <string.h>

static W1SavedGame game;
static W1Army hero;
static uint16_t tiles[W1_MAP_WIDTH * W1_MAP_HEIGHT];
static int16_t terrain[128], costs[12], guardians[12];

int main(void)
{
    W1Selection group = {0};
    W1AIMovement move = {0};
    W1PathMap path = {0};
    W1BattleState war = {0};
    W1SiteSearch search = {0};
    W1Battlefield battle = {0};
    W1StrategyMap strategy = {0};
    uint32_t rng = 17;
    const int x = 40, y = 42;
    for (int i = 0; i < 12; ++i) costs[i] = 2;
    terrain[0] = 7;
    game.production.armies = &hero;
    game.production.tiles = tiles;
    game.production.high_water = 1;
    group.leader = group.slot[0] = &hero;
    move.selection = &group;
    move.inventory = &game.inventory;
    move.armies = &hero;
    move.tiles = tiles;
    move.terrain_classes = terrain;
    move.group_costs = costs;
    move.army_count = move.selected_count = move.hero_selected = 1;
    path.tiles = tiles;
    path.terrain_classes = terrain;
    path.movement_costs = costs;
    path.rng = &rng;
    war.game = &game;
    war.selection = &group;
    search.hero = &hero;
    search.guardian_strengths = guardians;
    guardians[1] = -20;
    for (int edition = 0; edition < 2; ++edition) {
        war.edition = path.edition = (W1Edition)edition;
        memset(tiles, 0, sizeof tiles);
        memset(&game.inventory, 0, sizeof game.inventory);
        W1SiteRecord *site = &game.inventory.sites[3];
        site->x = (int16_t)(x + 2); site->y = (int16_t)y;
        site->type = 4; site->guardian = 1; site->item_index = 6;
        hero.x = (int16_t)x; hero.y = (int16_t)y;
        hero.owner = 0; hero.type = 15; hero.strength = 6;
        hero.moves = 12; hero.destination_x = 103; hero.destination_y = 81;
        group.group_moves = 12;
        tiles[y * W1_MAP_WIDTH + x] = 0x0800u;
        w1_execute_ai_order(&war, &move, &path, &strategy, &battle, &search, &rng);
        W1ItemRecord *item = &game.inventory.items[6];
        if (hero.x != site->x || hero.y != site->y || hero.moves != 0 ||
            hero.destination_x != -1 || hero.destination_y != (edition ? 81 : -1) ||
            item->location != W1_ITEM_CARRIED || item->carrier_slot != 0 ||
            site->type != 0 || !(tiles[y * W1_MAP_WIDTH + x + 2] & 0x8000u)) return 1;

        /* A second search follows the already-explored branch without consuming a die. */
        uint32_t after = rng;
        if (w1_search_ai_site(&war, &search, &rng) || rng != after) return 2;
    }
    puts("Both editions marched a hero to a guarded site and equipped the recovered item.");
    return 0;
}
