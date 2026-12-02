#include "inventory.h"
#include <stdio.h>

static W1Inventory world;
#define CHECK(test) do { if (!(test)) { fprintf(stderr, "Inventory test failed on line %d\n", __LINE__); return 1; } } while (0)

int main(void)
{
    W1Army armies[2] = {{0}};
    W1Army *hero = &armies[1];
    hero->serial = 39;
    world.hero_active[39] = 1;
    world.hero_count = 1;
    for (int i = 0; i < 4; ++i) {
        world.items[i].carrier_slot = i == 2 ? 0 : 1;
        world.items[i].location = W1_ITEM_CARRIED;
        world.items[i].effect = i == 3 ? 2 : 1;
        world.items[i].value = i == 0 ? -128 : 127;
    }
    CHECK(w1_hero_strength_item_bonus(&world, armies, 2, hero) == -1);
    CHECK(world.list.count == 3 && world.list.ids[2] == 3);
    CHECK(w1_drop_fallen_hero_items(&world, armies, 2, hero, 108, 155) == 1);
    CHECK(world.hero_count == 0 && world.hero_active[39] == 0);
    CHECK(world.items[2].location == W1_ITEM_CARRIED);
    CHECK(w1_build_object_list(&world, W1_GROUND_ITEMS, 108, 155, armies, 2, NULL) == 1);
    CHECK(world.list.count == 3 && world.list.names[2] == world.items[3].name);
    CHECK(w1_build_object_list(&world, W1_ALL_SITES, 0, 0, armies, 2, NULL) == 1);
    CHECK(world.list.count == 40 && world.list.names[39] == world.sites[39].name);
    CHECK(w1_build_object_list(&world, W1_ALL_ITEMS, 0, 0, armies, 2, NULL) == 1);
    CHECK(world.list.count == 14 && world.list.names[39] == world.sites[39].name);
    CHECK(w1_build_object_list(&world, W1_CLEAR_OBJECT_LIST, 0, 0, armies, 2, NULL) == 1);
    CHECK(world.list.count == 0 && world.list.names[39] == NULL && world.list.ids[39] == 0);
    W1HeroItemMenu menu = W1_ITEMS_CLOSED;
    hero->x = 108;
    hero->y = 155;
    CHECK(!w1_open_hero_item_menu(&world, &menu, W1_ITEMS_PICK_UP, armies, 2, hero, NULL));
    CHECK(w1_open_hero_item_menu(&world, &menu, W1_ITEMS_PICK_UP, armies, 2, hero, hero));
    CHECK(!w1_choose_hero_item(&world, &menu, 3, armies, 2, hero));
    CHECK(w1_choose_hero_item(&world, &menu, 2, armies, 2, hero));
    CHECK(menu == W1_ITEMS_CLOSED && world.items[3].location == W1_ITEM_CARRIED);
    CHECK(world.items[3].carrier_slot == 1 && world.items[3].x == 108);
    CHECK(w1_open_hero_item_menu(&world, &menu, W1_ITEMS_INSPECT, armies, 2, hero, hero));
    CHECK(world.list.count == 1 && w1_choose_hero_item(&world, &menu, 0, armies, 2, hero));
    CHECK(world.items[3].location == W1_ITEM_CARRIED);
    hero->x = 6;
    hero->y = 28;
    CHECK(w1_open_hero_item_menu(&world, &menu, W1_ITEMS_DROP, armies, 2, hero, hero));
    CHECK(w1_choose_hero_item(&world, &menu, 0, armies, 2, hero));
    CHECK(world.items[3].location == W1_ITEM_ON_GROUND && world.items[3].carrier_slot == 0);
    CHECK(world.items[3].x == 6 && world.items[3].y == 28);
    return 0;
}
