#include "cities.h"

static uint16_t tiles[W1_MAP_WIDTH * W1_MAP_HEIGHT];
static int16_t terrain_classes[128];

int main(void)
{
    W1City cities[W1_CITY_COUNT] = {{2, 2, 15}, {5, 6, 2}, {1, 1, 0}};
    int16_t links[6] = {1, -1, 2, 1, -1, -1}, out[6] = {-9,-9,-9,-9,-9,-9}, count = -1;
    int16_t human[8] = {0};
    W1Army armies[2] = {{0}};
    terrain_classes[0] = 10;
    if (w1_find_city_expansion_targets(cities, links, 0, tiles, terrain_classes, out, &count) != 1 ||
        count != 2 || out[0] != 0 || out[1] != 0 || out[2] != -9)
        return 1;
    tiles[7 * W1_MAP_WIDTH + 6] = 0x800;
    if (w1_find_city_expansion_targets(cities, links, 0, tiles, terrain_classes, out, &count) != -1)
        return 2;
    armies[1].x = 12;
    armies[1].y = 2;
    armies[1].owner = 1;
    armies[1].destination_x = -1;
    if (w1_assess_city_threat(cities, 0, 15, 0, human, armies, 2) != 1 ||
        w1_demo_assess_city_threat(cities, 15, 0, 2, armies, 2) != 2)
        return 3;
    armies[1].x = 3;
    armies[1].strength = 4;
    return w1_demo_garrison_strength(cities, 2, armies, 2) == 6 ? 0 : 4;
}
