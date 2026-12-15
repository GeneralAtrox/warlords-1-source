#ifndef WARLORDS1_TURNS_H
#define WARLORDS1_TURNS_H
#include "hero_recruitment.h"
#include "endgame.h"
#include "production_dialog.h"

enum W1TurnPhase {
    W1_TURN_HUMAN, W1_TURN_HERO, W1_TURN_SURRENDER, W1_TURN_COMPUTER, W1_TURN_FINISHED,
    W1_TURN_COMPUTER_STRATEGY, W1_TURN_PRODUCTION, W1_TURN_COMPUTER_HERO_ORDERS,
    W1_TURN_COMPUTER_ARMIES, W1_TURN_COMPUTER_CITIES, W1_TURN_COMPUTER_CITY_ORDERS,
    W1_TURN_COMPUTER_OFFENSIVES, W1_TURN_COMPUTER_SPECIAL_ORDERS, W1_TURN_COMPUTER_SECOND_MARCH,
    W1_TURN_OBSERVER_CONFIRM, W1_TURN_VECTOR_ARRIVAL
};

typedef struct {
    W1Edition edition;
    W1SavedGame *game;
    const W1HeroRules *heroes;
    uint32_t *rng;
    W1HeroOffer offer;
    enum W1TurnPhase phase;
    W1HumanProduction *production;
    W1WarEnding ending;
    W1DeliveryPass deliveries;
} W1TurnController;

/* Attach to an existing human's gameplay checkpoint. */
void w1_open_turns(W1TurnController *turns, W1Edition edition, W1SavedGame *game,
                   const W1HeroRules *heroes, uint32_t *rng);
/* Check saved indexes before a computer phase mutates the board or consumes RNG. */
int w1_city_ai_indices_valid(W1Edition edition, const W1SavedGame *game);
enum W1TurnPhase w1_end_human_turn(W1TurnController *turns);
/* 1b90:0434: offer a lone human far ahead in cities the enemy's surrender (once per game); 1 when offered. */
int w1_offer_surrender(W1TurnController *turns);
/* A new game opens round one like any other: the computer sides in order, then the humans. */
enum W1TurnPhase w1_start_first_round(W1TurnController *turns);
enum W1TurnPhase w1_turn_hero_input(W1TurnController *turns, enum W1HeroInput input, const char *name);
enum W1TurnPhase w1_answer_surrender(W1TurnController *turns, int accept);
enum W1TurnPhase w1_answer_vector_arrival(W1TurnController *turns, int show_remaining);
enum W1TurnPhase w1_turn_production_input(W1TurnController *turns, enum W1ProductionChoice choice);
/* Run side finances, movement, recruitment and production. A computer that
 * already owns a hero requires its live strategy context for possible new recruits. */
enum W1TurnPhase w1_begin_computer_strategy(W1TurnController *turns, const W1DemoHeroAI *ai);
/* The original runs complete computer strategies before starting the human pass.
 * Resume after the pending computer side's actual strategy has completed. */
enum W1TurnPhase w1_finish_computer_turn(W1TurnController *turns);
/* The first Escape interrupts after the current computer's complete strategy.
 * A second Escape changes all controls before the original scan resumes. */
enum W1TurnPhase w1_answer_observer(W1TurnController *turns, int stop);
#endif
