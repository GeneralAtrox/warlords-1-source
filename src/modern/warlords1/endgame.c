#include "endgame.h"
#include <string.h>

static int32_t signed_low_word(int32_t n)
{
    uint16_t word = (uint16_t)n;
    return word <= INT16_MAX ? (int32_t)word : (int32_t)word - 65536L;
}

void w1_winning_scores(const W1SavedGame *game, int16_t scores[8])
{
    for (int side = 0; side < 8; ++side) {
        if (!game->alive[side]) {
            scores[side] = 0;
            continue;
        }
        int32_t total = signed_low_word((int32_t)game->player_records[side].gold + game->production.upkeep[side]);
        total += (int32_t)game->income[side] * 5;
        for (int i = 0; i < W1_CITY_COUNT; ++i) {
            const W1ProductionCity *city = &game->production.cities[i];
            if (city->owner == side)
                total += signed_low_word((int32_t)city->defense * city->income);
        }
        int32_t score = total / 30;
        scores[side] = (int16_t)(score < 1 ? 1 : score > 500 ? 500 : score);
    }
}

void w1_count_owned_cities(W1SavedGame *g)
{
    memset(g->city_counts, 0, sizeof g->city_counts);
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        int side = g->production.cities[i].owner;
        if ((unsigned)side < 8) ++g->city_counts[side];
    }
}

void w1_start_no_quarter_war(W1SavedGame *g, uint32_t *rng)
{
    for (int side = 0; side < 8; ++side) {
        if (!g->alive[side]) continue;
        for (int rival = 0; rival < 8; ++rival) {
            if (!g->alive[rival]) continue;
            if (g->diplomacy.human[rival] == 1) {
                g->diplomacy.hostility[side][rival] = w1_dice(rng, 1, 1000, 100);
                g->diplomacy.war_target[side] = g->production.player;
            } else {
                g->diplomacy.hostility[side][rival] = 0;
            }
        }
    }
}

int w1_finish_war_round(W1Edition edition, W1SavedGame *g, W1WarEnding *end)
{
    W1Production *w = &g->production;
    int human_slots = 0, humans = 0, computers = 0, survivors = 0, winner = -1;
    w1_count_owned_cities(g);
    end->round_notice = W1_WAR_ONGOING;
    end->eliminated = end->eliminated_humans = 0;
    for (int side = 0; side < 8; ++side) {
        if (g->alive[side] && !g->city_counts[side]) {
            for (int j = w->high_water-1; j >= 0; --j) {
                W1Army *u = &w->armies[j];
                if (u->owner != side) continue;
                if (u->type == 15)
                    w1_drop_fallen_hero_items(&g->inventory,w->armies,w->high_water,u,u->x,u->y);
                w1_release_army_slot(u,w->upkeep);
            }
            w1_present_turn_event(end, g->diplomacy.human[side] == 1 ? W1_EVENT_HUMAN_ELIMINATED :
                                  end->timed_eliminations ? W1_EVENT_SIDE_ELIMINATED_TIMED :
                                  W1_EVENT_SIDE_ELIMINATED, side);
            g->alive[side] = g->player_records[side].gold = 0;
            end->eliminated |= (uint8_t)(1U << side);
            if (g->diplomacy.human[side] == 1) end->eliminated_humans |= (uint8_t)(1U << side);
        }
        if (g->alive[side]) ++survivors;
        if (g->diplomacy.human[side] == 1) {
            ++human_slots;
            if (g->alive[side]) {
                ++humans;
                winner = side;
            }
        } else if (g->alive[side] && g->diplomacy.human[side] == 0) ++computers;
    }
    if (!survivors) {
        /* The original then exits to DOS (1260:033c). */
        w1_present_turn_event(end, W1_EVENT_NO_SURVIVORS, -1);
        end->round_notice = end->outcome = W1_NO_SURVIVORS;
        end->winner = -1;
        return 0;
    }
    if (!humans && human_slots) {
        g->war_over = 1;
        end->round_notice = end->outcome = W1_HUMANS_DEFEATED;
        end->winner = -1;
        w1_present_turn_event(end, W1_EVENT_HUMANS_DEFEATED, -1);
        if (edition == W1_DEMO_102) {
            for (int i = 0; i < 8; ++i) g->diplomacy.human[i] = 1;
        } else if (!end->observe_computers) {
            /* 1698:0002 toggles the Observe option (ds:2086) only when it is off. */
            end->observe_computers = 1;
            w1_present_turn_event(end, W1_EVENT_OBSERVE_ON, -1);
        }
    } else if (!g->war_over && humans == 1 && !computers) {
        g->war_over = 1;
        end->round_notice = end->outcome = W1_WAR_WON;
        end->winner = (int16_t)winner;
        w1_present_turn_event(end, W1_EVENT_WAR_WON, winner);
    }
    return 1;
}
