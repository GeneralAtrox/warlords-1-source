#include "turns.h"
#include <string.h>

int w1_offer_surrender(W1TurnController *t)
{
    W1SavedGame *g = t->game;
    if (g->surrender_offered) return 0;
    w1_count_owned_cities(g);
    int humans = 0, cities = 0, largest_opponent = 0;
    for (int i = 0; i < 8; ++i) {
        if (!g->alive[i]) continue;
        if (g->diplomacy.human[i] == 1) {
            ++humans;
            cities = g->city_counts[i];
        } else if (g->diplomacy.human[i] == 0 && g->city_counts[i] > largest_opponent)
            largest_opponent = g->city_counts[i]; /* 1b90:0434 weighs computer sides (word 0) only. */
    }
    if (t->edition != W1_RETAIL_210) return 0;
    /* The original also tests ds:2082, which no code or data writes (always 0). */
    if (!humans) {
        w1_present_turn_event(&t->ending, W1_EVENT_WAR_CONTINUES, -1);
        return 0;
    }
    if (humans == 1 && cities > 40 && cities > largest_opponent+15) {
        g->surrender_offered = 1;
        w1_present_turn_event(&t->ending, W1_EVENT_SURRENDER_OFFERED, g->production.player);
        return 1;
    }
    return 0;
}

static enum W1TurnPhase continue_arrivals(W1TurnController *t, int show_remaining)
{
    W1Production *world = &t->game->production;
    if (w1_continue_vector_deliveries(world, &t->deliveries, show_remaining))
        return t->phase = W1_TURN_VECTOR_ARRIVAL;
    t->game->player_records[world->player].reserved10[1] = 1;
    if (w1_begin_production_reports(t->production, t->edition, t->game))
        return t->phase = W1_TURN_PRODUCTION;
    return t->phase = W1_TURN_HUMAN;
}

enum W1TurnPhase w1_answer_vector_arrival(W1TurnController *t, int show_remaining)
{
    if (t->phase != W1_TURN_VECTOR_ARRIVAL) return t->phase;
    return continue_arrivals(t, show_remaining);
}

static enum W1TurnPhase finish_human_setup(W1TurnController *t)
{
    W1SavedGame *g = t->game;
    W1Production *w = &g->production;
    W1SavedPlayer *p = &g->player_records[w->player];
    if (g->turn == 1) p->reserved10[1] = 1;
    else if (p->reserved10[0] && !p->reserved10[1] && !g->war_over) {
        if (t->production) {
            t->deliveries.next_army = w->high_water;
            t->deliveries.pending_army = -1;
            return continue_arrivals(t, 1);
        }
        w1_deliver_vectored_units(w);
        for (int i = 0; i < W1_CITY_COUNT; ++i) {
            int shown = w1_report_city_production(t->edition,w,NULL,(int16_t)i,NULL,0);
            /* Acknowledging a report resumes at the next city. The original
             * continuation treats index 79 as the end when a report at 78 stopped it. */
            if (shown && i == W1_CITY_COUNT-2) break;
        }
        p->reserved10[1] = 1;
    }
    return t->phase = W1_TURN_HUMAN;
}

enum W1TurnPhase w1_turn_production_input(W1TurnController *t, enum W1ProductionChoice choice)
{
    if (t->phase != W1_TURN_PRODUCTION) return t->phase;
    if (w1_answer_production_report(t->production, t->edition, t->game, choice)) return t->phase;
    return t->phase = W1_TURN_HUMAN;
}

