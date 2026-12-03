#include "city_reinforcements.h"
#include "demo_offensive_orders.h"
#include <string.h>

static int capable_roster(const W1ProductionCity *city, const int16_t *movement, int required)
{
    for (int i = 9; i >= 0; --i)
        if (city->available[i] && movement[i] != 3 && city->strength[i] >= 4 &&
            (required < 0 || movement[i] == required)) return 1;
    return 0;
}

void w1_assess_reinforcement_cities(W1SavedGame *game, W1ComputerContext *ai, int16_t source,
                                    int assault, W1Reinforcements *supply)
{
    W1Production *w = &game->production;
    int side = w->player;
    memset(supply->incoming, 0, sizeof supply->incoming);
    memset(supply->roles, 0, sizeof supply->roles);
    memset(supply->strength, 0, sizeof supply->strength);
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        const W1ProductionCity *c = &w->cities[i];
        if (c->owner != side) continue;
        if (c->vector_enabled) {
            for (int j = W1_CITY_COUNT - 1; j >= 0; --j) {
                const W1ProductionCity *dest = &w->cities[j];
                if (j != i && dest->owner == side && dest->x == c->vector_x && dest->y == c->vector_y) {
                    ++supply->incoming[j];
                    break;
                }
            }
        }
        if (!assault && i == source) {
            supply->roles[i] = 1;
            supply->strength[i] = c->preferred_units[2];
        } else if (c->ai_target_city >= 0 &&
                   capable_roster(&w->cities[source], ai->movement, ai->movement[c->preferred_units[1]])) {
            int16_t count = 0, neighbors[W1_CITY_LINKS], n;
            supply->roles[i] = 3;
            supply->strength[i] = w1_city_region_strength(&ai->map,c->ai_target_city,&count,1);
            int rival = game->diplomacy.war_target[side];
            if (rival < 0) continue;
            w1_list_city_neighbors(ai->ai.city_links[i],neighbors,&n);
            for (int j = n - 1; j >= 0; --j)
                if (w->cities[neighbors[j]].owner == rival)
                    supply->strength[i] = supply->strength[i] < 10 ? 0 : supply->strength[i] - 10;
        } else if (c->preferred_units[2] < 2) {
            supply->roles[i] = 2;
            supply->strength[i] = c->preferred_units[2];
        }
    }
}

static void queue_unit(W1SavedGame *g, W1Edition edition, int16_t city, int16_t preference,
                       int16_t unit, int16_t dest, int demo_enhanced)
{
    int side = g->production.player;
    w1_set_ai_production_order(edition, &g->production, city, preference, unit, dest != -1, dest,
                               g->turn, edition == W1_DEMO_102 ? demo_enhanced : g->enhance[side],
                               &g->player_records[side].gold);
}

void w1_queue_quick_defender(W1SavedGame *g, const W1ComputerContext *ai, int16_t city)
{
    const W1ProductionCity *c = &g->production.cities[city];
    int unit = -1;
    uint8_t quickest = 100, strongest = 0;
    for (int i = 9; i >= 0; --i) {
        if (!c->available[i] || ai->movement[i] == 3 || (c->preferred_units[0] && ai->movement[i] != 5))
            continue;
        uint8_t days = (uint8_t)c->build_time[i], strength = (uint8_t)c->strength[i];
        if (days < quickest || (days == quickest && strongest < strength)) {
            unit = i; quickest = days; strongest = strength;
        }
    }
    if (unit >= 0) queue_unit(g,W1_RETAIL_210,city,0,(int16_t)unit,-1,0);
}

static void queue_strong_unit(W1SavedGame *g, const W1ComputerContext *ai, int16_t city, int16_t dest,
                              int matching_class, uint32_t *rng)
{
    const W1ProductionCity *c = &g->production.cities[city];
    uint8_t best = 100, strongest = 0, cheapest = 0;
    int16_t unit = -1;
    for (int i = 9; i >= 0; --i) {
        if (!c->available[i] || c->strength[i] <= 3) continue;
        if (matching_class ? ai->movement[i] != ai->movement[c->preferred_units[1]] : ai->movement[i] == 3)
            continue;
        uint16_t score = (uint16_t)(10 - c->strength[i] + c->build_time[i]);
        if (ai->movement[i] == 5) score -= w1_dice(rng,1,2,-1) + 1;
        uint8_t strength = (uint8_t)c->strength[i], cost = (uint8_t)c->cost[i];
        if (score < best || (score == best && (strongest < strength || (strongest == strength && cost < cheapest)))) {
            unit = (int16_t)i; best = (uint8_t)score; strongest = strength; cheapest = cost;
        }
    }
    if (unit >= 0) queue_unit(g,W1_RETAIL_210,city,0,unit,dest,0);
}

