#ifndef WARLORDS1_HERO_REPORT_H
#define WARLORDS1_HERO_REPORT_H
#include "hero_roster.h"
#include "picture.h"
#include "player_orders.h"

int w1_open_hero_report(W1PlayerOrders *orders, W1HeroReport *report);
void w1_describe_report_hero(W1PlayerOrders *orders, W1HeroReport *report);
int w1_pick_report_hero(W1PlayerOrders *orders, W1HeroReport *report, int16_t x, int16_t y);
int w1_cycle_report_hero(W1PlayerOrders *orders, W1HeroReport *report, int forward);
int w1_scroll_hero_items(const W1Inventory *inventory, W1HeroReport *report, int forward);
void w1_draw_hero_report_map(const W1HeroReport *report, const W1Army *units, const W1Picture *map,
                             const W1Picture *sprites, W1Picture *frame, int left, int top);
#endif
