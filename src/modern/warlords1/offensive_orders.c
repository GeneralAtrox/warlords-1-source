#include "offensive_orders.h"
#include "warlords1.h"

int w1_measure_city_lead(const W1SavedGame *g, int16_t *leader)
{
    int first = -1, next = -1;
    *leader = -1;
    for (int i = 7; i >= 0; --i)
        if (first < g->city_counts[i]) { first = g->city_counts[i]; *leader = (int16_t)i; }
    for (int i = 7; i >= 0; --i)
        if (*leader != i && next < g->city_counts[i]) next = g->city_counts[i];
    if (first < 0 || next < 0) return 0;
    int lead = first - next;
    if (g->difficulty[g->production.player] != 3 || g->diplomacy.human[*leader] != 1) lead -= 5;
    return lead < 0 ? 0 : lead;
}

int w1_choose_war_opponent(W1Edition edition, W1SavedGame *g, int16_t side, uint32_t *rng)
{
    int retail = edition == W1_RETAIL_210, difficulty = g->difficulty[g->production.player];
    W1Diplomacy *dip = &g->diplomacy;
    int old = dip->war_target[side];
    int16_t *target = &dip->war_target[side], *hostility = dip->hostility[side];
    if (old >= 0 && !g->alive[old]) {
        if (retail && difficulty == 3)
            for (int j = 7; j >= 0; --j)
                if (g->alive[j] && dip->human[j] == 1) hostility[j] += 5;
        *target = -1;
    }
    int16_t leader = -1;
    int lead = 0;
    if (retail) {
        lead = w1_measure_city_lead(g,&leader);
        if (leader != side && lead > 4 && difficulty == 3)
            for (int i = 7; i >= 0; --i)
                if (i != leader && hostility[i] > 10 && dip->human[i] != 1) --hostility[i];
    } else {
        int top = -1;
        for (int i = 7; i >= 0; --i)
            if (i != g->production.player && top < g->city_counts[i]) { top = g->city_counts[i]; leader = (int16_t)i; }
        if (*target == -1 || (difficulty > 1 && leader >= 0 && dip->human[leader] == 1 &&
            g->city_counts[leader] > 15 && w1_dice(rng,1,8,0) == 1))
            for (int i = 7; i >= 0; --i) hostility[i] += g->city_counts[i]/6 - 1;
    }
    int16_t score[8], best = 0;
    for (int i = 7; i >= 0; --i) {
        score[i] = -1000;
        if (g->alive[i] && i != side) {
            score[i] = hostility[i];
            if (*target == i || dip->war_target[i] == side) score[i] += 3;
            if (retail && i == leader) score[i] += (int16_t)lead;
            if (g->city_counts[side] > 40 && hostility[i] < 5) hostility[i] = 5;
        }
        if (best < score[i]) best = score[i];
    }
    if (best) {
        int high_roll = -1;
        for (int i = 7; i >= 0; --i) {
            if (score[i] != best) continue;
            int roll = w1_dice(rng,1,10,0);
            if (high_roll < roll) { high_roll = roll; *target = (int16_t)i; }
        }
    }
    if (retail && g->difficulty[side] == 3 && *target >= 0 && dip->human[*target] == 1) {
        for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
            W1ProductionCity *c = &g->production.cities[i];
            if (c->owner == side || c->reserved82 == side) c->reserved82 = 15;
        }
    }
    if (*target == -1 || !g->alive[*target] || !g->city_counts[*target]) { *target = -1; return 0; }
    return *target != old;
}

void w1_choose_assault_unit(W1SavedGame *g,const W1ComputerContext *ai,int16_t city,int16_t preference)
{
    W1ProductionCity *c = &g->production.cities[city];
    /* For an island source, DOS seeks its own slot in the target's links
     * AND requires the island flag of that same source to be zero. */
    if (c->preferred_units[0] && c->ai_target_city != -1) preference = 9;
    int unit = -1;
    uint8_t best = 100, strongest = 0, cheapest = 0;
    for (int j = 9; j >= 0; --j) {
        if (!c->available[j] || ai->movement[j] == 3 ||
            (preference != -1 && ai->movement[j] != ai->movement[preference])) continue;
        uint16_t score = (uint16_t)(10 - c->strength[j] + c->build_time[j]);
        uint8_t strength = (uint8_t)c->strength[j], cost = (uint8_t)c->cost[j];
        if (score < best || (score == best && (strongest < strength || (strongest == strength && cost < cheapest)))) {
            best = (uint8_t)score; strongest = strength; cheapest = cost; unit = j;
        }
    }
    if (unit >= 0) c->preferred_units[1] = (int16_t)unit;
    else if (c->preferred_units[0]) c->ai_target_city = -1;
    else c->preferred_units[1] = 2;
}

void w1_start_city_assault(W1SavedGame *g,W1ComputerContext *ai,W1CityPlanning *plan,int16_t city,int16_t enemy)
{
    W1ProductionCity *c = &g->production.cities[city];
    c->ai_target_city = enemy;
    plan->orders[city] = 5;
    w1_choose_assault_unit(g,ai,city,-1);
    ai->orders[city] = c->ai_target_city;
}

