#ifndef WARLORDS1_COMPUTER_STRATEGY_H
#define WARLORDS1_COMPUTER_STRATEGY_H
#include "turns.h"
#include "player_orders.h"

typedef struct {
    int16_t movement[2][16], reserve_gold[4], peace_hostility[9], restricted[7], outside_order;
    uint8_t preferences[8], ranks[2][8][6];
} W1ComputerRules;

/* These preferences and active movement classes are transient DOS data. Keep
 * this object alive across computer turns. They are initially read from the
 * original local scenario, just as they are initialized on program startup. */
typedef struct {
    W1RuinPreferences preferences[8];
    int16_t movement[16], bonuses[21];
    W1City cities[W1_CITY_COUNT];
    int8_t defense[W1_CITY_COUNT];
    int16_t orders[W1_CITY_COUNT];
    W1Ruin ruins[W1_RUIN_COUNT];
    W1MagicItem items[W1_MAGIC_ITEMS];
    int16_t first_march_city; /* Retail 27ED:0A3E's incoming [BP-26h]. */
    W1StrategyMap map;
    W1ExplorationTargets targets;
    W1DemoHeroAI ai;
} W1ComputerContext;

int w1_read_computer_rules(FILE *file, W1ComputerRules *rules);
void w1_open_computer_context(W1ComputerContext *context, const W1ComputerRules *rules,
                              const W1PlayerRules *player_rules);
void w1_refresh_computer_context(W1ComputerContext *context, const W1ComputerRules *rules,
                                 const W1PlayerRules *player_rules, W1SavedGame *game);
/* Returns 1 for a truce, 0 for no truce, and -1 when the demo requires the
 * caller's original DGROUP view for an order outside its city table.
 * The latter preserves all gameplay and RNG state for a retry. */
int w1_consider_ai_truce(W1Edition edition, W1SavedGame *game, const W1ComputerRules *rules,
                        const uint8_t *demo_data_segment, uint32_t *rng);
int w1_prepare_ai_strategy(W1Edition edition, W1SavedGame *game, W1ComputerContext *context,
                           const W1ComputerRules *rules, const uint8_t *demo_data_segment,
                           uint32_t *rng);
enum W1TurnPhase w1_start_computer_orders(W1TurnController *turn, W1ComputerContext *context,
                                         const W1ComputerRules *rules, const W1PlayerRules *player_rules,
                                         const W1DemoOrderMemory *memory);
#endif
