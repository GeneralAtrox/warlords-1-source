#ifndef WARLORDS1_ARMY_DISPATCH_H
#define WARLORDS1_ARMY_DISPATCH_H
#include "computer_strategy.h"
#include "retail_hero_orders.h"
#include "site_orders.h"

struct W1ArmyMarch;

/* Optional stand-ins for two order callees, used by the compare wrapper: the city selector (w1_select_ai_city)
 * and one execution of the selected group's order (w1_execute_observed_ai_order, which gets the group's
 * avoid-stacks flag). With no stand-ins the live functions run. */
typedef struct {
    int (*select_city)(void *context, int16_t side, int16_t mode, int16_t fly, int16_t x, int16_t y,
                       int16_t *city);
    int (*execute)(void *context, struct W1ArmyMarch *march, int16_t avoid_stacks);
    void *context;
} W1MarchCallees;

typedef struct W1ArmyMarch {
    W1Selection selected;
    W1Army *hero;
    int16_t current_order, previous_order, count, special_group;
    /* The retail scheduler reads slot[8], which aliases a graphics pointer.
     * Its byte at +18 gates the first pass. last_city is a caller stack word
     * used when an idle army outside a city asks for its return destination. */
    int16_t second_pass, last_city;
    uint8_t first_pass_flags;
    const W1MarchCallees *callees;
} W1ArmyMarch;

int w1_select_next_march(W1Edition edition, W1SavedGame *game, const W1DemoHeroAI *ai,
                         W1ArmyMarch *march);
int w1_redirect_demo_march(W1SavedGame *game, const W1DemoHeroAI *ai, W1ArmyMarch *march);
int w1_redirect_retail_march(W1SavedGame *game, const W1DemoHeroAI *ai, W1ArmyMarch *march,
                             const uint8_t *data_segment);
int w1_retail_march_order_expired(const W1SavedGame *game, const W1DemoHeroAI *ai, int16_t order,
                                 const W1DemoOrderMemory *memory);

typedef struct {
    W1Battlefield battlefield;
    W1ArmyMarch march;
    int16_t initial_ally_city;
    int16_t last_followup_city;
    int16_t retail_city_priorities[W1_CITY_COUNT];
    int16_t observe_all;
    W1RetailHeroPhase retail_heroes;
    void (*present_move)(void *);
    void *display;
    W1PresentBattleMessage present_message;
    W1PresentCombat present_combat;
} W1MarchState;

typedef struct {
    int16_t guardian_strength[12];
    W1FirstTurnOrders opening;
    int16_t have_opening;
} W1MarchRules;
const char *w1_toggle_observe(int16_t *enabled);
int w1_read_march_rules(FILE *file, W1MarchRules *rules);

/* Runs the entire sweep of armies with standing orders. Returns -1 if an
 * out-of-table lookup in retail requires the caller's original DOS segment. */
int w1_run_ai_marches(W1Edition edition, W1SavedGame *game, const W1HeroRules *heroes, const int16_t *guardian_strength,
                        W1ComputerContext *context, const W1ComputerRules *rules,
                        const W1PlayerRules *player_rules, W1MarchState *state,
                        const W1DemoOrderMemory *memory, uint32_t *rng);

enum W1TurnPhase w1_march_computer_armies(W1TurnController *turn, W1ComputerContext *context,
                                          const W1ComputerRules *rules, const W1PlayerRules *player_rules,
                                          W1MarchState *state, const W1MarchRules *march_rules,
                                          const W1DemoOrderMemory *memory);
#endif
