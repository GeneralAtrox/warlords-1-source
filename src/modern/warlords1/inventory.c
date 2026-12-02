#include "inventory.h"
#include <stddef.h>

int16_t w1_build_object_list(W1Inventory *world, int16_t query, int16_t x, int16_t y,
                             const W1Army *armies, int16_t high_water, const W1Army *carrier)
{
    W1ObjectList *list = &world->list;
    list->count = 0;
    if (query == W1_CLEAR_OBJECT_LIST) {
        for (int i = 0; i < W1_OBJECT_LIST_CAPACITY; ++i) {
            list->ids[i] = 0;
            list->names[i] = NULL;
        }
        return 1;
    }
    if (query == W1_ALL_SITES) {
        for (int i = 0; i < W1_RUIN_COUNT; ++i) {
            list->ids[i] = (int16_t)i;
            list->names[i] = world->sites[i].name;
        }
        list->count = W1_RUIN_COUNT;
        return 1;
    }
    if (query != W1_CARRIED_ITEMS && query != W1_GROUND_ITEMS && query != W1_ALL_ITEMS)
        return 1;

    int16_t slot = -1;
    if (query == W1_CARRIED_ITEMS) {
        for (int i = high_water - 1; i >= 0; --i) {
            if (&armies[i] == carrier) {
                slot = (int16_t)i;
                break;
            }
        }
    }
    for (int i = 0; i < W1_MAGIC_ITEMS; ++i) {
        const W1ItemRecord *item = &world->items[i];
        if (query == W1_CARRIED_ITEMS && (item->location != W1_ITEM_CARRIED || item->carrier_slot != slot))
            continue;
        if (query == W1_GROUND_ITEMS && (item->location != W1_ITEM_ON_GROUND || item->x != x || item->y != y))
            continue;
        list->ids[list->count] = (int16_t)i;
        list->names[list->count++] = item->name;
    }
    return 1;
}

int16_t w1_drop_fallen_hero_items(W1Inventory *world, const W1Army *armies, int16_t high_water,
                                  const W1Army *hero, int16_t x, int16_t y)
{
    world->hero_active[hero->serial] = 0;
    world->hero_count = world->hero_count == INT16_MIN ? INT16_MAX : (int16_t)(world->hero_count - 1);
    w1_build_object_list(world, W1_CARRIED_ITEMS, 0, 0, armies, high_water, hero);
    for (int i = 0; i < world->list.count; ++i) {
        W1ItemRecord *item = &world->items[world->list.ids[i]];
        item->location = W1_ITEM_ON_GROUND;
        item->carrier_slot = 0;
        item->x = x;
        item->y = y;
    }
    return 1;
}

int16_t w1_hero_strength_item_bonus(W1Inventory *world, const W1Army *armies,
                                    int16_t high_water, const W1Army *hero)
{
    int16_t bonus = 0;
    w1_build_object_list(world, W1_CARRIED_ITEMS, 0, 0, armies, high_water, hero);
    for (int i = 0; i < world->list.count; ++i) {
        const W1ItemRecord *item = &world->items[world->list.ids[i]];
        if (item->effect == 1)
            bonus += item->value;
    }
    return bonus;
}

void w1_pick_up_tile_items(W1Inventory *inventory, const W1Army *armies, int16_t army_count,
                           int16_t x, int16_t y)
{
    /* The descending DOS scan assigns each item on every match. Its final
     * owner is always the lowest-slot hero on the tile, regardless of side. */
    int carrier;
    for (carrier = 0; carrier < army_count; ++carrier) {
        const W1Army *unit = &armies[carrier];
        if (unit->type == 15 && unit->x == x && unit->y == y) break;
    }
    if (carrier == army_count) return;
    for (int i = 0; i < W1_MAGIC_ITEMS; ++i) {
        W1ItemRecord *item = &inventory->items[i];
        if (item->location == W1_ITEM_ON_GROUND && item->x == x && item->y == y) {
            item->location = W1_ITEM_CARRIED;
            item->carrier_slot = (int16_t)carrier;
        }
    }
}

int w1_open_hero_item_menu(W1Inventory *inventory, W1HeroItemMenu *mode, W1HeroItemMenu request,
                           const W1Army *pool, int16_t count, const W1Army *leader, const W1Army *hero)
{
    if (!leader || !hero) return 0;
    if (request == W1_ITEMS_PICK_UP)
        w1_build_object_list(inventory, W1_GROUND_ITEMS, hero->x, hero->y, pool, count, NULL);
    else if (request == W1_ITEMS_DROP || request == W1_ITEMS_INSPECT)
        w1_build_object_list(inventory, W1_CARRIED_ITEMS, 0, 0, pool, count, hero);
    else return 0;
    *mode = request;
    return 1;
}

void w1_pick_up_listed_item(W1ItemRecord *item, const W1Army *pool, int16_t count, const W1Army *hero)
{
    item->location = W1_ITEM_CARRIED;
    /* The original keeps the old carrier word if no army record matches. */
    for (int i = count - 1; i >= 0; --i) {
        if (hero == &pool[i]) {
            item->carrier_slot = (int16_t)i;
            break;
        }
    }
}

void w1_drop_listed_item(W1ItemRecord *item, const W1Army *hero)
{
    item->location = W1_ITEM_ON_GROUND;
    item->carrier_slot = 0;
    item->x = hero->x;
    item->y = hero->y;
}

int w1_choose_hero_item(W1Inventory *inventory, W1HeroItemMenu *mode, int row,
                        const W1Army *pool, int16_t count, const W1Army *hero)
{
    if (!hero || row < 0 || row >= inventory->list.count || row >= W1_MAGIC_ITEMS) return 0;
    int id = inventory->list.ids[row];
    if ((unsigned)id >= W1_MAGIC_ITEMS) return 0;
    if (*mode == W1_ITEMS_PICK_UP)
        w1_pick_up_listed_item(&inventory->items[id], pool, count, hero);
    else if (*mode == W1_ITEMS_DROP)
        w1_drop_listed_item(&inventory->items[id], hero);
    else if (*mode != W1_ITEMS_INSPECT) return 0;
    *mode = W1_ITEMS_CLOSED;
    return 1;
}
