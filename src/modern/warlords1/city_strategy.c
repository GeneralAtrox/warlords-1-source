#include "city_strategy.h"
#include "city_assault.h"
#include "scenario_extensions.h"
#include "warlords1.h"

int w1_read_city_strategy_rules(FILE *file, W1CityStrategyRules *rules)
{
    return w1_read_scenario_extension(file, "W1CITYAI", rules, sizeof *rules);
}

int16_t w1_raze_city(W1Edition edition, W1SavedGame *g, int16_t x, int16_t y)
{
    W1Production *world = &g->production;
    int16_t side = world->player;
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        W1ProductionCity *city = &world->cities[i];
        if ((city->x != x && city->x != x - 1) || (city->y != y && city->y != y - 1))
            continue;
        g->income[side] -= city->income;
        --g->city_counts[side];
        city->owner = 15;
        for (int row = 0; row < 2; ++row) {
            for (int col = 0; col < 2; ++col) {
                uint16_t *tile = &world->tiles[(city->y + row) * W1_MAP_WIDTH + city->x + col];
                *tile = (*tile & 0xff80) | 12;
            }
        }
        if (edition == W1_RETAIL_210) {
            city->reserved82 = 15;
            if (city->vector_enabled) {
                city->vector_enabled = 0;
                city->ai_target_city = -1;
            }
            for (int j = 0; j < W1_CITY_COUNT; ++j) {
                W1ProductionCity *source = &world->cities[j];
                if (source->vector_enabled && source->vector_x == city->x && source->vector_y == city->y) {
                    source->vector_enabled = source->vector_x = source->vector_y = 0;
                    source->unit_type = -1;
                    source->remaining = 0;
                }
            }
        }
        if (g->player_records[side].capital_x == city->x && g->player_records[side].capital_y == city->y)
            w1_relocate_captured_capital(g, side);
        for (int j = 0; j < 8; ++j) ++g->diplomacy.hostility[j][side];
        return (int16_t)i;
    }
    return -1;
}

int16_t w1_plan_city_defense(W1Edition edition, W1SavedGame *g, int16_t side, int16_t number,
                             const int16_t links[W1_CITY_LINKS], const W1CityStrategyRules *rules,
                             uint32_t *rng, int16_t *garrison, int16_t *reserve)
{
    W1ProductionCity *city = &g->production.cities[number];
    W1SavedPlayer *player = &g->player_records[side];
    int demo = edition == W1_DEMO_102;
    int16_t neighbors[W1_CITY_LINKS], count, friendly = 0, enemy = 0;
    int budget = 2, wanted = 2;
    *garrison = 2;
    if (demo) {
        player->reserved10[2] = player->gold >= 3501 || (player->gold >= 1501 && player->reserved10[2]);
        if (player->gold < 0) return 1;
        if (player->gold >= 50 && city->cost[city->preferred_units[0]] / 2 != 0)
            budget = city->income;
        wanted = 0;
        if (player->reserved10[2]) {
            budget += 4;
            if (budget > 16) budget = 16;
            wanted = 6;
        }
    } else {
        *reserve = 2;
        if (player->gold <= 5) return 1;
        *reserve = 4;
    }
    w1_list_city_neighbors(links, neighbors, &count);
    for (int i = count - 1; i >= 0; --i) {
        int owner = g->production.cities[neighbors[i]].owner;
        if (owner == side) {
            ++friendly;
            if (demo && wanted < 3) wanted = 3;
        } else if (owner == g->diplomacy.war_target[side]) {
            ++enemy;
            if (demo) {
                wanted += 4;
                budget += 2;
                if (budget > 16) budget = 16;
            } else {
                ++wanted;
                *reserve = 12;
            }
        } else if (owner == 15) {
            if (demo) ++wanted;
        } else if (demo) {
            wanted += 2;
            if (wanted < 4) wanted = 4;
        } else {
            ++wanted;
            *reserve = 6;
        }
    }
    if (!friendly && enemy > 1 && g->city_counts[side] > 6 && city->ai_target_city == -1 &&
        player->aggressor && w1_lords_distance(city->x, city->y, player->capital_x, player->capital_y) > 20) {
        w1_raze_city(edition, g, city->x, city->y);
        *garrison = 0;
        return 0;
    }
    int defense = city->defense;
    if (demo) {
        const W1SavedPlayer *active = &g->player_records[g->production.player];
        int consider = enemy || w1_dice(rng, 1, 4, 0) == 1 ||
                       (city->x == active->capital_x && city->y == active->capital_y);
        if (consider && g->difficulty[side] > 0 && rules->fortify_threshold[defense] < player->gold &&
            defense < w1_dice(rng, 1, 10, 2) && defense < 10)
            player->gold -= rules->defense_price[++city->defense];
        wanted -= player->reserved10[3];
        if (wanted < 2) wanted = 2;
        if (budget < wanted) wanted = budget;
    } else if (g->difficulty[side] > 0 &&
               (int16_t)(rules->defense_price[defense] + 200) < player->gold && defense < 3) {
        player->gold -= rules->defense_price[++city->defense];
    }
    *garrison = (int16_t)wanted;
    return 1;
}

