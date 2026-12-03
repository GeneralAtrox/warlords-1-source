#include "ruin_encounter.h"
#include "player_search.h"

static W1SavedGame game;
static W1Army pool[12];
static uint16_t tiles[W1_MAP_WIDTH * W1_MAP_HEIGHT];
static W1PlayerRules rules;

int main(void)
{
    W1PlayerOrders orders;
    W1PlayerSearch search;
    W1RuinEncounter result;
    uint32_t seed = 91;
    game.production.armies = pool;
    game.production.tiles = tiles;
    game.production.high_water = 2;
    game.inventory.sites[9].x = pool[1].x = 25;
    game.inventory.sites[9].y = pool[1].y = 40;
    pool[1].type = 15;
    rules.terrain[12] = 11;
    uint16_t *tile = &tiles[40*W1_MAP_WIDTH + 25];
    for (int edition = 0; edition <= 1; ++edition) {
        w1_open_player_orders(&orders,(W1Edition)edition,&game,&rules,&seed);
        *tile = 12;
        game.inventory.sites[9].type = 5;
        orders.selection.leader = orders.hero = &pool[1];
        pool[1].moves = 23;
        pool[1].strength = 9;
        if (w1_search_player_tile(&orders,&search) != W1_SEARCH_HERO_ENCOUNTER || search.site != 9) return 1;
        if (w1_enter_hero_ruin(&orders,9,NULL,NULL,&result) != W1_RUIN_ALTAR || pool[1].moves != 3) return 2;
        uint32_t before = seed;
        if (w1_answer_hero_ruin(&orders,&result,0) != W1_RUIN_LEFT || orders.selection.leader ||
            *tile != 12 || seed != before) return 3;
        orders.selection.leader = &pool[1];
        if (w1_enter_hero_ruin(&orders,9,NULL,NULL,&result) != W1_RUIN_ALTAR || pool[1].moves) return 4;
        if (w1_answer_hero_ruin(&orders,&result,1) != W1_RUIN_STRENGTH || pool[1].strength != 9 ||
            !(*tile & 0x8000u) || seed == before) return 5;
        *tile = 12;
        game.inventory.sites[9].type = 4;
        game.inventory.sites[9].item_index = 3;
        orders.selection.leader = &pool[1];
        if (w1_enter_hero_ruin(&orders,9,NULL,NULL,&result) != W1_RUIN_ARTIFACT || result.amount != 3 ||
            game.inventory.items[3].location != W1_ITEM_ON_GROUND || game.inventory.items[3].x != 25 ||
            game.inventory.items[3].y != 40 || game.inventory.sites[9].type || orders.selection.leader) return 6;
    }
    return 0;
}
