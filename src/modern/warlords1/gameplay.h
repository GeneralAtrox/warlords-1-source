#ifndef WARLORDS1_GAMEPLAY_H
#define WARLORDS1_GAMEPLAY_H

#include <stdint.h>

typedef enum { W1_RETAIL_210, W1_DEMO_102 } W1Edition;

int16_t w1_dice(uint32_t *rng, int16_t number, int16_t sides, int16_t bonus);

typedef struct {
    int16_t x, y;
    uint8_t owner;
} W1City;

int16_t w1_nearest_ai_target_city(W1Edition edition, const W1City cities[80],
                                  uint8_t current_player, int16_t x, int16_t y);

typedef struct {
    int16_t human[8];
    int16_t preferred_enemy[2][8];
    int16_t hostility[8][8];
    int16_t war_target[8];
} W1Diplomacy;

int16_t w1_initialize_ai_hostility(W1Edition edition, W1Diplomacy *relations, uint32_t *rng);

typedef struct {
    int16_t strength, battle_hp;
    int8_t army_hp;
    uint8_t alive;
} W1Combatant;

/* Battle preparation supplies the participants in fight order, up to
 * eight attackers and thirty-two defenders; casualty_order needs their
 * combined capacity. A casualty of 1 is an attacker, 0 a defender. */
typedef struct {
    int16_t empty_battle, casualty_count;
    uint8_t casualty_order[40];
} W1BattleReport;

int16_t w1_resolve_battle(W1Edition edition, uint32_t *rng, int intense,
                          W1Combatant *attackers, int16_t attacker_count,
                          W1Combatant *defenders, int16_t defender_count, W1BattleReport *report);

#endif
