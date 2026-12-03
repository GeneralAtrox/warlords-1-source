#include "hero_report.h"
#include "stack_report.h"
#include "warlords1.h"
#include <string.h>

void w1_describe_report_hero(W1PlayerOrders *orders, W1HeroReport *report)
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

int w1_scroll_hero_items(const W1Inventory *inventory, W1HeroReport *report, int forward)
{
    int next = report->item + (forward ? 1 : -1);
    if (next < 0 || next >= inventory->list.count) return 0;
    report->item = (int16_t)next;
    return 1;
}

void w1_draw_hero_report_map(const W1HeroReport *report, const W1Army *units, const W1Picture *map,
                             const W1Picture *sprites, W1Picture *frame, int left, int top)
{
    for (int plane = 0; plane < 4; ++plane) {
        for (int y = 0; y < map->height; ++y)
            memcpy(frame->planes[plane] + (size_t)(y+top)*frame->stride + left/8,
                   map->planes[plane] + (size_t)y*map->stride, map->width/8);
    }
    for (int row = report->count - 1; row >= -1; --row) {
        int selected = row < 0;
        const W1Army *unit = &units[report->slots[selected ? report->selected : row]];
        int x = 2 + 2*unit->x, y = 2 + unit->y;
        if (x < 0 || x+6 > map->width || y < 0 || y+3 > map->height) continue;
        for (int dy = 0; dy < 3; ++dy) {
            for (int dx = 0; dx < 6; ++dx) {
                int sx = 392+dx, sy = (selected ? 112 : 121)+dy;
                int tx = left+x+dx, ty = top+y+dy;
                for (int plane = 0; plane < 4; ++plane) {
                    uint8_t *pixel = frame->planes[plane] + (size_t)ty*frame->stride + tx/8;
                    uint8_t mask = 128u >> (tx & 7);
                    uint8_t source = sprites->planes[plane][(size_t)sy*sprites->stride+sx/8];
                    if (source & (128u >> (sx & 7))) *pixel |= mask;
                    else *pixel &= ~mask;
                }
            }
        }
    }
}
