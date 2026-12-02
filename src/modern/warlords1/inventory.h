#ifndef WARLORDS1_INVENTORY_H
#define WARLORDS1_INVENTORY_H
#include "army.h"
#include "exploration.h"

enum { W1_HERO_SLOTS = 40, W1_OBJECT_LIST_CAPACITY = 50 };
enum W1ObjectQuery {
    W1_CLEAR_OBJECT_LIST = 0, W1_CARRIED_ITEMS = 2, W1_GROUND_ITEMS = 3,
    W1_ALL_SITES = 4, W1_ALL_ITEMS = 5
};
enum W1ItemLocation { W1_ITEM_ON_GROUND = 1, W1_ITEM_CARRIED = 3 };

typedef struct {
    char name[20];
    uint8_t effect;
    int8_t value;
    uint8_t location, reserved23;
    int16_t carrier_slot, x, y;
} W1ItemRecord;

typedef struct {
    int16_t x, y;
    char name[20];
    uint8_t type, item_index, guardian, reserved27;
} W1SiteRecord;

typedef struct {
    int16_t count;
    int16_t ids[W1_OBJECT_LIST_CAPACITY];
    const char *names[W1_OBJECT_LIST_CAPACITY];
} W1ObjectList;

typedef struct {
    W1ItemRecord items[W1_MAGIC_ITEMS];
    W1SiteRecord sites[W1_RUIN_COUNT];
    W1ObjectList list;
    uint8_t hero_active[W1_HERO_SLOTS];
    int16_t hero_count;
} W1Inventory;

int16_t w1_build_object_list(W1Inventory *world, int16_t query, int16_t x, int16_t y,
                             const W1Army *armies, int16_t high_water, const W1Army *carrier);
int16_t w1_drop_fallen_hero_items(W1Inventory *world, const W1Army *armies, int16_t high_water,
                                  const W1Army *hero, int16_t x, int16_t y);
int16_t w1_hero_strength_item_bonus(W1Inventory *world, const W1Army *armies,
                                    int16_t high_water, const W1Army *hero);
void w1_pick_up_tile_items(W1Inventory *inventory, const W1Army *armies, int16_t army_count,
                           int16_t x, int16_t y);
#endif
