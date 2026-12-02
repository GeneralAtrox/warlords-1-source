#include "cities.h"
#include "warlords1.h"

int16_t w1_list_city_neighbors(const int16_t links[W1_CITY_LINKS],
                               int16_t neighbors[W1_CITY_LINKS], int16_t *count)
{
    int16_t total = 0;
    for (int slot = 0; slot < W1_CITY_LINKS; ++slot) {
        if (links[slot] != -1)
            neighbors[total++] = links[slot] - 1;
    }
    *count = total;
    return 1;
}

int16_t w1_is_city_razed(const W1City *city, const uint16_t *tiles, const int16_t terrain_classes[128])
{
    return terrain_classes[tiles[city->y * W1_MAP_WIDTH + city->x] & 0x7f] != 10;
}

int16_t w1_find_city_expansion_targets(const W1City cities[W1_CITY_COUNT],
                                       const int16_t links[W1_CITY_LINKS], uint8_t player,
                                       const uint16_t *tiles, const int16_t terrain_classes[128],
                                       int16_t neutral[W1_CITY_LINKS], int16_t *neutral_count)
{
    int16_t neighbors[W1_CITY_LINKS], count;
    int16_t enemy = -1, total = 0;
    w1_list_city_neighbors(links, neighbors, &count);
    for (int i = 0; i < count; ++i) {
        int16_t index = neighbors[i];
        const W1City *city = &cities[index];
        if (w1_is_city_razed(city, tiles, terrain_classes))
            continue;
        if (city->owner == 15) {
            neutral[total++] = index;
        } else if (city->owner != player) {
            const uint16_t *tile = &tiles[city->y * W1_MAP_WIDTH + city->x];
            if (!((tile[0] | tile[1] | tile[W1_MAP_WIDTH] | tile[W1_MAP_WIDTH + 1]) & 0x800))
                enemy = index;
        }
    }
    *neutral_count = total;
    return enemy;
}

/* The DOS AI takes the absolute value and adds the two coordinates in 16-bit registers. */
static int16_t city_army_distance(const W1City *city, const W1Army *army)
{
    int16_t dx = (int16_t)((uint16_t)city->x - (uint16_t)army->x);
    int16_t dy = (int16_t)((uint16_t)city->y - (uint16_t)army->y);
    return (int16_t)((uint16_t)w1_ms_abs(dx) + (uint16_t)w1_ms_abs(dy));
}

int16_t w1_assess_city_threat(const W1City *city, int16_t city_number, int16_t turn, uint8_t player,
                              const int16_t human[8], const W1Army *armies, int16_t army_count)
{
    if (turn > 15)
        return 2;
    int16_t threat = 0;
    for (int i = army_count - 1; i >= 0; --i) {
        const W1Army *army = &armies[i];
        if (army->x == -1 || army->owner == player || city_army_distance(city, army) >= 20)
            continue;
        if (human[army->owner] == 1 || army->destination_x == city_number)
            return 2;
        threat = 1;
    }
    return threat;
}

int16_t w1_demo_assess_city_threat(const W1City *city, int16_t turn, uint8_t player,
                                   int16_t owned_cities, const W1Army *armies, int16_t army_count)
{
    if (turn > 15)
        return 2;
    if (owned_cities < 2)
        return 0;
    int16_t threat = 0;
    for (int i = army_count - 1; i >= 0; --i) {
        if (armies[i].owner == player)
            continue;
        int16_t distance = city_army_distance(city, &armies[i]);
        if (distance <= 10)
            return 2;
        if (distance <= 20)
            threat = 1;
    }
    return threat;
}

int16_t w1_demo_garrison_strength(const W1City *city, int16_t defense_bonus,
                                  const W1Army *armies, int16_t army_count)
{
    int32_t strength = 0;
    for (int i = 0; i < army_count; ++i) {
        const W1Army *army = &armies[i];
        if (army->x >= city->x && army->x <= city->x + 1 &&
            army->y >= city->y && army->y <= city->y + 1)
            strength += army->strength + defense_bonus;
    }
    return (int16_t)strength;
}