static void supply_assault(W1SavedGame *g, W1ComputerContext *ai, W1CityPlanning *plan,
                          W1Reinforcements *supply, int16_t source, int16_t dest, uint32_t *rng)
{
    W1Production *w = &g->production;
    W1ProductionCity *c = &w->cities[source];
    if (dest == -1) {
        w1_assess_reinforcement_cities(g,ai,source,1,supply);
        int16_t best = supply->strength[source];
        if (supply->incoming[source] < 2) {
            for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
                if (i == source || supply->roles[i] != 3 || supply->incoming[i] >= 4 ||
                    ai->movement[w->cities[i].preferred_units[1]] != ai->movement[c->preferred_units[1]] ||
                    supply->strength[i] >= best) continue;
                best = supply->strength[i];
                dest = (int16_t)i;
            }
            if (dest != -1) {
                ai->orders[source] = c->ai_target_city = -1;
                plan->orders[source] = 4;
            }
        }
    }
    queue_strong_unit(g,ai,source,dest,1,rng);
}

static void select_reinforcement_city(W1SavedGame *g, W1ComputerContext *ai, const W1CityStrategyRules *rules,
                                      W1CityPlanning *plan, W1Reinforcements *supply, int16_t source, uint32_t *rng)
{
    W1Production *w = &g->production;
    W1ProductionCity *origin = &w->cities[source];
    if (!capable_roster(origin,ai->movement,-1)) return;
    origin->vector_enabled = 0;
    w1_assess_reinforcement_cities(g,ai,source,0,supply);
    int16_t best = 1000, high = 0, tier = 10, target = -1;
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        if (!supply->roles[i]) continue;
        if (supply->roles[i] < 3) {
            if (supply->strength[i] < 2 && !supply->incoming[i]) {
                tier = 1;
                target = (int16_t)i;
            } else if (tier > 2 && supply->incoming[i] < 4) {
                int16_t quota, reserve;
                w1_plan_city_defense(W1_RETAIL_210,g,w->player,(int16_t)i,ai->ai.city_links[i],rules,rng,&quota,&reserve);
                ai->cities[i].owner = (uint8_t)w->cities[i].owner;
                ai->defense[i] = w->cities[i].defense;
                int score = reserve - supply->strength[i];
                if (score < 0) score = 0;
                score += w1_dice(rng,1,2,0);
                if (supply->strength[i] < reserve && high < score) {
                    tier = 3; target = (int16_t)i; high = (int16_t)score;
                }
            }
        } else if (supply->roles[i] == 3 && tier != 1 && supply->incoming[i] < 4 && supply->strength[i] < best) {
            tier = 2; best = supply->strength[i]; target = (int16_t)i;
        }
    }
    if (target == -1) return;
    if (target == source) {
        plan->orders[source] = 2;
        queue_strong_unit(g,ai,source,-1,0,rng);
    } else {
        plan->orders[source] = 4;
        if (tier == 2) {
            origin->preferred_units[1] = w->cities[target].preferred_units[1];
            supply_assault(g,ai,plan,supply,source,target,rng);
        } else {
            queue_strong_unit(g,ai,source,target,0,rng);
        }
    }
}

