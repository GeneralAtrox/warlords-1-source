#include "hero_report.h"
#include "board_overlays.h"
#include "stack_report.h"
#include "warlords1.h"
#include <string.h>

int w1_describe_report_hero(W1PlayerOrders *orders, W1HeroReport *report)
{
    W1Production *world = &orders->game->production;
    W1Inventory *inventory = &orders->game->inventory;
    int slot = report->slots[report->selected];
    const W1Army *hero = &world->armies[slot];
    w1_build_object_list(inventory, W1_CARRIED_ITEMS, 0, 0, world->armies, world->high_water, hero);
    report->item = report->strength_bonus = report->command_bonus = 0;
    for (int i = 0; i < inventory->list.count; ++i) {
        const W1ItemRecord *item = &inventory->items[inventory->list.ids[i]];
        if (item->effect == 1) report->strength_bonus += item->value;
        if (item->effect == 2) report->command_bonus += item->value;
    }
    int shortest = 10000;
    report->city = -1;
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        const W1ProductionCity *city = &world->cities[i];
        int distance = w1_lords_distance(hero->x, hero->y, city->x, city->y);
        if (distance < shortest) { shortest = distance; report->city = (int16_t)i; }
    }
    int count = 0;
    for (int i = 0; i < 8; ++i) report->companions[i] = -1;
    for (int i = world->high_water-1; i >= 0 && count < 8; --i) {
        const W1Army *army = &world->armies[i];
        if (i != slot && army->owner == world->player && army->x == hero->x && army->y == hero->y)
            report->companions[count++] = (int16_t)i;
    }
    sort_stack_rows(world->armies,report->companions,count);
    /* The original picks "In" or "Near" for the city line by the terrain class of the hero's tile. */
    if (!orders->rules || !world->tiles) return 0;
    return orders->rules->terrain[world->tiles[hero->y * W1_MAP_WIDTH + hero->x] & 0x7f] == 10;
}

int w1_pick_report_hero(W1PlayerOrders *orders, W1HeroReport *report, int16_t x, int16_t y)
{
    W1Production *world = &orders->game->production;
    int nearest = -1, shortest = 999;
    for (int i = W1_REPORT_HEROES-1; i >= 0; --i) {
        if (report->slots[i] < 0) continue;
        const W1Army *hero = &world->armies[report->slots[i]];
        int distance = w1_lords_distance(hero->x,hero->y,x,y);
        if (distance < shortest) { nearest = i; shortest = distance; }
    }
    if (nearest < 0 || (report->selected >= 0 && shortest >= 7)) return 0;
    const W1Army *target = &world->armies[report->slots[nearest]];
    int first = -1, passed_current = 0;
    for (int i = 0; i < W1_REPORT_HEROES; ++i) {
        if (report->slots[i] < 0) continue;
        const W1Army *hero = &world->armies[report->slots[i]];
        if (hero->x != target->x || hero->y != target->y) continue;
        if (i == report->selected) passed_current = 1;
        else {
            if (first < 0) first = i;
            if (passed_current) { first = i; break; }
        }
    }
    report->selected = (int16_t)(first < 0 ? nearest : first);
    w1_describe_report_hero(orders, report);
    return 1;
}

int w1_open_hero_report(W1PlayerOrders *orders, W1HeroReport *report)
{
    if (orders->edition != W1_RETAIL_210) return 0;
    report->selected = -1;
    if (!w1_list_report_heroes(&orders->game->production, report)) return 0;
    return w1_pick_report_hero(orders, report, orders->game->view.x, orders->game->view.y);
}

int w1_cycle_report_hero(W1PlayerOrders *orders, W1HeroReport *report, int forward)
{
    int i = report->selected;
    if (i < 0) return 0;
    do {
        i = (i + (forward ? 1 : W1_REPORT_HEROES-1)) % W1_REPORT_HEROES;
    } while (report->slots[i] < 0);
    report->selected = (int16_t)i;
    w1_describe_report_hero(orders, report);
    return 1;
}

int w1_hero_item_scroll_enabled(const W1Inventory *inventory, const W1HeroReport *report, int forward)
{
    return forward ? report->item + 1 < inventory->list.count : report->item != 0;
}

void w1_step_hero_item(W1HeroReport *report, int forward)
{
    report->item = (int16_t)(report->item + (forward ? 1 : -1));
}

int w1_scroll_hero_items(const W1Inventory *inventory, W1HeroReport *report, int forward)
{
    if (report->item < 0 || !w1_hero_item_scroll_enabled(inventory, report, forward)) return 0;
    w1_step_hero_item(report, forward);
    return 1;
}

void w1_walk_hero_report_markers(const W1HeroReport *report, const W1Army *units,
                                 void (*marker)(void *context, const W1Army *unit, int kind), void *context)
{
    for (int i = W1_REPORT_HEROES - 1; i >= 0; --i)
        if (report->slots[i] != -1) marker(context, &units[report->slots[i]], 3);
    marker(context, &units[report->slots[report->selected]], 0);
}

typedef struct {
    const W1Picture *sprites;
    W1Picture *frame;
    int left, top;
} W1HeroMapPaint;

static void paint_hero_marker(void *context, const W1Army *unit, int kind)
{
    const W1HeroMapPaint *paint = context;
    w1_draw_strategic_marker(paint->sprites, paint->frame, paint->left, paint->top, unit->x, unit->y, kind);
}

void w1_draw_hero_report_map(const W1HeroReport *report, const W1Army *units, const W1Picture *map,
                             const W1Picture *sprites, W1Picture *frame, int left, int top)
{
    W1HeroMapPaint paint = {sprites, frame, left, top};
    for (int plane = 0; plane < 4; ++plane) {
        for (int y = 0; y < map->height; ++y)
            memcpy(frame->planes[plane] + (size_t)(y+top)*frame->stride + left/8,
                   map->planes[plane] + (size_t)y*map->stride, map->width/8);
    }
    w1_walk_hero_report_markers(report, units, paint_hero_marker, &paint);
}