/* An army layout which overflows the DOS local cannot be retried after an
 * earlier city has already spent gold or issued an order. Check it before
 * entering the side's first city; retail frees ordinary overflow soldiers. */
static int city_stack_fits(const W1Production *w, int number, W1Edition edition)
{
    const W1ProductionCity *city = &w->cities[number];
    int found = 0;
    for (int i = w->high_water - 1; i >= 0; --i) {
        const W1Army *u = &w->armies[i];
        if (u->owner != w->player || u->x < city->x || u->x > city->x + 1 ||
            u->y < city->y || u->y > city->y + 1) continue;
        if (++found > 32 && (edition == W1_DEMO_102 || u->type == 15)) return 0;
    }
    return 1;
}

enum W1TurnPhase w1_plan_computer_expansion(W1TurnController *t, W1ComputerContext *ai,
                                           const W1ComputerRules *computer, const W1PlayerRules *player,
                                           const W1CityStrategyRules *rules, W1CityPlanning *plan)
{
    W1Production *w = &t->game->production;
    if (t->phase != W1_TURN_COMPUTER_CITIES || !rules || !w1_city_ai_indices_valid(t->edition,t->game))
        return t->phase;
    if (w->high_water > 32)
        for (int i = 0; i < W1_CITY_COUNT; ++i)
            if (w->cities[i].owner == w->player && !city_stack_fits(w, i, t->edition)) return t->phase;
    w1_refresh_computer_context(ai, computer, player, t->game);
    for (int i = 0; i < W1_CITY_COUNT; ++i) plan->orders[i] = -1;
    plan->expansions = 0;
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        if (w->cities[i].owner == w->player)
            plan->expansions += w1_plan_city_expansion(t->edition, t->game, ai, rules, (int16_t)i,
                                                      &plan->orders[i], t->rng);
    }
    t->phase = W1_TURN_COMPUTER_CITY_ORDERS;
    return t->phase;
}

static int within_city(const W1Army *u, const W1ProductionCity *city)
{
    return city->x <= u->x && u->x <= city->x + 1 && city->y <= u->y && u->y <= city->y + 1;
}

static int16_t nearest_city_with_orders(const W1Production *w, const W1ProductionCity *city)
{
    int16_t best = 10000, result = -1;
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        const W1ProductionCity *c = &w->cities[i];
        if (c->owner != w->player || c->ai_target_city == -1) continue;
        int16_t dist = w1_lords_distance(city->x, city->y, c->x, c->y);
        if (dist < best) { best = dist; result = (int16_t)i; }
    }
    return result;
}

