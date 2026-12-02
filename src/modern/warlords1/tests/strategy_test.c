#include "strategy.h"

static W1Inventory inventory;
static W1City cities[W1_CITY_COUNT];
static W1Army armies[3];
static int8_t levels[W1_CITY_COUNT];
static int16_t movement[16], human[8];
static const int16_t bonuses[] = {0,0,1,1,1,1,1,2,2,3,3, 0,0,0,0,1,1,1,2,2,3};
static W1Ruin ruins[W1_RUIN_COUNT];
static W1MagicItem items[W1_MAGIC_ITEMS];
static W1RuinPreferences preferences;

int main(void)
{
    W1StrategyMap map = {cities, levels, armies, 3, movement, bonuses, bonuses + 11, &inventory};
    W1ExplorationTargets targets = {ruins, &preferences, items, 0, 0};
    uint32_t seed = 0;
    int16_t count = -1;
    for (int i = 0; i < W1_CITY_COUNT; ++i)
        cities[i].owner = 15;
    cities[12].owner = 2;
    cities[12].x = 70;
    cities[12].y = 80;
    for (int i = 0; i < 3; ++i) {
        armies[i].x = 20;
        armies[i].y = 25;
        armies[i].strength = 4;
    }
    armies[0].type = 15;
    armies[1].type = 12;
    armies[2].type = 5;
    movement[12] = 5;
    if (w1_region_army_strength(&map, 20, 25, 0, &count) != 21 || count != 3)
        return 1;
    if (!w1_assign_warlord_strike(&map, &armies[0], 0, 3, 2, human, &seed) ||
        armies[1].destination_x != 12 || armies[0].destination_y != -1 || armies[2].destination_x != 0)
        return 2;
    for (int i = 0; i < W1_RUIN_COUNT; ++i)
        ruins[i].explored = 1;
    items[9].state = 1;
    items[9].terrain_class = 2;
    items[9].x = 20;
    items[9].y = 25;
    if (!w1_assign_hero_errand(&map, &targets, &armies[0], 0, 3, 2, human, &seed) ||
        armies[0].destination_x != 209 || armies[1].destination_x != 209 || armies[0].secondary_flags != 8)
        return 3;
    return 0;
}
