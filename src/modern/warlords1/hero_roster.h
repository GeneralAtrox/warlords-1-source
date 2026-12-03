#ifndef WARLORDS1_HERO_ROSTER_H
#define WARLORDS1_HERO_ROSTER_H
#include "production.h"

enum { W1_REPORT_HEROES = 12 };
typedef struct {
    int16_t slots[W1_REPORT_HEROES], count, selected, item;
    int16_t city, companions[8], strength_bonus, command_bonus;
} W1HeroReport;

int w1_list_report_heroes(const W1Production *world, W1HeroReport *report);
#endif