int16_t w1_organize_city_garrison(W1Edition edition, W1SavedGame *g, W1ComputerContext *ai,
                                 const W1CityStrategyRules *rules, int16_t number, int16_t *mode,
                                 uint32_t *rng)
{
    W1Production *w = &g->production;
    W1ProductionCity *city = &w->cities[number];
    int demo = edition == W1_DEMO_102, side = w->player;
    int count = 0, ordered = 0, strong = 0, has_hero = 0, first_flier = !demo;
    W1Garrison formation = {0};
    int16_t members[32], *sorted = formation.troops, *spaces = formation.corners, quota = 0, reserve = 0;
    formation.game = g;
    formation.ai = ai;
    formation.rules = rules;
    formation.number = number;
    for (int i = w->high_water - 1; i >= 0; --i) {
        W1Army *u = &w->armies[i];
        if (u->owner != side || !within_city(u, city)) continue;
        if (u->destination_x != -1) ordered = 1;
        if (u->type == 15) has_hero = 1;
        if (u->type < 10 && u->strength > 3) ++strong;
        if (count < 32) members[count++] = (int16_t)i;
        else if (!demo && u->type != 15) w1_release_army_slot(u, w->upkeep);
        else return -1; /* The original writes beyond its 32-slot local. */
    }
    if (!demo) city->preferred_units[2] = (int16_t)strong;
    if (ordered && w1_dice(rng, 1, 4, -1) == 0) return 1;
    w1_plan_city_defense(edition, g, (int16_t)side, number, ai->ai.city_links[number], rules,
                         rng, &quota, &reserve);
    ai->cities[number].owner = (uint8_t)city->owner;
    ai->defense[number] = city->defense;
    if (!quota) {
        int16_t dest = w1_nearest_ai_target_city(edition, ai->cities, (uint8_t)side, city->x, city->y);
        for (int i = 0; i < count; ++i) w->armies[members[i]].destination_x = dest;
        return 0;
    }
    if (!*mode && g->difficulty[side] > 1) {
        quota = demo ? w1_demo_assess_city_threat(&ai->cities[number], g->turn, (uint8_t)side,
                                                g->city_counts[side], w->armies, w->high_water)
                     : w1_assess_city_threat(&ai->cities[number], number, g->turn, (uint8_t)side,
                                            g->diplomacy.human, w->armies, w->high_water);
    }
    if (demo) {
        if (quota > 16) quota = 16;
        if (count < quota && *mode != 4 && (*mode != 3 || count < 4)) *mode = 1;
        if (number % 4 == g->turn % 4 && (*mode == 2 || *mode == 3)) return 1;
    } else {
        if (count < 2 && *mode != 0 && *mode != 5) *mode = 1;
        else if (strong < quota && *mode != 0 && *mode != 5 && *mode != 4) *mode = 2;
        if (number % 4 == g->turn % 4 && *mode == 4) return 1;
    }
    int reserves = *mode == 0 ? 8 : 0;
    for (int i = 0; i < count; ++i) {
        int best = -1, strength = -1;
        for (int j = count - 1; j >= 0; --j) {
            if (members[j] < 0) continue;
            const W1Army *u = &w->armies[members[j]];
            if (u->type == 15) { best = j; break; }
            if (first_flier && ai->movement[u->type] == 5) { best = j; first_flier = 0; break; }
            if (u->strength > strength) { best = j; strength = u->strength; }
        }
        if (best == -1) { sorted[i] = -1; continue; }
        sorted[i] = members[best];
        members[best] = -1;
    }
    for (int j = 0; j < 4; ++j)
        w->tiles[(city->y + rules->corner_y[j]) * W1_MAP_WIDTH + city->x + rules->corner_x[j]] &= 0xf7ffu;
    if (!demo && strong > 3)
        for (int i = 0; i < count; ++i) {
            if (sorted[i] < 0) continue;
            W1Army *u = &w->armies[sorted[i]];
            if (u->strength < 4 && u->type != 15) {
                w1_release_army_slot(u, w->upkeep);
                sorted[i] = -1;
            }
        }
    if (*mode == (demo ? 4 : 5)) {
        formation.count = (int16_t)count;
        formation.mode = *mode;
        formation.quota = quota;
        w1_form_city_assault(edition, &formation, has_hero, rng);
        *mode = formation.mode;
        quota = formation.quota;
    }
    if (!demo && *mode != 5 && *mode != 6) {
        int posted_hero = 0;
        for (int i = 0; i < count; ++i) {
            if (sorted[i] < 0) continue;
            W1Army *u = &w->armies[sorted[i]];
            if (u->type == 15 && spaces[0] < 8) {
                w1_post_garrison_army(&formation, 0, sorted[i]);
                posted_hero = 1;
                sorted[i] = -1;
            }
        }
        if (posted_hero)
            for (int i = 0; i < count && spaces[0] < 8; ++i) {
                if (sorted[i] < 0 || ai->movement[w->armies[sorted[i]].type] != 5) continue;
                w1_post_garrison_army(&formation, 0, sorted[i]);
                sorted[i] = -1;
            }
    }
    if (!demo && *mode != 0) quota = reserve;
    for (int i = 0; i < count && quota > 0; ++i) {
        if (sorted[i] < 0 || w->armies[sorted[i]].type == 15) continue;
        w1_post_garrison_army(&formation, quota < 9 ? 1 : 2, sorted[i]);
        sorted[i] = -1;
        --quota;
    }
    for (int i = 0; i < count; ++i) {
        if (sorted[i] < 0) continue;
        W1Army *u = &w->armies[sorted[i]];
        if (reserves > 0) {
            w1_post_garrison_army(&formation, 0, sorted[i]);
            --reserves;
            continue;
        }
        int keep = u->type == 15;
        if (g->difficulty[side] > 1 && ai->movement[u->type] == 5 && (!demo || !keep)) {
            if (demo) {
                u->secondary_flags |= 4;
                continue;
            }
            int16_t dest = nearest_city_with_orders(w, city);
            if (dest >= 0) { u->destination_x = dest; keep = 1; }
        }
        if (!demo && (*mode == 5 || *mode == 6)) {
            int movement = ai->movement[city->preferred_units[1]];
            if (movement != 5 && movement != 1) keep = 1;
        }
        if (keep) {
            int corner = 3;
            while (corner && spaces[corner] >= 8) --corner;
            w1_post_garrison_army(&formation, corner, sorted[i]);
        } else {
            w1_release_army_slot(u, w->upkeep);
        }
    }
    return 1;
}

