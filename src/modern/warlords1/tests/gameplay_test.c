#include "gameplay.h"
#include <stdio.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "Check failed on line %d\n", __LINE__); return 1; } } while (0)

int main(void)
{
    uint32_t rng = 1;
    CHECK(w1_dice(&rng, 0, 6, -2) == -2 && rng == 1);
    CHECK(w1_dice(&rng, 3, 0, 17) == 17 && rng == 1);
    static W1City cities[80];
    for (int i = 0; i < 80; ++i) cities[i].owner = 15;
    cities[1].owner = 1;
    cities[1].x = 30;
    cities[1].y = 30;
    cities[70] = cities[1];
    cities[70].owner = 2;
    CHECK(w1_nearest_ai_target_city(W1_RETAIL_210, cities, 2, 30, 30) == 70);
    CHECK(w1_nearest_ai_target_city(W1_DEMO_102, cities, 2, 30, 30) == 1);
    CHECK(w1_nearest_ai_target_city(W1_RETAIL_210, cities, 2, 1, 1) == -1);

    static W1Diplomacy relations;
    for (int i = 0; i < 8; ++i) {
        relations.human[i] = 1;
        relations.hostility[i][i] = 37;
        relations.preferred_enemy[1][i] = relations.preferred_enemy[0][i] = (i + 1) % 8;
    }
    CHECK(w1_initialize_ai_hostility(W1_RETAIL_210, &relations, &rng) == 1 && rng == 1);
    CHECK(relations.war_target[2] == -1 && relations.hostility[2][2] == 37);
    relations.human[2] = 0;
    w1_initialize_ai_hostility(W1_DEMO_102, &relations, &rng);
    CHECK(relations.hostility[2][2] == -1000 && relations.hostility[2][3] >= 2);

    W1Combatant a = {13, 1, 1, 1}, d = {0, 1, 1, 1};
    W1BattleReport report;
    CHECK(w1_resolve_battle(W1_RETAIL_210, &rng, 1, &a, 0, &d, 1, &report) == 1);
    CHECK(report.empty_battle == 1 && report.casualty_count == 0);
    CHECK(w1_resolve_battle(W1_RETAIL_210, &rng, 1, &a, 1, &d, 1, &report) == 1);
    CHECK(report.empty_battle == 0 && report.casualty_count == 1 && report.casualty_order[0] == 0);
    CHECK(d.battle_hp == -1 && d.army_hp == -1 && d.alive == 0 && a.army_hp == 1);
    rng = UINT32_C(0xb6b1f641);
    CHECK(w1_dice(&rng, 1, -151, 0) == -3);
    rng = 30091;
    CHECK(w1_dice(&rng, 1, 10, 0) == 11);
    return 0;
}
