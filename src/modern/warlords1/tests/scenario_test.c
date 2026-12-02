#include "scenario.h"
#include <string.h>

static W1SavedGame game;
static W1ScenarioSetup setup;
static W1Army armies[W1_ARMY_SLOTS];
static uint16_t tiles[W1_MAP_WIDTH * W1_MAP_HEIGHT];

int main(void)
{
    FILE *map = tmpfile();
    if (!map)
        return 1;
    for (int i = 0; i < W1_MAP_WIDTH * W1_MAP_HEIGHT; ++i) {
        fputc((i >> 8) | 0x80, map);
        fputc(i & 255, map);
    }
    rewind(map);
    if (!w1_load_illuria_map(map, tiles) || tiles[0] != 0x8000 ||
        tiles[W1_MAP_WIDTH] != (0x8000 | W1_MAP_WIDTH) ||
        tiles[W1_MAP_WIDTH * W1_MAP_HEIGHT - 1] != (0x8000 | (W1_MAP_WIDTH * W1_MAP_HEIGHT - 1)))
        return 2;
    if (w1_load_illuria_map(map, tiles) || tiles[0] != 0x8000)
        return 3;
    fclose(map);
    for (int i = 0; i < 8; ++i) {
        game.player_records[i].capital_x = (int16_t)(2 + i * 3);
        game.player_records[i].capital_y = 2;
        game.diplomacy.human[i] = 1;
    }
    for (int i = 0; i < W1_RUIN_COUNT; ++i) {
        game.inventory.sites[i].x = (int16_t)(40 + i);
        game.inventory.sites[i].y = 100;
        game.inventory.sites[i].guardian = 15;
    }
    game.production.armies = armies;
    game.production.tiles = tiles;
    armies[1999].moves = 15;
    memset(setup.used_sites, 1, 8);
    uint32_t rng = 32638;
    w1_start_new_game(W1_RETAIL_210, &game, &setup, &rng);
    if (game.turn != 1 || game.production.high_water != 10 || armies[1999].owner != -1 ||
        armies[1999].x != -1 || armies[1999].moves != 15 || setup.army_cursor != armies ||
        (tiles[2 * W1_MAP_WIDTH + 23] & 0x0780) != 7 * 128)
        return 4;
    if (game.inventory.items[0].carrier_slot != 40 || !setup.used_sites[40] ||
        setup.following_site_word[0] != 4 || setup.following_site_word[1] != 0 ||
        (tiles[100 * W1_MAP_WIDTH + 79] & 0x8000) || game.inventory.sites[0].guardian)
        return 5;
    rng = 30091;
    memcpy(game.inventory.items[0].name, "Shield", 7);
    w1_initialize_world_state(W1_RETAIL_210, &game, &setup, &rng);
    return game.inventory.items[0].name[4] == 1 && game.inventory.items[0].name[5] == 0 ? 0 : 6;
}
