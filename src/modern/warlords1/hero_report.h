#ifndef WARLORDS1_HERO_REPORT_H
#define WARLORDS1_HERO_REPORT_H
#include "hero_roster.h"
#include "player_orders.h"

int w1_open_hero_report(W1PlayerOrders *orders, W1HeroReport *report);
void w1_describe_report_hero(W1PlayerOrders *orders, W1HeroReport *report);
int w1_pick_report_hero(W1PlayerOrders *orders, W1HeroReport *report, int16_t x, int16_t y);
int w1_cycle_report_hero(W1PlayerOrders *orders, W1HeroReport *report, int forward);
int w1_scroll_hero_items(const W1Inventory *inventory, W1HeroReport *report, int forward);
#endif