static enum W1TurnPhase next_human(W1TurnController *t, int start)
{
    W1SavedGame *g = t->game;
    for (int i = start; i < 8; ++i) {
        if (!g->alive[i] || g->diplomacy.human[i] != 1) continue;
        memset(&t->offer,0,sizeof(t->offer));
        if (t->edition == W1_DEMO_102 && g->turn == 40 && !t->ending.demo_limit_shown) {
            g->war_over = g->surrender_offered = 1;
            for (int side = 0; side < 8; ++side) g->diplomacy.human[side] = 1;
            t->ending.outcome = W1_DEMO_LIMIT;
            t->ending.demo_limit_shown = 1;
            t->ending.show_demo_limit = 1;
        }
        w1_begin_side_turn(t->edition,g,t->heroes,&t->offer,(int16_t)i,NULL,t->rng);
        /* The side opener redraws immediately. Apply the original visible-map clamp. */
        W1Viewport *v = &g->view;
        if (v->left < 0) v->left = 0;
        if (v->left > W1_MAP_WIDTH-9) v->left = W1_MAP_WIDTH-9;
        if (v->top < 0) v->top = 0;
        if (v->top > W1_MAP_HEIGHT-8) v->top = W1_MAP_HEIGHT-8;
        v->right = v->left + 8;
        v->bottom = v->top + 7;
        if (t->offer.decision != W1_HERO_NONE) return t->phase = W1_TURN_HERO;
        return finish_human_setup(t);
    }
    return W1_TURN_FINISHED;
}

static enum W1TurnPhase next_computer(W1TurnController *t, int start)
{
    W1SavedGame *g = t->game;
    for (int i = start; i < 8; ++i) {
        if (!g->alive[i] || g->diplomacy.human[i] != 0) continue;
        g->production.player = (int16_t)i;
        return t->phase = W1_TURN_COMPUTER;
    }
    return t->phase = next_human(t,0);
}

static enum W1TurnPhase start_next_round(W1TurnController *t)
{
    W1SavedGame *g = t->game;
    /* 1312:000e leaves ds:d1c2 as the last computer pass set it: Observe (ds:2086) or side 7's observe flag. */
    t->ending.timed_eliminations = (uint8_t)(t->edition==W1_RETAIL_210 &&
                                             (t->ending.observe_computers || g->observe[7]));
    if (!w1_finish_war_round(t->edition, g, &t->ending)) return t->phase = W1_TURN_FINISHED;
    g->turn = g->turn == INT16_MAX ? INT16_MIN : (int16_t)(g->turn+1);
    for (int i = 0; i < 8; ++i) {
        g->player_records[i].reserved10[0] = g->war_over != 0;
        g->player_records[i].reserved10[1] = g->war_over != 0;
    }
    return next_computer(t,0);
}

void w1_open_turns(W1TurnController *t, W1Edition edition, W1SavedGame *game,
                   const W1HeroRules *heroes, uint32_t *rng)
{
    memset(t,0,sizeof(*t));
    t->edition = edition;
    t->game = game;
    t->heroes = heroes;
    t->ending.winner = -1;
    t->rng = rng;
    if ((unsigned)game->production.player >= 8) t->phase = W1_TURN_FINISHED;
    else t->phase = game->diplomacy.human[game->production.player] ? W1_TURN_HUMAN : W1_TURN_COMPUTER;
}

enum W1TurnPhase w1_start_first_round(W1TurnController *t)
{
    return next_computer(t,0);
}

enum W1TurnPhase w1_end_human_turn(W1TurnController *t)
{
    W1SavedGame *g = t->game;
    if (t->phase != W1_TURN_HUMAN) return t->phase;
    if (w1_offer_surrender(t)) return t->phase = W1_TURN_SURRENDER;
    if (next_human(t,g->production.player+1) != W1_TURN_FINISHED) return t->phase;
    return start_next_round(t);
}

