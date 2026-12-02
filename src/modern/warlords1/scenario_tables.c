#include "scenario.h"
#include <string.h>

/* Read into a fresh, zero-initialized game with separately allocated armies and tiles.
 * prepare_scenario.py extracts these data records from the user's original executable. */
int w1_read_scenario_tables(FILE *file, W1Edition *edition, W1SavedGame *game, W1ScenarioSetup *setup)
{
    unsigned char header[8];
    if (!file || fread(header, 1, sizeof(header), file) != sizeof(header) ||
        memcmp(header, "W1SCEN1", 7) != 0 || header[7] > W1_DEMO_102)
        return 0;
    *edition = (W1Edition)header[7];
    W1Production *world = &game->production;
    W1Inventory *inventory = &game->inventory;
#define READ(field) do { if (fread(field, 1, sizeof(field), file) != sizeof(field)) return 0; } while (0)
    READ(world->cities);
    READ(world->serials);
    READ(world->upkeep);
    READ(game->income);
    READ(game->city_counts);
    READ(game->alive);
    READ(game->player_records);
    READ(inventory->items);
    READ(inventory->sites);
    READ(inventory->hero_active);
    READ(game->diplomacy.human);
    READ(game->difficulty);
    READ(game->diplomacy.preferred_enemy);
    READ(world->city_tile_dx);
    READ(world->city_tile_dy);
    READ(setup->initial_symbols);
    READ(setup->following_site_word);
    READ(world->port_dx);
    READ(world->port_dy);
    READ(setup->used_sites);
#undef READ
    for (int side = 0; side < 8; ++side) {
        W1SavedPlayer *player = &game->player_records[side];
        if (player->capital_x < 0 || player->capital_x >= W1_MAP_WIDTH - 1 ||
            player->capital_y < 0 || player->capital_y >= W1_MAP_HEIGHT - 1)
            return 0;
        for (int table = 0; table < 2; ++table) {
            int rival = game->diplomacy.preferred_enemy[table][side];
            if (rival < 0 || rival >= 8)
                return 0;
        }
    }
    for (int i = 0; i < W1_RUIN_COUNT; ++i) {
        W1SiteRecord *site = &inventory->sites[i];
        if (site->x < 0 || site->x >= W1_MAP_WIDTH || site->y < 0 || site->y >= W1_MAP_HEIGHT ||
            setup->used_sites[i] != (i < 8))
            return 0;
    }
    return 1;
}
