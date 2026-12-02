#include "city_assault.h"
#include "warlords1.h"
#include "scenario_extensions.h"

int w1_read_offensive_rules(FILE *file, W1OffensiveRules *rules)
{
    return w1_read_scenario_extension(file, "W1WARAI1", rules, sizeof *rules);
}

static int16_t choose_garrison_mode(W1Edition edition, W1Production *w, int number,
                                    const W1ComputerRules *computer, const W1OffensiveRules *rules)
{
    W1ProductionCity *city = &w->cities[number];
    if (city->ai_target_city >= 0 && w->cities[city->ai_target_city].owner == w->player)
        city->ai_target_city = -1;
    if (edition == W1_RETAIL_210)
        return city->ai_target_city != -1 ? 5 : city->vector_enabled ? 4 : 3;
    if (city->ai_target_city != -1) return 4;
    if (city->vector_enabled) {
        int dest = W1_CITY_COUNT - 1;
        while (dest >= 0 && (w->cities[dest].x != city->vector_x || w->cities[dest].y != city->vector_y))
            --dest;
        /* A missing destination leaves -1 in the original city's subscript. */
        int owner = dest < 0 ? rules->demo_outside_owner : w->cities[dest].owner;
        int target = dest < 0 ? computer->outside_order : w->cities[dest].ai_target_city;
        if (owner == w->player && target != -1) return 3;
        city->vector_enabled = 0;
    }
    return 2;
}

enum W1TurnPhase w1_review_city_orders(W1TurnController *turn, W1ComputerContext *ai,
                                      const W1ComputerRules *computer, const W1CityStrategyRules *rules,
                                      const W1OffensiveRules *offensive, W1CityPlanning *plan)
{
    W1SavedGame *game = turn->game;
    W1Production *w = &game->production;
    int side = w->player, demo = turn->edition == W1_DEMO_102;
    if (turn->phase != W1_TURN_COMPUTER_CITY_ORDERS || !rules || !offensive ||
        !w1_city_ai_indices_valid(turn->edition,game)) return turn->phase;
    plan->uncommitted = plan->assaults = plan->ground_assaults = 0;
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        W1ProductionCity *city = &w->cities[i];
        if (city->owner != side || plan->orders[i] == 0) continue;
        int16_t mode = choose_garrison_mode(turn->edition, w, i, computer, offensive);
        ai->orders[i] = city->ai_target_city;
        int result = w1_organize_city_garrison(turn->edition, game, ai, rules, (int16_t)i, &mode, turn->rng);
        plan->orders[i] = result ? mode : -1;
        if (!result) continue;
        if (mode >= (demo ? 4 : 5)) {
            ++plan->assaults;
            if (!demo && ai->movement[city->preferred_units[1]] == 0) ++plan->ground_assaults;
        }
        if (demo ? mode == 2 : (mode == 3 || mode == 4)) ++plan->uncommitted;
    }
    int gold = game->player_records[side].gold;
    int difficulty = game->difficulty[side], cities = game->city_counts[side];
    int bracket = plan->assaults < 6 ? plan->assaults : 6;
    plan->seek_target = (plan->expansions < plan->uncommitted || (!plan->expansions && !plan->assaults)) &&
                        (gold >= 200 || cities <= 3) && gold >= offensive->minimum_gold[bracket] &&
                        plan->assaults < offensive->active_limit[difficulty] &&
                        (demo || difficulty != 3 || cities / 4 >= plan->ground_assaults);
    turn->phase = W1_TURN_COMPUTER_OFFENSIVES;
    return turn->phase;
}

void w1_post_garrison_army(W1Garrison *g, int corner, int16_t slot)
{
    W1Production *w = &g->game->production;
    W1Army *u = &w->armies[slot];
    const W1ProductionCity *c = &w->cities[g->number];
    ++g->corners[corner];
    u->x = c->x + g->rules->corner_x[corner];
    u->y = c->y + g->rules->corner_y[corner];
    w1_mark_army_tile_occupied(w->tiles, u);
}

