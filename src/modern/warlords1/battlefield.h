#ifndef WARLORDS1_BATTLEFIELD_H
#define WARLORDS1_BATTLEFIELD_H
#include "savegame.h"
#include "pathfinding.h"
#include "strategy.h"

typedef struct {
    const int16_t *terrain_classes, *movement_classes;
    const int16_t *hero_bonus, *defense_bonus;
    const int16_t (*unit_terrain)[12], (*side_terrain)[12];
    const int16_t (*city_links)[W1_CITY_LINKS];
} W1BattleRules;

typedef struct {
    W1Army *attackers[8], *defenders[32];
    W1Combatant attack[8], defend[32];
    int16_t attack_count, defend_count, attacking_side, defending_side;
    int16_t city, tile_count, tile_x[4], tile_y[4];
    uint16_t tile_word[4];
    W1BattleReport casualties;
} W1Battlefield;

enum W1BattleMessage { W1_DEFENDER_ATTACKED, W1_DEFENDER_WON, W1_DEFENDER_LOST, W1_HERO_WON };
typedef void (*W1PresentBattleMessage)(void *context, enum W1BattleMessage message, int name_index);
typedef void (*W1PresentCombat)(void *context, const W1Battlefield *battle, int won);

typedef struct {
    W1Edition edition;
    W1SavedGame *game;
    W1Selection *selection;
    const W1BattleRules *rules;
    int16_t *retail_city_priorities; /* 80 scratch words for the highest AI difficulty. */
    W1PresentBattleMessage present_message;
    void *display;
    const W1Army *attacking_hero;
    W1PresentCombat present_combat;
    W1PresentCombat present_ai_combat; /* 2289:119E's window when the battle is shown */
    W1PresentCombat present_assault;   /* a neutral assault's outcome, once the city or the stack is settled */
    void (*present_loot)(void *context, int gold); /* 2289:09C0's pillage notice to a human conqueror */
} W1BattleState;

int16_t w1_prepare_battle(const W1BattleState *war, int16_t x, int16_t y, W1Battlefield *battle);
int16_t w1_relocate_captured_capital(W1SavedGame *game, int16_t side);
void w1_update_conquest_priorities(const W1BattleState *war, int16_t city);
int16_t w1_apply_battle_result(const W1BattleState *war, W1Battlefield *battle, int won, int16_t x, int16_t y);
int16_t w1_attack_observed_ai_target(const W1BattleState *war, W1Battlefield *b, uint32_t *rng, int16_t x, int16_t y, int observe);
int16_t w1_attack_ai_target(const W1BattleState *war, W1Battlefield *battle, uint32_t *rng, int16_t x, int16_t y);
int w1_fight_prepared_battle(const W1BattleState *war, W1Battlefield *battle, uint32_t *rng);
/* After the attacking armies enter a neutral city, return 1 for capture, 0 for defeat,
 * or -1 when the city/selection is invalid. Refresh occupancy after either outcome. */
int w1_resolve_neutral_assault(const W1BattleState *war, W1Battlefield *battle, uint32_t *rng,
                              int16_t x, int16_t y);
int16_t w1_attack_neutral_city(const W1BattleState *war, W1Battlefield *battle, uint32_t *rng,
                               int16_t x, int16_t y);
int16_t w1_reconsider_city_assault(const W1BattleState *war, const W1StrategyMap *strategy);
int16_t w1_approach_city_corner(int16_t x, int16_t y, int16_t *target_x, int16_t *target_y);
/* Handles a city order (0..79), including an enemy stack encountered along the way. */
int16_t w1_execute_ai_city_order(const W1BattleState *war, W1AIMovement *move, const W1PathMap *path,
                                 const W1StrategyMap *strategy, W1Battlefield *battle, uint32_t *rng);
#endif
