#include "hero_roster.h"
#include "warlords1.h"

int w1_list_report_heroes(const W1Production *world, W1HeroReport *report)
{
    int16_t candidates[W1_REPORT_HEROES];
    int best = -1, northwest = 10000, n = 0;
    for (int i = 0; i < W1_REPORT_HEROES; ++i)
        candidates[i] = report->slots[i] = -1;
    for (int slot = world->high_water - 1; slot >= 0 && n < W1_REPORT_HEROES; --slot) {
        const W1Army *army = &world->armies[slot];
        if (army->owner != world->player || army->type != 15) continue;
        int score = army->x + 2 * army->y;
        if (score < northwest) { northwest = score; best = n; }
        candidates[n++] = (int16_t)slot;
    }
    report->count = (int16_t)n;
    int listed = 0;
    while (best >= 0) {
        int slot = candidates[best];
        const W1Army *origin = &world->armies[slot];
        report->slots[listed++] = (int16_t)slot;
        candidates[best] = -1;
        best = -1;
        int shortest = 10000;
        for (int i = n - 1; i >= 0; --i) {
            if (candidates[i] < 0) continue;
            const W1Army *army = &world->armies[candidates[i]];
            int distance = w1_lords_distance(origin->x, origin->y, army->x, army->y);
            if (distance < shortest) { shortest = distance; best = i; }
        }
    }
    return listed;
}
