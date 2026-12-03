#include "hero_ai.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "Hero AI test failed on line %d\n", __LINE__); return 1; } } while (0)

static uint16_t tiles[W1_MAP_WIDTH * W1_MAP_HEIGHT];
static W1City cities[80];
static W1Ruin ruins[40];
static W1Inventory inventory;
static int16_t links[80][6], orders[80], production[80];

int main(void)
{
    int16_t terrain[128] = {0}, human[8] = {0}, war[8] = {0}, restricted[7] = {0};
    int16_t move[16] = {0}, defense[11] = {0}, current = -1;
    int8_t levels[80] = {0};
    W1Army units[3] = {{0}};
    W1RuinPreferences preference = {0};
    W1ExplorationTargets targets = {0};
    targets.ruins = ruins;
    targets.preferences = &preference;
    W1StrategyMap map = {0};
    map.cities = cities;
    map.defense_levels = levels;
    map.armies = units;
    map.army_count = 3;
    map.movement_classes = move;
    map.defense_bonuses = defense;
    map.inventory = &inventory;
    W1DemoHeroAI ai = {0};
    ai.map = &map;
    ai.exploration = &targets;
    ai.tiles = tiles;
    ai.terrain_classes = terrain;
    ai.human = human;
    ai.war_targets = war;
    ai.city_links = (const int16_t (*)[6])links;
    ai.city_orders = orders;
    ai.restricted_cities = restricted;
    ai.player = 1;
    ai.out_of_city_order = -1;
    uint32_t rng = 3501;
    for (int i = 0; i < 80; ++i) {
        orders[i] = -1;
        for (int j = 0; j < 6; ++j) links[i][j] = -1;
    }
    for (int i = 0; i < 40; ++i) ruins[i].explored = 1;
    cities[1].x = 22; cities[1].y = 26; cities[1].owner = 2;
    tiles[26 * W1_MAP_WIDTH + 22] = 1;
    terrain[1] = 10;
    for (int i = 0; i < 3; ++i) {
        units[i].x = 37; units[i].y = 41; units[i].type = i == 2 ? 10 : 15;
        units[i].owner = i == 1 ? 2 : 1;
        units[i].destination_x = -1;
    }
    int16_t selected = 70;
    CHECK(!w1_demo_select_ai_city(&ai, 1, 0, 0, 3, 7, &selected) && selected == 70);
    CHECK(w1_demo_select_ai_city(&ai, 1, 0, 0, 37, 41, &selected) && selected == 1);
    ai.out_of_city_order = 9;
    CHECK(w1_demo_assign_hero_errand(&ai, &units[0], &rng) && units[0].destination_x == -1);
    ai.out_of_city_order = -1;
    CHECK(w1_demo_assign_hero_errand(&ai, &units[0], &rng) && units[0].destination_x == 1 && units[2].destination_x == 1);
    CHECK(units[0].secondary_flags == 0);
    W1ItemRecord *item = &inventory.items[0];
    item->x = 37; item->y = 41; item->location = W1_ITEM_ON_GROUND;
    w1_demo_pick_up_tile_items(&map, 37, 41);
    CHECK(item->location == W1_ITEM_CARRIED && item->carrier_slot == 0);
    uint8_t *data = calloc(0x8100u, 1), shadow[128] = {0};
    CHECK(data);
    W1DemoOrderMemory memory = {0};
    memory.data_segment = data;
    memory.map_segment = shadow;
    CHECK(w1_demo_order_expired(&ai, &memory, 200));
    item->location = W1_ITEM_ON_GROUND;
    CHECK(!w1_demo_order_expired(&ai, &memory, 200));
    shadow[0x43] = 0x80;
    CHECK(w1_demo_order_expired(&ai, &memory, 200));
    units[0].destination_x = -1;
    units[0].secondary_flags = 8;
    preference.use_alternate = 255;
    CHECK(w1_demo_plan_special_and_hero_orders(&ai, &memory, production, &preference, &current, 20, &rng));
    CHECK(preference.use_alternate < 2 && current == -1 && units[0].destination_x == 1);
    CHECK(item->location == W1_ITEM_CARRIED && item->carrier_slot == 0);
    /* The default item 2 lookup exceeds this three-army test pool. The
     * caller can retry without consuming a roll or picking up another item. */
    units[2].destination_x = 202;
    inventory.items[2].location = W1_ITEM_ON_GROUND;
    item->location = W1_ITEM_ON_GROUND;
    preference.use_alternate = 255;
    uint32_t previous_rng = rng;
    CHECK(w1_demo_plan_special_and_hero_orders(&ai, NULL, production, &preference, &current, 20, &rng) == -1);
    CHECK(rng == previous_rng && preference.use_alternate == 255 && units[2].destination_x == 202);
    CHECK(item->location == W1_ITEM_ON_GROUND);
    free(data);
    return 0;
}
