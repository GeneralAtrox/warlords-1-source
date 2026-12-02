#ifndef WARLORDS1_CITIES_H
#define WARLORDS1_CITIES_H

#include "army.h"
#include "gameplay.h"

enum { W1_CITY_COUNT = 80, W1_CITY_LINKS = 6 };

/* Each scenario link stores the destination city plus one, or -1 for an unused slot. */
int16_t w1_list_city_neighbors(const int16_t links[W1_CITY_LINKS],
                               int16_t neighbors[W1_CITY_LINKS], int16_t *count);
int16_t w1_is_city_razed(const W1City *city, const uint16_t *tiles, const int16_t terrain_classes[128]);
int16_t w1_find_city_expansion_targets(const W1City cities[W1_CITY_COUNT],
                                       const int16_t links[W1_CITY_LINKS], uint8_t player,
                                       const uint16_t *tiles, const int16_t terrain_classes[128],
                                       int16_t neutral[W1_CITY_LINKS], int16_t *neutral_count);
int16_t w1_assess_city_threat(const W1City *city, int16_t city_number, int16_t turn, uint8_t player,
                              const int16_t human[8], const W1Army *armies, int16_t army_count);
int16_t w1_demo_assess_city_threat(const W1City *city, int16_t turn, uint8_t player,
                                   int16_t owned_cities, const W1Army *armies, int16_t army_count);
int16_t w1_demo_garrison_strength(const W1City *city, int16_t defense_bonus,
                                  const W1Army *armies, int16_t army_count);

#endif
