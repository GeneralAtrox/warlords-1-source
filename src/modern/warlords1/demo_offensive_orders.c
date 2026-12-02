#include "demo_offensive_orders.h"
#include "warlords1.h"

static void queue_assault_unit(W1SavedGame *g,int16_t source,int16_t type,int16_t dest,int enhanced)
{
    W1Production *w = &g->production;
    w1_set_ai_production_order(W1_DEMO_102,w,source,1,type,dest != -1,dest,g->turn,enhanced,
                               &g->player_records[w->player].gold);
}

static void swap_assault_units(W1ProductionCity *c)
{
    int16_t old = c->preferred_units[1];
    c->preferred_units[1] = c->alternate_assault_unit;
    c->alternate_assault_unit = old;
}

int w1_vector_demo_assault_units(W1SavedGame *g,W1ComputerContext *ai,W1CityPlanning *plan,
                                 int16_t origin,int enhanced)
{
    W1Production *w = &g->production;
    const W1ProductionCity *home = &w->cities[origin];
    int side = w->player, movement = ai->movement[home->preferred_units[1]];
    int threshold = g->city_counts[side] < 6 ? 0 : g->city_counts[side] < 11 ? 4 : 5;
    int current = 0;
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        const W1ProductionCity *c = &w->cities[i];
        if (plan->orders[i] == 3 && c->vector_x == home->x && c->vector_y == home->y) ++current;
    }
    if (current > 3) return 0;
    int16_t source[4] = {-1,-1,-1,-1}, strength[4] = {-1,-1,-1,-1}, unit[4] = {-1,-1,-1,-1};
    int compatible[W1_CITY_UNIT_TYPES];
    for (int i = 0; i < W1_CITY_UNIT_TYPES; ++i)
        compatible[i] = movement == 0 ? ai->movement[i] != 3 : ai->movement[i] == movement;
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        if (plan->orders[i] != 2) continue;
        const W1ProductionCity *c = &w->cities[i];
        int type = c->preferred_units[1];
        if (ai->movement[type] != movement) {
            for (type = 0; type < W1_CITY_UNIT_TYPES; ++type)
                if (c->available[type] && compatible[type] == c->available[type]) break;
            if (type == W1_CITY_UNIT_TYPES) continue;
        }
        if (g->difficulty[side] > 1) {
            int maximum = 0;
            for (int j = 0; j < W1_CITY_UNIT_TYPES; ++j)
                if (c->available[j] && compatible[j] == c->available[j] && maximum < c->strength[j]) {
                    maximum = c->strength[j]; type = j;
                }
        }
        int replace = -1, gain = 0;
        for (int j = 0; j < 4; ++j) {
            if (source[j] == -1) { replace = j; break; }
            int delta = c->strength[type] - strength[j];
            if ((int8_t)gain < delta) { gain = delta; replace = j; }
        }
        if (replace >= 0 && c->strength[type] >= threshold) {
            source[replace] = (int16_t)i; unit[replace] = (int16_t)type; strength[replace] = c->strength[type];
        }
    }
    while (current < 4) {
        int index = -1, best = 0;
        for (int j = 0; j < 4; ++j)
            if (best < strength[j]) { best = strength[j]; index = j; }
        if (index < 0) break;
        if (g->player_records[side].gold > 50)
            queue_assault_unit(g,source[index],unit[index],origin,enhanced);
        strength[index] = -1;
        ++current;
    }
    return 1;
}

int w1_reinforce_demo_assaults(W1SavedGame *g,W1ComputerContext *ai,W1CityPlanning *plan,int enhanced)
{
    if (g->difficulty[g->production.player] != 3) return 0;
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i)
        if (plan->orders[i] == 4) w1_vector_demo_assault_units(g,ai,plan,(int16_t)i,enhanced);
    return 1;
}

int w1_start_demo_assault(W1SavedGame *g,W1ComputerContext *ai,W1CityPlanning *plan,int16_t source,
                          int16_t target,int enhanced,uint32_t *rng)
{
    int side = g->production.player;
    W1ProductionCity *c = &g->production.cities[source];
    if (c->ai_target_city == -1 && g->difficulty[side] > 1 && w1_dice(rng,1,2,0) == 1 &&
        (ai->movement[c->preferred_units[1]] != 5 || g->city_counts[side] < 25)) swap_assault_units(c);
    ai->orders[source] = c->ai_target_city = target;
    queue_assault_unit(g,source,-1,-1,enhanced);
    w1_vector_demo_assault_units(g,ai,plan,source,enhanced);
    return 1;
}

static int garrison(const W1ComputerContext *ai,int city)
{
    return w1_demo_garrison_strength(&ai->cities[city],ai->bonuses[ai->defense[city]],
                                     ai->map.armies,ai->map.army_count);
}

static int isolated_island(int city) { return city == 2 || city == 6 || city == 10; }