void w1_order_city_reinforcements(W1Edition edition, W1SavedGame *g, W1ComputerContext *ai,
                                 const W1CityStrategyRules *rules, W1CityPlanning *plan,
                                 W1Reinforcements *supply, uint32_t *rng)
{
    W1Production *w = &g->production;
    int side = w->player;
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        const W1ProductionCity *c = &w->cities[i];
        int16_t type, remaining, vector, destination;
        if (c->owner != side || w1_get_city_production(w,(int16_t)i,&type,&remaining,&vector,&destination)) continue;
        int action = plan->orders[i];
        if (edition == W1_DEMO_102) {
            if (action == 0 || action == 1 || action == 4) {
                int preference = action == 0 ? 2 : action == 1 ? 0 : 1;
                queue_unit(g,edition,(int16_t)i,(int16_t)preference,-1,-1,supply->demo_enhanced);
            } else if (action == 3 && g->player_records[side].gold >= 50) {
                for (int j = W1_CITY_COUNT - 1; j >= 0; --j)
                    if (w->cities[j].x == c->vector_x && w->cities[j].y == c->vector_y) {
                        queue_unit(g,edition,(int16_t)i,1,c->unit_type,(int16_t)j,supply->demo_enhanced);
                        break;
                    }
            }
        } else {
            if (action == 0 || action == 1) w1_queue_quick_defender(g,ai,(int16_t)i);
            else if (action == 2) queue_strong_unit(g,ai,(int16_t)i,-1,0,rng);
            else if ((action == 3 || action == 4) && g->player_records[side].gold >= 50)
                select_reinforcement_city(g,ai,rules,plan,supply,(int16_t)i,rng);
            else if (action == 5) supply_assault(g,ai,plan,supply,(int16_t)i,-1,rng);
        }
    }
}

void w1_fill_unguarded_city_production(W1Edition edition, W1SavedGame *g,
                                       const W1ComputerContext *ai, W1Reinforcements *supply)
{
    W1Production *w = &g->production;
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        const W1ProductionCity *c = &w->cities[i];
        if (c->owner != w->player) continue;
        const uint16_t *tile = &w->tiles[c->y * W1_MAP_WIDTH + c->x];
        int empty = !((tile[0] | tile[1] | tile[W1_MAP_WIDTH] | tile[W1_MAP_WIDTH + 1]) & 0x800);
        int16_t type, remaining, vector, destination;
        int16_t quick = edition == W1_DEMO_102 ? c->preferred_units[2] : supply->last_quick_unit;
        if (empty) {
            int days = 10000;
            for (int j = 9; j >= 0; --j)
                if (c->available[j] && c->build_time[j] < days) { quick = (int16_t)j; days = c->build_time[j]; }
        }
        if (edition == W1_RETAIL_210) supply->last_quick_unit = quick;
        int active = w1_get_city_production(w,(int16_t)i,&type,&remaining,&vector,&destination);
        if ((!active || (empty && quick != type)) && (g->turn < 10 || empty)) {
            if (edition == W1_RETAIL_210) w1_queue_quick_defender(g,ai,(int16_t)i);
            else queue_unit(g,edition,(int16_t)i,2,quick,-1,supply->demo_enhanced);
        }
    }
}

