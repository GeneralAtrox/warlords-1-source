#ifndef WARLORDS1_HERO_RECRUITMENT_H
#define WARLORDS1_HERO_RECRUITMENT_H
#include "hero_ai.h"
#include "savegame.h"

/* Fixed-size records are extracted once from the owner's local DOS executable. */
typedef struct {
    char names[64][16], suffixes[11][6], demo_computer_name[18];
    int16_t movement_classes[16], entourage_counts[8];
    W1Army templates[6];
} W1HeroRules;

enum W1HeroDecision { W1_HERO_NONE, W1_HERO_HIRE, W1_HERO_NAME };
enum W1HeroInput { W1_CONFIRM_HERO_NAME = 0x1e, W1_ACCEPT_HIRE = 0x35, W1_DECLINE_HIRE = 0x36 };
typedef struct {
    int16_t price, existing_hero, city, x, y, supervisor;
    W1Army *recruit;
    enum W1HeroDecision decision;
    char name[24];
} W1HeroOffer;

/* Optional observer of the interface steps the retail routines take between their logic. The game leaves it
   NULL; the block-form checks (blocks/legacy_p3c_b7b.c) install one to place the retail dialogs and redraws in
   the original's order. `placed` runs when the recruit stands in its city (before settlement), `settling` as
   settlement begins, `entourage` with the companions rolled, `errand` instead of the computer hero's errand. */
typedef struct {
    void *context;
    void (*placed)(void *context, const W1HeroOffer *offer);
    void (*settling)(void *context);
    void (*entourage)(void *context, int16_t count);
    void (*errand)(void *context, W1Army *hero);
    /* Show the human offer, then enter naming after the opening hero is counted.
       For a computer the naming step also registers the recruit. */
    void (*present)(void *context, const W1HeroOffer *offer);
    void (*name_recruit)(void *context, int human, uint32_t *rng);
} W1HeroSeam;
extern const W1HeroSeam *w1_hero_seam;

int w1_read_hero_rules(FILE *file, W1HeroRules *rules);
void w1_suggest_hero_name(W1Edition edition, W1SavedGame *game, const W1HeroRules *rules,
                          char name[24], uint32_t *rng);
int16_t w1_refresh_side_movement(W1Edition edition, W1SavedGame *game);
/* A paid computer recruit joining an existing hero roster uses the supplied AI
 * context to issue the same follow-up order as the original. */
void w1_create_named_hero(W1Edition edition, W1SavedGame *game, const W1HeroRules *rules,
                          W1HeroOffer *offer, const char *name, const W1DemoHeroAI *ai, uint32_t *rng);
int16_t w1_offer_hero(W1Edition edition, W1SavedGame *game, const W1HeroRules *rules,
                      W1HeroOffer *offer, const W1DemoHeroAI *ai, uint32_t *rng);
int w1_handle_hero_input(W1Edition edition, W1SavedGame *game, const W1HeroRules *rules,
                         W1HeroOffer *offer, enum W1HeroInput input, const char *name, uint32_t *rng);
void w1_settle_hero_hire(W1Edition edition, W1SavedGame *game, const W1HeroRules *rules,
                         W1HeroOffer *offer, const W1DemoHeroAI *ai, uint32_t *rng);
/* Begins a new side at turn one, through the human decision or computer recruitment.
 * The computer's subsequent production and strategic orders are separate phases. */
int w1_begin_first_turn(W1Edition edition, W1SavedGame *game, const W1HeroRules *rules,
                        W1HeroOffer *offer, int16_t side, uint32_t *rng);
int w1_begin_side_turn(W1Edition edition, W1SavedGame *game, const W1HeroRules *rules,
                       W1HeroOffer *offer, int16_t side, const W1DemoHeroAI *ai, uint32_t *rng);
#endif