int w1_redirect_demo_assault(const W1SavedGame *g,const W1ComputerContext *ai,int16_t *target,uint32_t *rng)
{
    int city = *target, owner = g->production.cities[city].owner, side = g->production.player;
    if (isolated_island(city) || owner == 15 ||
        (!g->diplomacy.human[owner] && w1_dice(rng,1,2,-1))) return 0;
    int best = garrison(ai,city);
    int16_t neighbors[W1_CITY_LINKS], n, replacement = -1;
    w1_list_city_neighbors(ai->ai.city_links[city],neighbors,&n);
    for (int j = n - 1; j >= 0; --j) {
        int dest = neighbors[j], other = g->production.cities[dest].owner;
        if (isolated_island(dest) || (other != owner && other != g->diplomacy.war_target[side])) continue;
        int defenders = garrison(ai,dest);
        if (defenders < best) { best = defenders; replacement = (int16_t)dest; }
    }
    if (replacement < 0) return 0;
    *target = replacement;
    return 1;
}

int w1_launch_demo_assaults(W1SavedGame *g,W1ComputerContext *ai,const W1CityPlanning *plan,uint32_t *rng)
{
    W1Production *w = &g->production;
    int side = w->player, difficulty = g->difficulty[side];
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        if (plan->orders[i] != 5) continue;
        W1ProductionCity *c = &w->cities[i];
        int16_t target = c->ai_target_city;
        int air_raid = difficulty == 3 && ai->movement[c->preferred_units[1]] == 5 &&
                       w1_choose_flying_target(g,ai,(int16_t)i,&target,rng);
        if (difficulty > 1) w1_redirect_demo_assault(g,ai,&target,rng);
        for (int j = w->high_water - 1; j >= 0; --j) {
            W1Army *u = &w->armies[j];
            if (u->owner != side || u->x != c->x || u->y != c->y) continue;
            if (air_raid && u->type != 15 && w1_dice(rng,1,3,-1)) u->secondary_flags |= 4;
            u->destination_x = target;
        }
        int owner = w->cities[target].owner;
        int clear = difficulty < 2 || g->player_records[side].gold < 50 || owner == side || owner == 15 ||
                    (g->surrender_offered && difficulty == 3 && !g->diplomacy.human[owner]);
        if (!clear) {
            int vectors = 0, attacks = 0;
            for (int j = W1_CITY_COUNT - 1; j >= 0; --j) {
                const W1ProductionCity *other = &w->cities[j];
                if (other->vector_x == c->x && other->vector_y == c->y) ++vectors;
                else if (other->ai_target_city == c->ai_target_city) ++attacks;
            }
            clear = attacks*4 + vectors < w1_dice(rng,1,10,0);
        }
        if (clear) {
            ai->orders[i] = c->ai_target_city = -1;
            for (int j = W1_CITY_COUNT - 1; j >= 0; --j) {
                W1ProductionCity *other = &w->cities[j];
                if (other->vector_x == c->x && other->vector_y == c->y) other->vector_enabled = 0;
            }
        }
    }
    return 1;
}

static int is_razed(const W1ComputerContext *ai,int city)
{
    return w1_is_city_razed(&ai->cities[city],ai->ai.tiles,ai->ai.terrain_classes);
}

static void choose_flying_staging_city(W1SavedGame *g,W1ComputerContext *ai,W1CityPlanning *plan,
                                       int enhanced,uint32_t *rng)
{
    W1Production *w = &g->production;
    int side = w->player, target = -1, best = -1, airfields = 0;
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        const W1ProductionCity *c = &w->cities[i];
        if (c->owner == g->diplomacy.war_target[side]) {
            int score = w1_dice(rng,1,100,0);
            if (best < score) { best = score; target = i; }
        } else if (c->owner == side && plan->orders[i] == 2 &&
                  (ai->movement[c->preferred_units[1]] == 5 || ai->movement[c->alternate_assault_unit] == 5))
            ++airfields;
    }
    if (airfields < 2 || target == -1) return;
    int source = -1;
    best = 10000;
    const W1ProductionCity *enemy = &w->cities[target];
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        const W1ProductionCity *c = &w->cities[i];
        if (c->owner != side || plan->orders[i] != 2 ||
            (ai->movement[c->preferred_units[1]] != 5 && ai->movement[c->alternate_assault_unit] != 5)) continue;
        int score = w1_lords_distance(c->x,c->y,enemy->x,enemy->y);
        if (best > score) { best = score; source = i; }
    }
    if (source == -1) return;
    W1ProductionCity *c = &w->cities[source];
    if (ai->movement[c->preferred_units[1]] != 5) swap_assault_units(c);
    ai->orders[source] = c->ai_target_city = (int16_t)target;
    queue_assault_unit(g,(int16_t)source,-1,-1,enhanced);
    plan->orders[source] = 4;
}

static int defense_score(const W1SavedGame *g,const W1ComputerContext *ai,int city,int bias)
{
    int side = g->production.player, owner = g->production.cities[city].owner;
    int score = garrison(ai,city) + bias;
    if (owner == g->diplomacy.war_target[side]) score -= 20;
    if (g->difficulty[side] > 1 && owner != 15 && g->diplomacy.human[owner] == 1)
        score -= g->surrender_offered ? 1000 : 10;
    return score;
}