enum W1TurnPhase w1_issue_computer_production(W1TurnController *t, W1ComputerContext *ai,
                                            const W1CityStrategyRules *rules, W1CityPlanning *plan,
                                            W1Reinforcements *supply)
{
    if (t->phase != W1_TURN_COMPUTER_OFFENSIVES || !w1_city_ai_indices_valid(t->edition,t->game))
        return t->phase;
    W1SavedGame *g = t->game;
    int demo = t->edition == W1_DEMO_102;
    int16_t side = g->production.player, source = -1, target = -1;
    int rival = g->diplomacy.war_target[side];
    if ((plan->seek_target || (demo && plan->assaults)) && (rival < -1 || rival >= 8)) return t->phase;
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        const W1ProductionCity *c = &g->production.cities[i];
        if ((plan->orders[i] == (demo ? 5 : 6) && c->ai_target_city < 0) ||
            (c->owner != 15 && (unsigned)c->owner >= 8)) return t->phase;
    }
    if (demo) {
        /* City expansion runs from city 79 down to 0. In the original demo,
         * its movement-class local at 1fb6:2e29 aliases the second march's
         * previous-city word. With only expansion orders and no offensive
         * search, none of the intervening callees overwrite that word. */
        supply->have_demo_expansion_movement = 0;
        if (!plan->seek_target && !plan->assaults) {
            for (int i = 0; i < W1_CITY_COUNT; ++i) {
                const W1ProductionCity *city = &g->production.cities[i];
                if (city->owner != side) continue;
                if (plan->orders[i] != 0) {
                    supply->have_demo_expansion_movement = 0;
                    break;
                }
                if (!supply->have_demo_expansion_movement) {
                    supply->demo_expansion_movement = ai->movement[city->preferred_units[2]];
                    supply->have_demo_expansion_movement = 1;
                }
            }
        }
        int enhanced = supply->demo_enhanced;
        if (!plan->seek_target && plan->assaults && w1_choose_war_opponent(t->edition,g,side,t->rng))
            w1_find_demo_frontier_assault(g,ai,plan,&supply->offensive,&source,&target,0,enhanced,t->rng);
        if (plan->seek_target &&
            w1_find_demo_frontier_assault(g,ai,plan,&supply->offensive,&source,&target,1,enhanced,t->rng)) {
            w1_start_demo_assault(g,ai,plan,source,target,enhanced,t->rng);
        }
        w1_launch_demo_assaults(g,ai,plan,t->rng);
        w1_reinforce_demo_assaults(g,ai,plan,enhanced);
    } else {
        if (plan->seek_target) {
            if (w1_find_frontier_assault(g,ai,plan,&supply->offensive,&source,&target,t->rng))
                w1_start_city_assault(g,ai,plan,source,target);
        }
        w1_launch_ready_assaults(g,ai,plan,t->rng);
    }
    w1_order_city_reinforcements(t->edition,t->game,ai,rules,plan,supply,t->rng);
    return t->phase = W1_TURN_COMPUTER_SPECIAL_ORDERS;
}

int w1_prepare_retail_special_orders(W1TurnController *turn, W1ComputerContext *ai)
{
    W1SavedGame *g = turn->game;
    int side = g->production.player;
    if (!g->difficulty[side]) return 1;
    /* Idle-only entry used by existing callers. The full turn goes through
     * w1_plan_retail_special_orders for both occupied and empty armies. */
    for (int i = 0; i < g->production.high_water; ++i) {
        const W1Army *u = &g->production.armies[i];
        if (u->owner == side && u->x != -1 && u->type >= 10 && !(u->flags & 0x40)) return 0;
    }
    w1_begin_retail_hero_orders(g,ai,turn->rng);
    return 1;
}

enum W1TurnPhase w1_complete_computer_marches(W1TurnController *t, W1ComputerContext *ai,
                                             const W1ComputerRules *rules, const W1PlayerRules *player,
                                             W1MarchState *march, const W1MarchRules *march_rules,
                                             W1Reinforcements *supply, const W1DemoOrderMemory *memory)
{
    if (!w1_city_ai_indices_valid(t->edition,t->game)) return t->phase;
    if (t->phase == W1_TURN_COMPUTER_SPECIAL_ORDERS) {
        if (t->edition == W1_RETAIL_210 && t->game->difficulty[t->game->production.player]) {
            w1_refresh_computer_context(ai,rules,player,t->game);
            const W1FirstTurnOrders *opening = march_rules->have_opening ? &march_rules->opening : NULL;
            if (w1_plan_retail_special_orders(t->game,ai,&march->retail_heroes,opening,memory,t->rng) < 0)
                return t->phase;
        }
        t->phase = W1_TURN_COMPUTER_SECOND_MARCH;
    }
    if (t->phase != W1_TURN_COMPUTER_SECOND_MARCH) return t->phase;
    int16_t initial_followup = march->last_followup_city;
    int use_expansion_movement = t->edition == W1_DEMO_102 && supply->have_demo_expansion_movement;
    if (use_expansion_movement) march->last_followup_city = supply->demo_expansion_movement;
    int result = w1_run_ai_marches(t->edition,t->game,t->heroes,march_rules->guardian_strength,ai,rules,player,
                                   march,memory,t->rng);
    if (use_expansion_movement) march->last_followup_city = initial_followup;
    if (result != 1) return t->phase;
    w1_fill_unguarded_city_production(t->edition,t->game,ai,supply);
    memset(march->march.selected.slot,0,sizeof march->march.selected.slot);
    march->march.selected.leader = NULL;
    t->phase = W1_TURN_COMPUTER_STRATEGY;
    return w1_finish_computer_turn(t);
}
