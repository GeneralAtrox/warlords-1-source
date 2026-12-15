#ifndef WARLORDS1_SITE_ORDERS_H
#define WARLORDS1_SITE_ORDERS_H
#include "battlefield.h"
#include "hero_ai.h"

typedef struct {
    const W1DemoHeroAI *ai_cities; /* Both editions share the city-selection context. */
    const int16_t *guardian_strengths;
    const W1Army *ally_templates;
    W1Army *hero;
    /* On a site's first ally, DOS passes an uninitialized caller stack word
     * to the target selector. An existing city index can affect its neighbor bonus. */
    int16_t initial_ally_city;
} W1SiteSearch;

int16_t w1_guardian_kills_hero(const W1BattleState *war, const W1SiteSearch *search,
                               const W1SiteRecord *site, uint32_t *rng);
W1Army *w1_place_site_ally(W1Production *world, const W1Army *templates,
                           int16_t type, int16_t x, int16_t y, uint32_t *rng);
int16_t w1_search_ai_site(const W1BattleState *war, const W1SiteSearch *search, uint32_t *rng);
/* The same search; a hero lost to the guardian calls show (the map redraw), as 1d88:1803 does when observed. */
int16_t w1_search_observed_ai_site(const W1BattleState *war, const W1SiteSearch *search, uint32_t *rng,
                                   W1ShowMove show, void *view);
/* Dispatches the selected army's original city, site or item order. Site orders
 * require search, including a null hero field if this group has no hero. */
int16_t w1_execute_ai_order(const W1BattleState *war, W1AIMovement *move, const W1PathMap *path,
                            const W1StrategyMap *strategy, W1Battlefield *battle,
                            const W1SiteSearch *search, uint32_t *rng);
/* The heavy callees of the order (3257:04c6) can be replaced, as the block-form check does to run the original's. */
typedef struct {
    void *context;
    int16_t (*nearest_city)(void *context, int16_t x, int16_t y);
    void (*attack)(void *context, int16_t x, int16_t y);
    void (*attack_neutral)(void *context, int16_t x, int16_t y);
    int16_t (*reconsider_assault)(void *context);
    void (*search_site)(void *context);
} W1AIOrderCallees;
int16_t w1_execute_ai_order_with(const W1BattleState *war, W1AIMovement *move, const W1PathMap *path,
                                 const W1StrategyMap *strategy, W1Battlefield *battle, const W1SiteSearch *search,
                                 uint32_t *rng, W1ShowMove show, void *view, const W1AIOrderCallees *callees);
int16_t w1_execute_observed_ai_order(const W1BattleState *war, W1AIMovement *move, const W1PathMap *path,
                                     const W1StrategyMap *strategy, W1Battlefield *battle,
                                     const W1SiteSearch *search, uint32_t *rng, W1ShowMove show, void *view);
#endif