int w1_find_demo_frontier_assault(W1SavedGame *g,W1ComputerContext *ai,W1CityPlanning *plan,
                                  const W1OffensiveSearch *search,int16_t *source,int16_t *target,
                                  int choose_opponent,int enhanced,uint32_t *rng)
{
    W1Production *w = &g->production;
    int side = w->player, difficulty = g->difficulty[side];
    if (choose_opponent) w1_choose_war_opponent(W1_DEMO_102,g,(int16_t)side,rng);
    int rival = g->diplomacy.war_target[side];
    if (rival == -1) return 0;
    if (difficulty > 1) choose_flying_staging_city(g,ai,plan,enhanced,rng);
    int idle = 0, attacking_rival = 0;
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        W1ProductionCity *c = &w->cities[i];
        if (c->owner != side) continue;
        int old = c->ai_target_city;
        if (old != -1) {
            int best = defense_score(g,ai,old,0) + (is_razed(ai,old) ? 100 : 0);
            int16_t neighbors[W1_CITY_LINKS], n;
            w1_list_city_neighbors(ai->ai.city_links[i],neighbors,&n);
            for (int j = n - 1; j >= 0; --j) {
                int candidate = neighbors[j];
                if (w->cities[candidate].owner == side || candidate == old || is_razed(ai,candidate)) continue;
                int score = defense_score(g,ai,candidate,10);
                if (score < best) { best = score; ai->orders[i] = c->ai_target_city = (int16_t)candidate; }
            }
        }
        if (plan->orders[i] == 2) ++idle;
        if ((plan->orders[i] == 4 || plan->orders[i] == 5) && c->ai_target_city >= 0 &&
            w->cities[c->ai_target_city].owner == rival) attacking_rival = 1;
    }
    int16_t priorities[W1_CITY_COUNT];
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        int order = plan->orders[i];
        priorities[i] = w->cities[i].owner == side && (order == 2 || order == 1 || (order == 3 && idle > 5)) ? -2 : -1;
    }
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        if (priorities[i] != -2) continue;
        int16_t neighbors[W1_CITY_LINKS], n;
        w1_list_city_neighbors(ai->ai.city_links[i],neighbors,&n);
        for (int j = n - 1; j >= 0; --j)
            if (w->cities[neighbors[j]].owner != side) priorities[neighbors[j]] = 0;
    }
    *source = *target = -1;
    int best = 0;
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        if (priorities[i]) continue;
        const W1ProductionCity *c = &w->cities[i];
        int owner = c->owner, human = owner == 15 ? g->difficulty[7] : g->diplomacy.human[owner];
        int score = w1_dice(rng,1,3,-1);
        if (w1_lords_distance(c->x,c->y,g->player_records[side].capital_x,g->player_records[side].capital_y) < 10)
            score += 6;
        if (w1_lords_distance(c->x,c->y,g->player_records[rival].capital_x,g->player_records[rival].capital_y) < 10)
            score += 4;
        if (owner == rival) score += 10;
        if (g->surrender_offered && human == 1) score += 100;
        if (is_razed(ai,i)) score -= 10;
        int16_t neighbors[W1_CITY_LINKS], n;
        w1_list_city_neighbors(ai->ai.city_links[i],neighbors,&n);
        for (int j = n - 1; j >= 0; --j) {
            int neighbor = w->cities[neighbors[j]].owner;
            if (neighbor == side) score += 2;
            if (neighbor == rival) ++score;
        }
        int hostility = owner != 15 ? g->diplomacy.hostility[side][owner] :
                        side < 7 ? g->diplomacy.hostility[side+1][7] : search->last_side_neutral_hostility;
        if ((owner == 15 ? w->upkeep[7] : g->city_counts[owner]) < 4) hostility += 6;
        if (difficulty == 3 && human == 1) hostility += 6;
        priorities[i] = (int16_t)score;
        if ((!attacking_rival || owner == rival || 12 - hostility < score) && best < score) {
            best = score; *target = (int16_t)i;
        }
    }
    if (*target == -1) return 0;
    const W1ProductionCity *enemy = &w->cities[*target];
    best = 0;
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        if (priorities[i] != -2) continue;
        int16_t neighbors[W1_CITY_LINKS], n;
        w1_list_city_neighbors(ai->ai.city_links[i],neighbors,&n);
        for (int j = n - 1; j >= 0; --j) {
            if (*target != neighbors[j]) continue;
            int distance = w1_lords_distance(enemy->x,enemy->y,w->cities[i].x,w->cities[i].y);
            int score = distance + w1_dice(rng,1,8,0);
            if (score > best) { best = score; *source = (int16_t)i; }
        }
    }
    if (*source == -1) return 0;
    if (!is_razed(ai,*target)) return 1;
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        const W1ProductionCity *c = &w->cities[i];
        if (c->owner != side && !is_razed(ai,i) && w1_lords_distance(enemy->x,enemy->y,c->x,c->y) < 15) return 1;
    }
    return 0;
}
