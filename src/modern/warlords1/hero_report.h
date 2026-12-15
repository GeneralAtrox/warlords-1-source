#ifndef WARLORDS1_HERO_REPORT_H
#define WARLORDS1_HERO_REPORT_H
#include "hero_roster.h"
#include "picture.h"
#include "player_orders.h"

int w1_open_hero_report(W1PlayerOrders *orders, W1HeroReport *report);
/* Returns 1 when the hero stands on a city tile (terrain class 10), else 0. */
int w1_describe_report_hero(W1PlayerOrders *orders, W1HeroReport *report);
int w1_pick_report_hero(W1PlayerOrders *orders, W1HeroReport *report, int16_t x, int16_t y);
int w1_cycle_report_hero(W1PlayerOrders *orders, W1HeroReport *report, int forward);
/* Whether the Up (forward 0) or Down (1) item button is enabled; the step itself is unchecked, as in DOS. */
int w1_hero_item_scroll_enabled(const W1Inventory *inventory, const W1HeroReport *report, int forward);
void w1_step_hero_item(W1HeroReport *report, int forward);
int w1_scroll_hero_items(const W1Inventory *inventory, W1HeroReport *report, int forward);
/* Every listed hero (kind 3), last slot first, then the selected one (kind 0), as 200c:1e64 draws them. */
void w1_walk_hero_report_markers(const W1HeroReport *report, const W1Army *units,
                                 void (*marker)(void *context, const W1Army *unit, int kind), void *context);
void w1_draw_hero_report_map(const W1HeroReport *report, const W1Army *units, const W1Picture *map,
                             const W1Picture *sprites, W1Picture *frame, int left, int top);
#endif