int16_t w1_reconsider_staging_target(W1Garrison *g, int16_t *target)
{
    W1SavedGame *game = g->game;
    W1Production *w = &game->production;
    W1ProductionCity *home = &w->cities[g->number];
    W1ProductionCity *dest = &w->cities[*target];
    int side = w->player, valid = dest->owner != 15;
    if (game->difficulty[side] <= 1 || g->ai->movement[home->preferred_units[1]] == 5 ||
        home->preferred_units[0] != 0) return (int16_t)valid;
    int16_t count, n, neighbors[W1_CITY_LINKS], replacement = -1;
    int16_t distance = w1_lords_distance(home->x, home->y, dest->x, dest->y);
    int16_t strength = (int16_t)(5 * w1_city_region_strength(&g->ai->map, *target, &count, 1)) / 4;
    if (distance < 10) distance = 10;
    w1_list_city_neighbors(g->ai->ai.city_links[g->number], neighbors, &n);
    for (int i = n - 1; i >= 0; --i) {
        int16_t city = neighbors[i];
        const W1ProductionCity *other = &w->cities[city];
        int owner = other->owner;
        int prioritize = game->difficulty[side] == 3 && owner != 15 && game->diplomacy.human[owner] == 1 &&
                         game->city_counts[side] + 5 <= game->city_counts[owner];
        if (!prioritize && (city == *target || owner == side ||
            (other->reserved82 != side && owner != game->diplomacy.war_target[side]))) continue;
        int16_t d = w1_lords_distance(home->x, home->y, other->x, other->y);
        int16_t defenders = w1_city_region_strength(&g->ai->map, city, &count, 1);
        if (d < distance && defenders < strength) { strength = defenders; replacement = city; }
    }
    if (replacement >= 0) {
        *target = home->ai_target_city = replacement;
        g->ai->orders[g->number] = replacement;
        return 1;
    }
    return (int16_t)valid;
}

static int assault_unit_matches(const W1Garrison *g, const W1Army *u, int movement)
{
    int cls = g->ai->movement[u->type];
    return cls == movement || cls == 5 || u->type == 15 || (movement != 5 && u->type > 9);
}

void w1_form_city_assault(W1Edition edition, W1Garrison *g, int has_hero, uint32_t *rng)
{
    W1SavedGame *game = g->game;
    W1Production *w = &game->production;
    W1ProductionCity *city = &w->cities[g->number];
    int16_t target = city->ai_target_city, side = w->player;
    int movement = g->ai->movement[city->preferred_units[1]];
    int attack = 0, strength = 0, origin_strength = 0, has_special = 0, sent_hero = 0, last = -1;
    int16_t target_count = 0, home_count, distance = 0;
    int demo = edition == W1_DEMO_102;
    if (demo) {
        const W1ProductionCity *dest = &w->cities[target];
        strength = w1_demo_garrison_strength(&g->ai->cities[target], g->ai->bonuses[dest->defense],
                                             w->armies, w->high_water);
        if (game->income[side] < w->upkeep[side] && game->player_records[side].gold < w1_dice(rng,1,700,300))
            strength = 10;
        if (strength < 12 && g->count > 4 && g->count < 10) attack = 5;
        if (strength > 60 && movement != 5) g->quota = 16;
    } else {
        if (g->count <= 3) return;
        if (!w1_reconsider_staging_target(g, &target)) {
            g->ai->orders[g->number] = city->ai_target_city = -1;
            g->mode = 3;
            return;
        }
        const W1ProductionCity *dest = &w->cities[target];
        strength = w1_city_region_strength(&g->ai->map, target, &target_count, 1);
        origin_strength = w1_city_region_strength(&g->ai->map, g->number, &home_count, 0);
        distance = w1_lords_distance(city->x, city->y, dest->x, dest->y);
        /* DOS rolls for a treasury flag even though this branch never reads the flag again. */
        if (game->income[side] < w->upkeep[side]) (void)w1_dice(rng,1,700,300);
    }
    for (int i = 0; i < g->count && attack < 8; ++i) {
        int slot = g->troops[i];
        if (slot < 0) continue;
        W1Army *u = &w->armies[slot];
        if ((demo || movement != 0) && !assault_unit_matches(g, u, movement)) continue;
        if (!demo && ((u->type == 15 && sent_hero) || (u->type == 12 && has_special))) continue;
        if (u->type == 15) sent_hero = 1;
        if (u->type == 12) has_special = 1;
        last = slot;
        w1_post_garrison_army(g,0,(int16_t)slot);
        g->troops[i] = -1;
        ++attack;
    }
    if (demo) {
        if (attack >= 8 && (strength < 12 || attack + g->quota <= g->count)) g->mode = 5;
    } else {
        int required = has_hero ? 2 : g->quota;
        if (attack > 1 && attack == g->count) {
            /* The original moves this soldier without adjusting its scratch corner counts. */
            W1Army *u = &w->armies[last];
            u->x = city->x + g->rules->corner_x[1];
            u->y = city->y + g->rules->corner_y[1];
            w1_mark_army_tile_occupied(w->tiles, u);
            --attack;
        }
        if (!movement && (distance < 10 || attack > 5) && target_count < 8 &&
            (strength/2)*3 < origin_strength && attack > 2) required = 0;
        if (!required || (attack >= 8 && attack + required <= g->count)) g->mode = 6;
    }
}
