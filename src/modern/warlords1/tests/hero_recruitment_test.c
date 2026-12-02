#include "hero_recruitment.h"
#include <stdio.h>
#include <string.h>

static W1SavedGame game;
static W1HeroRules rules;
static W1Army armies[W1_ARMY_SLOTS];
static uint16_t tiles[W1_MAP_WIDTH * W1_MAP_HEIGHT];

int main(void)
{
    for (int edition = 0; edition < 2; ++edition) {
        W1HeroOffer offer = {0};
        uint32_t rng = 100;
        memset(&game, 0, sizeof game);
        memset(tiles, 0, sizeof tiles);
        for (int i = 0; i < W1_ARMY_SLOTS; ++i) {
            armies[i].type = armies[i].owner = -1;
            armies[i].x = armies[i].y = -1;
        }
        for (int i = 0; i < 64; ++i) strcpy(rules.names[i], "Ailith");
        game.production.tiles = tiles;
        game.production.armies = armies;
        game.production.high_water = 10;
        game.production.city_tile_dx[1] = game.production.city_tile_dx[3] = 1;
        game.production.city_tile_dy[2] = game.production.city_tile_dy[3] = 1;
        for (int i = 0; i < W1_CITY_COUNT; ++i) game.production.cities[i].owner = 15;
        W1ProductionCity *city = &game.production.cities[3];
        city->x = game.player_records[0].capital_x = 35;
        city->y = game.player_records[0].capital_y = 47;
        city->owner = 0;
        city->income = 19;
        game.city_counts[0] = 1;
        game.player_records[0].gold = 21;
        game.diplomacy.human[0] = 1;
        game.turn = 1;
        if (!w1_begin_first_turn((W1Edition)edition, &game, &rules, &offer, 0, &rng) ||
            offer.city != 3 || offer.price != 0 || offer.decision != W1_HERO_NAME ||
            game.player_records[0].gold != 40 || game.inventory.hero_count != 1) return 1;
        if (w1_handle_hero_input((W1Edition)edition, &game, &rules, &offer, W1_DECLINE_HIRE, NULL, &rng)) return 2;
        if (!w1_handle_hero_input((W1Edition)edition, &game, &rules, &offer, W1_CONFIRM_HERO_NAME, "Ailith", &rng) ||
            offer.recruit != &armies[0] || armies[0].type != 15 || armies[0].moves != 12 ||
            armies[0].home_city != 3 || strcmp((const char *)game.hero_name_bytes, "Ailith") ||
            !(tiles[47 * W1_MAP_WIDTH + 35] & 0x0800u)) return 3;
        game.turn = 4;
        offer.decision = W1_HERO_HIRE;
        offer.price = 32;
        if (!w1_handle_hero_input((W1Edition)edition, &game, &rules, &offer, W1_DECLINE_HIRE, NULL, &rng) ||
            game.player_records[0].gold != 40 || game.inventory.hero_count != 1) return 4;
        offer.decision = W1_HERO_HIRE;
        if (!w1_handle_hero_input((W1Edition)edition, &game, &rules, &offer, W1_ACCEPT_HIRE, NULL, &rng) ||
            !w1_handle_hero_input((W1Edition)edition, &game, &rules, &offer, W1_CONFIRM_HERO_NAME, "Elin", &rng) ||
            game.player_records[0].gold != 8 || game.inventory.hero_count != 2 ||
            armies[1].moves != (edition ? 12 : 16)) return 5;
    }
    puts("Both editions confirmed the starting hero, declined a paid offer, then hired another hero.");
    return 0;
}