int w1_assign_flying_assault(W1SavedGame *g,W1ComputerContext *ai,W1CityPlanning *plan,uint32_t *rng)
{
    W1Production *w = &g->production;
    int enemy = -1, highest = -1;
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        if (w->cities[i].owner != g->diplomacy.war_target[w->player]) continue;
        int roll = w1_dice(rng,1,100,0);
        if (roll > highest) { highest = roll; enemy = i; }
    }
    if (enemy == -1) return 0;
    const W1ProductionCity *target = &w->cities[enemy];
    int source = -1, nearest = 1000;
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        const W1ProductionCity *c = &w->cities[i];
        if (c->owner != w->player) continue;
        /* Retail 24ef:181e tests the target word against -1, not its sign. */
        if (c->ai_target_city != -1 && ai->movement[c->preferred_units[1]] == 5) return 0;
        if (c->ai_target_city != -1 || c->preferred_units[2] <= 2 || (!c->available[8] && !c->available[9])) continue;
        int16_t neighbors[W1_CITY_LINKS], n;
        w1_list_city_neighbors(ai->ai.city_links[i],neighbors,&n);
        int friendly = 1;
        for (int j = 0; j < n; ++j) {
            int owner = w->cities[neighbors[j]].owner;
            if (owner != w->player && owner != 15) { friendly = 0; break; }
        }
        if (friendly) {
            int dist = w1_lords_distance(target->x,target->y,c->x,c->y);
            if (dist < nearest) { nearest = dist; source = i; }
        }
    }
    if (source < 0) return 0;
    w->cities[source].ai_target_city = (int16_t)enemy;
    w1_choose_assault_unit(g,ai,(int16_t)source,9);
    ai->orders[source] = w->cities[source].ai_target_city;
    plan->orders[source] = 5;
    return 1;
}

static int neighbor_hostility(const W1SavedGame *g,int side,int owner,const W1OffensiveSearch *search)
{
    if (owner != 15) return g->diplomacy.hostility[side][owner];
    if (side < 7) return g->diplomacy.hostility[side+1][7];
    return search->last_side_neutral_hostility;
}

int16_t w1_score_enemy_cities(const W1SavedGame *g,const W1ComputerContext *ai,W1OffensiveSearch *search,
                              int attacks_on_opponent,int other_side,uint32_t *rng)
{
    const W1Production *w = &g->production;
    int side = w->player, rival = g->diplomacy.war_target[side];
    int best = 0;
    int16_t target = -1;
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        const W1ProductionCity *c = &w->cities[i];
        if (search->priorities[i] || c->owner == 15) continue;
        int score = w1_dice(rng,1,20,0);
        if (c->owner == rival) score += 60;
        else if (c->reserved82 == side || c->owner == other_side) score += 40;
        else if (!attacks_on_opponent && g->diplomacy.hostility[side][c->owner] > 4) score += 20;
        int16_t neighbors[W1_CITY_LINKS], n;
        w1_list_city_neighbors(ai->ai.city_links[i],neighbors,&n);
        for (int j = n - 1; j >= 0; --j) {
            const W1ProductionCity *neighbor = &w->cities[neighbors[j]];
            if (neighbor->owner == rival) score += 10;
            else if (neighbor->reserved82 == side) score += 7;
            else if (!attacks_on_opponent && neighbor_hostility(g,side,neighbor->owner,search) > 4) score += 5;
        }
        search->priorities[i] = (int16_t)score;
        if (score > 25 && score > best) { best = score; target = (int16_t)i; }
    }
    return target;
}