int w1_city_ai_indices_valid(W1Edition edition, const W1SavedGame *g)
{
    int side = g->production.player;
    if ((unsigned)side >= 8 || (unsigned)g->difficulty[side] >= 4) return 0;
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        const W1ProductionCity *c = &g->production.cities[i];
        if (c->ai_target_city < -1 || c->ai_target_city >= W1_CITY_COUNT ||
            (unsigned)c->preferred_units[1] >= W1_CITY_UNIT_TYPES) return 0;
        /* In retail, [0] is an island flag and [2] counts strong defenders. */
        if (edition == W1_DEMO_102 && ((unsigned)c->preferred_units[0] >= W1_CITY_UNIT_TYPES ||
                                      (unsigned)c->preferred_units[2] >= W1_CITY_UNIT_TYPES ||
                                      (unsigned)c->alternate_assault_unit >= W1_CITY_UNIT_TYPES)) return 0;
    }
    return 1;
}

enum W1TurnPhase w1_begin_computer_strategy(W1TurnController *t, const W1DemoHeroAI *ai)
{
    if (t->phase != W1_TURN_COMPUTER || !w1_city_ai_indices_valid(t->edition,t->game)) return t->phase;
    W1SavedGame *g = t->game;
    W1Production *w = &g->production;
    if (!ai && !g->surrender_offered && g->turn != 1)
        for (int i = 0; i < w->high_water; ++i)
            if (w->armies[i].owner == w->player && w->armies[i].type == 15) return t->phase;
    if (g->city_counts[w->player] <= 0) {
        w1_rebuild_army_occupancy(w->tiles,w->armies,w->high_water);
        g->selected_army_offset = 0;
        t->phase = W1_TURN_COMPUTER_STRATEGY;
        return w1_finish_computer_turn(t);
    }
    memset(&t->offer,0,sizeof(t->offer));
    w1_begin_side_turn(t->edition,g,t->heroes,&t->offer,w->player,ai,t->rng);
    w1_advance_city_production(w);
    return t->phase = W1_TURN_COMPUTER_STRATEGY;
}

static enum W1TurnPhase after_computer(W1TurnController *t)
{
    if (next_computer(t,t->game->production.player+1) != W1_TURN_FINISHED) return t->phase;
    return start_next_round(t);
}

enum W1TurnPhase w1_finish_computer_turn(W1TurnController *t)
{
    if (t->phase != W1_TURN_COMPUTER_STRATEGY) return t->phase;
    t->game->selected_army_offset = 0;
    if (t->ending.observe_computers && t->ending.stop_computers) {
        t->ending.stop_computers = 0;
        return t->phase = W1_TURN_OBSERVER_CONFIRM;
    }
    return after_computer(t);
}

enum W1TurnPhase w1_answer_observer(W1TurnController *t, int stop)
{
    if (t->phase != W1_TURN_OBSERVER_CONFIRM) return t->phase;
    if (stop)
        for (int i=0;i<8;++i) t->game->diplomacy.human[i]=1;
    return after_computer(t);
}

enum W1TurnPhase w1_turn_hero_input(W1TurnController *t, enum W1HeroInput input, const char *name)
{
    if (t->phase != W1_TURN_HERO ||
        !w1_handle_hero_input(t->edition,t->game,t->heroes,&t->offer,input,name,t->rng) ||
        t->offer.decision != W1_HERO_NONE) return t->phase;
    return finish_human_setup(t);
}

enum W1TurnPhase w1_answer_surrender(W1TurnController *t, int accept)
{
    if (t->phase != W1_TURN_SURRENDER) return t->phase;
    if (accept) {
        t->ending.outcome = W1_DOMINATION_ACCEPTED;
        t->ending.winner = t->game->production.player;
        t->game->war_over = 1;
        for (int i = 0; i < 8; ++i) t->game->diplomacy.human[i] = 1;
        w1_present_turn_event(&t->ending, W1_EVENT_SURRENDER_ACCEPTED, t->game->production.player);
    } else if (t->edition == W1_RETAIL_210) {
        /* 1312:1864 calls 1b90:0730 when the scroll is refused. */
        w1_start_no_quarter_war(t->game, t->rng);
        t->ending.no_quarter = 1;
    }
    return t->phase = W1_TURN_HUMAN;
}
