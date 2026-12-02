#include "scenario.h"
#include <stdlib.h>
#include <string.h>

int16_t w1_load_illuria_map(FILE *file, uint16_t *tiles)
{
    size_t count = W1_MAP_WIDTH * W1_MAP_HEIGHT;
    uint8_t *bytes = malloc(count * 2);
    if (!bytes)
        return 0;
    int ok = file && fread(bytes, 2, count, file) == count;
    if (ok) {
        for (size_t i = 0; i < count; ++i)
            tiles[i] = ((uint16_t)bytes[2 * i] << 8) | bytes[2 * i + 1];
    }
    free(bytes);
    return (int16_t)ok;
}

int16_t w1_initialize_world_state(W1Edition edition, W1SavedGame *game, W1ScenarioSetup *setup,
                                  uint32_t *rng)
{
    W1Production *world = &game->production;
    game->surrender_offered = game->seer_used = game->oracle_used = 0;
    game->turn = 1;
    world->high_water = 10;
    for (int i = 0; i < W1_ARMY_SLOTS; ++i) {
        world->armies[i].x = world->armies[i].y = -1;
        world->armies[i].owner = -1;
    }
    game->selected_army_offset = game->saved_word_aa60 = 0;
    setup->selected_army = NULL;
    setup->army_cursor = world->armies;
    memset(setup->ai_memory, 0, sizeof(setup->ai_memory));
    for (int side = 0; side < 8; ++side) {
        const W1SavedPlayer *player = &game->player_records[side];
        int start = player->capital_y * W1_MAP_WIDTH + player->capital_x;
        for (int y = 0; y < 2; ++y) {
            for (int x = 0; x < 2; ++x) {
                uint16_t *tile = &world->tiles[start + y * W1_MAP_WIDTH + x];
                *tile = (uint16_t)((*tile & 0xf87fu) | (side << 7));
            }
        }
    }
    int aggressor = w1_dice(rng, 1, 8, -1);
    if (aggressor == 8) {
        /* Player records abut the first item's name in both executables. */
        game->inventory.items[0].name[4] = 1;
        game->inventory.items[0].name[5] = 0;
    } else {
        game->player_records[aggressor].aggressor = 1;
    }
    w1_initialize_ai_hostility(edition, &game->diplomacy, rng);
    memcpy(setup->symbols, setup->initial_symbols, sizeof(setup->symbols));
    return 1;
}

int16_t w1_place_ruin_contents(W1SavedGame *game, W1ScenarioSetup *setup, uint32_t *rng)
{
    W1Inventory *inventory = &game->inventory;
    for (int i = 0; i < W1_RUIN_COUNT; ++i) {
        const W1SiteRecord *site = &inventory->sites[i];
        game->production.tiles[site->y * W1_MAP_WIDTH + site->x] &= 0x7fffu;
    }
    for (int i = 0; i < W1_MAGIC_ITEMS; ++i) {
        int index;
        do {
            index = w1_dice(rng, 1, 32, 7);
        } while (setup->used_sites[index]);
        setup->used_sites[index] = 1;
        inventory->items[i].location = 2;
        inventory->items[i].carrier_slot = (int16_t)index;
        if (index == W1_RUIN_COUNT) {
            setup->following_site_word[0] = 4;
            setup->following_site_word[1] = (uint8_t)i;
        } else {
            inventory->sites[index].type = 4;
            inventory->sites[index].item_index = (uint8_t)i;
        }
    }
    for (int i = 8; i < W1_RUIN_COUNT; ++i) {
        if (!setup->used_sites[i]) {
            int type = w1_dice(rng, 1, 6, 4);
            inventory->sites[i].type = (uint8_t)(type > 8 ? 8 : type);
            inventory->sites[i].item_index = 0;
            setup->used_sites[i] = 1;
        }
    }
    for (int i = 0; i < 8; ++i)
        inventory->sites[i].guardian = 0;
    for (int i = 8; i < W1_RUIN_COUNT; ++i) {
        W1SiteRecord *site = &inventory->sites[i];
        if (site->type == 8) {
            int guardian = w1_dice(rng, 1, 5, 4);
            if ((i == 9 || i == 14 || i == 24 || i == 29) && (guardian == 5 || guardian == 8))
                ++guardian;
            site->guardian = (uint8_t)guardian;
        } else {
            site->guardian = (uint8_t)w1_dice(rng, 1, 9, 0);
        }
    }
    return 1;
}

void w1_start_new_game(W1Edition edition, W1SavedGame *game, W1ScenarioSetup *setup, uint32_t *rng)
{
    w1_initialize_world_state(edition, game, setup, rng);
    w1_place_ruin_contents(game, setup, rng);
}