static int16_t choose_neutral_target(W1Edition edition, const W1Production *w,
                                     const W1CityStrategyRules *rules, const int16_t neutral[6],
                                     int16_t count, uint32_t *rng)
{
    for (int p = 0; p < (edition == W1_DEMO_102 ? 7 : 6); ++p)
        for (int j = 0; j < count; ++j)
            if (neutral[j] == rules->priority_city[p] - 1) return neutral[j];
    int16_t assigned[6] = {0}, best = 100, target = -1;
    for (int i = 0; i < w->high_water; ++i) {
        const W1Army *u = &w->armies[i];
        if (u->owner != w->player || u->destination_x < 0) continue;
        for (int j = 0; j < count; ++j)
            if (neutral[j] == u->destination_x) ++assigned[j];
    }
    for (int j = count - 1; j >= 0; --j) {
        if (assigned[j] >= 2) continue;
        int16_t score = 4 * assigned[j] + w1_dice(rng, 1, 3, 0);
        if (score < best) { best = score; target = neutral[j]; }
    }
    return target;
}

int16_t w1_plan_city_expansion(W1Edition edition, W1SavedGame *g, W1ComputerContext *ai,
                               const W1CityStrategyRules *rules, int16_t number, int16_t *scratch_order,
                               uint32_t *rng)
{
    W1Production *w = &g->production;
    W1ProductionCity *city = &w->cities[number];
    int16_t neutral[6], count;
    int demo = edition == W1_DEMO_102;
    int flying = demo ? ai->movement[city->preferred_units[2]] == 5 : city->preferred_units[0] != 0;
    int enemy = w1_find_city_expansion_targets(ai->cities, ai->ai.city_links[number], (uint8_t)w->player,
                                              w->tiles, ai->ai.terrain_classes, neutral, &count);
    if (enemy != -1) {
        int skip = 2;
        for (int i = w->high_water - 1; i >= 0; --i) {
            W1Army *u = &w->armies[i];
            if (u->owner != w->player || (u->flags & 0x40) || u->destination_x != -1 || u->type == 15 ||
                (flying && ai->movement[u->type] != 5) || !within_city(u, city)) continue;
            if (skip--) continue;
            u->flags |= 0x80;
            u->destination_x = (int16_t)enemy;
            break;
        }
    }
    if (city->ai_target_city != -1 || !count) return 0;
    *scratch_order = 0;
    int16_t mode = 0;
    int arranged = w1_organize_city_garrison(edition, g, ai, rules, number, &mode, rng);
    if (!arranged) *scratch_order = -1;
    if (arranged <= 0) return (int16_t)arranged;
    int16_t target = choose_neutral_target(edition, w, rules, neutral, count, rng);
    if (target < 0) return 0;
    for (int i = w->high_water - 1; i >= 0; --i) {
        W1Army *u = &w->armies[i];
        if (u->owner != w->player || (u->flags & 0x40) || u->destination_x != -1 ||
            u->x != city->x || u->y != city->y || (flying && ai->movement[u->type] != 5) ||
            (!demo && u->type == 15 && g->difficulty[w->player] && !(u->flags & 0x80))) continue;
        u->destination_x = target;
        if (g->difficulty[w->player]) u->flags |= 0x80;
    }
    return 1;
}