int w1_find_frontier_assault(W1SavedGame *g,W1ComputerContext *ai,W1CityPlanning *plan,W1OffensiveSearch *search,
                             int16_t *source,int16_t *target,uint32_t *rng)
{
    W1Production *w = &g->production;
    int side = w->player;
    if (w1_choose_war_opponent(W1_RETAIL_210,g,(int16_t)side,rng) && search->announce_war)
        search->announce_war(search->announce_context,side,g->diplomacy.war_target[side]);
    int rival = g->diplomacy.war_target[side];
    if (rival == -1) return 0;
    w1_assign_flying_assault(g,ai,plan,rng);
    int attacks = 0, attacks_on_opponent = 0, available = 0;
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        const W1ProductionCity *c = &w->cities[i];
        if (c->owner != side) continue;
        if (plan->orders[i] == 3) ++available;
        if (plan->orders[i] == 5 || plan->orders[i] == 6) {
            ++attacks;
            /* When choosing an island unit cleared the target, DOS reads
             * city[-1].owner, a character in a constant message preceding the table. */
            if (c->ai_target_city >= 0 && w->cities[c->ai_target_city].owner == rival) ++attacks_on_opponent;
        }
    }
    int16_t leader;
    int lead = w1_measure_city_lead(g,&leader), alternative = -1, best = 0;
    if ((g->city_counts[side] > 20 && g->city_counts[rival] < 5) || (!attacks_on_opponent && g->city_counts[rival] < 6)) {
        for (int i = 7; i >= 0; --i) {
            if (i == side || i == rival || !g->alive[i]) continue;
            int score = g->diplomacy.hostility[side][i] + w1_dice(rng,1,2,0) + (i == leader ? lead : 0);
            if (best < score) { best = score; if (!attacks || score > 5) alternative = i; }
        }
    }
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        int order = plan->orders[i];
        search->priorities[i] = w->cities[i].owner == side &&
            (order == 3 || order == 2 || (order == 4 && available > 5)) ? -2 : -1;
    }
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        if (search->priorities[i] != -2) continue;
        int16_t neighbors[W1_CITY_LINKS], n;
        w1_list_city_neighbors(ai->ai.city_links[i],neighbors,&n);
        for (int j = n - 1; j >= 0; --j) {
            int owner = w->cities[neighbors[j]].owner;
            if (owner != side && owner != 15) search->priorities[neighbors[j]] = 0;
        }
    }
    *source = -1;
    *target = w1_score_enemy_cities(g,ai,search,attacks_on_opponent,alternative,rng);
    if (*target == -1) return 0;
    best = 0;
    const W1ProductionCity *enemy = &w->cities[*target];
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        if (search->priorities[i] != -2) continue;
        int16_t neighbors[W1_CITY_LINKS], n;
        w1_list_city_neighbors(ai->ai.city_links[i],neighbors,&n);
        for (int j = n - 1; j >= 0; --j) {
            if (neighbors[j] != *target) continue;
            const W1ProductionCity *c = &w->cities[i];
            int score = w1_lords_distance(enemy->x,enemy->y,c->x,c->y) + w1_dice(rng,1,4,0);
            if (best < score) { best = score; *source = (int16_t)i; }
        }
    }
    return *source != -1;
}

int w1_choose_flying_target(const W1SavedGame *g,const W1ComputerContext *ai,int16_t origin,int16_t *target,
                            uint32_t *rng)
{
    const W1Production *w = &g->production;
    const W1ProductionCity *from = &w->cities[origin], *to = &w->cities[*target];
    if (w1_lords_distance(from->x,from->y,to->x,to->y) > 40) return 0;
    int rival = -1, best = 0;
    for (int i = 7; i >= 0; --i) {
        if (i == w->player) continue;
        int score = g->city_counts[i] + (i == g->diplomacy.war_target[w->player] ? 10 : 0) +
                    (g->diplomacy.human[i] == 1 ? 10 : 0);
        if (best < score) { best = score; rival = i; }
    }
    if (rival == -1) return 0;
    best = -1;
    int enemy = -1;
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        const W1ProductionCity *c = &w->cities[i];
        if (c->owner != rival) continue;
        int16_t neighbors[W1_CITY_LINKS], n;
        w1_list_city_neighbors(ai->ai.city_links[i],neighbors,&n);
        int friendly = 1;
        for (int j = 0; j < n; ++j) {
            int owner = w->cities[neighbors[j]].owner;
            if (owner != rival && owner != 15) { friendly = 0; break; }
        }
        if (!friendly) continue;
        int count = 0;
        for (int j = w->high_water - 1; j >= 0; --j) {
            const W1Army *u = &w->armies[j];
            if (u->owner == rival && u->x >= c->x && u->x <= c->x+1 && u->y >= c->y && u->y <= c->y+1) ++count;
        }
        int score = w1_dice(rng,1,3,0) - count + n + 32;
        if (best < score) { best = score; enemy = i; }
    }
    if (enemy == -1) return 0;
    *target = (int16_t)enemy;
    return 1;
}

void w1_launch_ready_assaults(W1SavedGame *g,W1ComputerContext *ai,W1CityPlanning *plan,uint32_t *rng)
{
    W1Production *w = &g->production;
    int side = w->player, difficulty = g->difficulty[side];
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        if (plan->orders[i] != 6) continue;
        W1ProductionCity *c = &w->cities[i];
        int16_t target = c->ai_target_city;
        if (difficulty == 3 && ai->movement[c->preferred_units[1]] == 5)
            w1_choose_flying_target(g,ai,(int16_t)i,&target,rng);
        for (int j = w->high_water - 1; j >= 0; --j) {
            W1Army *u = &w->armies[j];
            if (u->owner == side && u->x == c->x && u->y == c->y) {
                u->flags &= (uint8_t)~0x40;
                u->destination_x = target;
                u->destination_y = (int16_t)i;
            }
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
            if (difficulty == 3) clear = vectors <= g->player_records[side].reserved10[3];
            else clear = attacks*4 + vectors < w1_dice(rng,1,10,0);
        }
        /* Retail 27ed:1438 releases the city's standing order after the
         * assembled units have received their individual destinations. */
        if (clear) ai->orders[i] = c->ai_target_city = -1;
    }
}
