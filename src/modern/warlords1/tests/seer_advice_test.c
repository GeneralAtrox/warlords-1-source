#include "seer_advice.h"

static W1SavedGame game;
static W1Army armies[2];
static uint16_t tiles[W1_MAP_WIDTH * W1_MAP_HEIGHT];

int main(void)
{
    W1PlayerOrders orders = {0};
    W1SeerAdvice advice = {0};
    uint32_t rng = 19;
    game.production.armies = armies;
    game.production.high_water = 2;
    game.production.tiles = tiles;
    game.inventory.sites[1].type = game.inventory.sites[7].type = 2;
    orders.game = &game;
    orders.rng = &rng;
    orders.hero = orders.selection.leader = &armies[0];
    orders.selection.group_active = 1;
    orders.selection.group_moves = armies[0].moves = 13;
    game.inventory.items[3].location = W1_ITEM_CARRIED;
    game.inventory.items[3].carrier_slot = 1;
    armies[1].owner = 6;
    for (int i = 0; i < W1_CITY_COUNT; ++i) game.production.cities[i].owner = 15;
    if (!w1_visit_seer(&orders, &advice, 1) || !game.seer_used || game.oracle_used ||
        advice.gift < 503 || advice.gift > 3500 || game.player_records[0].gold != advice.gift) return 1;
    uint32_t after_gift = rng;
    if (!w1_list_advice_items(&orders, &advice) || game.inventory.list.count != 14) return 2;
    advice.row = 3;
    if (!w1_choose_advice(&orders, &advice) || advice.city != 79 || advice.side != 6 ||
        armies[0].moves != 9 || game.group_moves != 9 || rng != after_gift) return 3;
    if (!w1_visit_seer(&orders, &advice, 1) || advice.gift || rng != after_gift) return 4;
    if (!w1_visit_seer(&orders, &advice, 7) || !advice.gift || !game.oracle_used) return 5;
    W1SiteRecord *site = &game.inventory.sites[39];
    site->type = 4;
    site->item_index = 3;
    site->guardian = 9;
    tiles[0] = 0x8000;
    if (!w1_list_advice_sites(&orders, &advice) || game.inventory.list.count != 40) return 6;
    advice.row = 39;
    if (!w1_choose_advice(&orders, &advice) || advice.contents != 4 || advice.guardian != -1 ||
        advice.item != 3 || advice.site != 39 || armies[0].moves != 5) return 7;
    if (w1_choose_advice(&orders, &advice) || armies[0].moves != 5) return 8;
    return 0;
}
