#include "army_dispatch.h"
#include "army_commands.h"
#include "warlords1.h"
#include "scenario_extensions.h"
#include <string.h>

int w1_read_march_rules(FILE *file, W1MarchRules *rules)
{
    int result = w1_read_scenario_extension(file,"W1MARCH1",rules->guardian_strength,sizeof rules->guardian_strength);
    rules->have_opening = (int16_t)w1_read_scenario_extension(file,"W1HRSORD",&rules->opening,sizeof rules->opening);
    return rules->have_opening < 0 ? -1 : result;
}

static int16_t select_march_city(W1Edition edition, const W1DemoHeroAI *ai, const W1ArmyMarch *m, int16_t side,
                                 int16_t mode, int fly, int16_t x, int16_t y, int16_t *city)
{
    if (m->callees && m->callees->select_city)
        return (int16_t)m->callees->select_city(m->callees->context, side, mode, (int16_t)fly, x, y, city);
    return w1_select_ai_city(edition, ai, side, mode, fly, x, y, city);
}

int w1_select_next_march(W1Edition edition, W1SavedGame *g, const W1DemoHeroAI *ai, W1ArmyMarch *m)
{
    W1Production *w = &g->production;
    W1Selection *s = &m->selected;
    do {
        memset(s->slot, 0, sizeof s->slot);
        s->leader = m->hero = NULL;
        m->count = 0;
        m->current_order = -1;
        m->special_group = 1;
        for (int i = w->high_water-1; i >= 0; --i) {
            W1Army *a = &w->armies[i];
            if (a->owner != w->player || a->x == -1) continue;
            if (edition == W1_RETAIL_210 && a->destination_x == -1 && a->type < 10 &&
                ai->terrain_classes[w->tiles[(long)a->y * W1_MAP_WIDTH + a->x] & 127u] != 10 &&
                select_march_city(edition, ai, m, w->player, 1, 0, a->x, a->y, &m->last_city))
                a->destination_x = m->last_city;
            if (a->destination_x == -1 || (a->flags & 0x40u) ||
                (edition == W1_DEMO_102 ? a->moves < 6 : !m->second_pass && (m->first_pass_flags & 0x20u)))
                continue;
            if (!s->leader) {
                s->leader = a;
                m->current_order = a->destination_x;
                m->previous_order = a->destination_y;
            } else if (a->destination_x != m->current_order || a->x != s->leader->x || a->y != s->leader->y)
                continue;
            s->slot[m->count++] = a;
            if (a->type == 15) m->hero = a;
            if (a->type < 10 && (edition == W1_DEMO_102 || ai->map->movement_classes[a->type] != 5))
                m->special_group = 0;
            if (m->count == 8) break;
        }
        if (s->leader) {
            g->selected_army_offset = (uint16_t)((s->leader-w->armies)*sizeof(W1Army));
            return 1;
        }
        g->selected_army_offset = 0;
        if (edition == W1_DEMO_102 || m->second_pass) return 0;
        m->second_pass = 1;
    } while (1);
}

int w1_redirect_demo_march(W1SavedGame *g, const W1DemoHeroAI *ai, W1ArmyMarch *m)
{
    int id = m->current_order;
    if ((unsigned)id >= W1_CITY_COUNT) return 0;
    const W1City *city = &ai->map->cities[id];
    if (!w1_is_city_razed(city, ai->tiles, ai->terrain_classes) &&
        (m->special_group || city->owner != g->production.player)) return 0;
    int fly = 0, walk = 0;
    for (int i = 0; i < m->count; ++i) {
        W1Army *a = m->selected.slot[i];
        if (a->type == 15) continue;
        if (ai->map->movement_classes[a->type] == 5) fly = 1;
        else walk = 1;
    }
    int16_t target = -1;
    select_march_city(W1_DEMO_102, ai, m, g->production.player, 0, fly && !walk, city->x, city->y, &target);
    for (int i = 0; i < m->count; ++i) {
        W1Army *a = m->selected.slot[i];
        if (target != -1 || a->type == 15) a->destination_x = target;
        else w1_release_army_slot(a, g->production.upkeep);
    }
    return target == -1;
}

static int16_t read_word(const uint8_t *segment, uint16_t offset)
{
    return (int16_t)(segment[offset] | (uint16_t)segment[(uint16_t)(offset+1)] << 8);
}

static int read_order_city(const W1DemoHeroAI *ai, const W1Production *world, int id,
                           const uint8_t *data, W1City *city)
{
    if ((unsigned)id < W1_CITY_COUNT) {
        *city = ai->map->cities[id];
        return 1;
    }
    uint16_t base = (uint16_t)(0x4632u + (uint16_t)id * 100u);
    if (!data) {
        /* Some ruin destinations land in the live production serial table.
         * All three fields must be in that table before rebasing the read. */
        if (base < 0x6cc0u || base - 0x6cc0u > sizeof(world->serials) - 26u) return 0;
        data = (const uint8_t *)world->serials;
        base -= 0x6cc0u;
    }
    city->x = read_word(data, base);
    city->y = read_word(data, (uint16_t)(base+2));
    city->owner = data[(uint16_t)(base+25)];
    return 1;
}

int w1_redirect_retail_march(W1SavedGame *g, const W1DemoHeroAI *ai, W1ArmyMarch *m,
                             const uint8_t *data)
{
    W1Army *leader = m->selected.leader;
    int side = g->production.player, goal = m->current_order, prior = m->previous_order;
    if (ai->terrain_classes[g->production.tiles[(long)leader->y * W1_MAP_WIDTH + leader->x] & 127u] == 10)
        return 0;
    int anchor = prior == -1 ? goal : prior;
    W1City home, target;
    /* With no previous city, the out-of-table special and item orders either
     * remain untouched or get copied back to every member of this same-order group. */
    if (prior == -1 && (unsigned)goal >= W1_CITY_COUNT) return 0;
    if (!read_order_city(ai, &g->production, anchor, data, &home)) return -1;
    int chosen = -1;
    if (home.owner != 15 && home.owner != side) {
        if (goal == anchor) return 0;
        if (!read_order_city(ai, &g->production, goal, data, &target)) return -1;
        if (w1_lords_distance(home.x, home.y, leader->x, leader->y) <
            w1_lords_distance(target.x, target.y, leader->x, leader->y)) chosen = anchor;
    }
    if (chosen == -1) {
        if ((unsigned)goal >= W1_CITY_COUNT) return 0;
        const W1City *city = &ai->map->cities[goal];
        if (!w1_is_city_razed(city, ai->tiles, ai->terrain_classes) &&
            (m->special_group || city->owner != side)) return 0;
        if (home.owner != 15 && home.owner != side) chosen = anchor;
        else {
            if ((unsigned)anchor >= W1_CITY_COUNT) return -1;
            int16_t neighbors[W1_CITY_LINKS+1], count;
            w1_list_city_neighbors(ai->city_links[anchor], neighbors, &count);
            neighbors[count++] = (int16_t)anchor;
            int best = 0;
            for (int i = count-1; i >= 0; --i) {
                int id = neighbors[i];
                W1ProductionCity *c = &g->production.cities[id];
                int score = 200 - w1_lords_distance(leader->x, leader->y, c->x, c->y);
                if (c->reserved82 == side) score += 5;
                if (c->owner == side) score += c->ai_target_city == -1 ? 5 : 15;
                else if (c->owner == g->diplomacy.war_target[side]) score += 20;
                else if (c->owner == 15) score = 0;
                if (score > best) { best = score; chosen = id; }
            }
        }
    }
    for (int i = 0; i < m->count; ++i) {
        W1Army *a = m->selected.slot[i];
        if (chosen != -1 || a->type == 15) a->destination_x = (int16_t)chosen;
        else w1_release_army_slot(a, g->production.upkeep);
    }
    return chosen == -1;
}

int w1_retail_march_order_expired(const W1SavedGame *g, const W1DemoHeroAI *ai, int16_t order,
                                 const W1DemoOrderMemory *memory)
{
    if (order <= 80) return 0;
    const uint8_t *data = memory ? memory->data_segment : NULL;
    if (order >= 200) {
        int state;
        if (order < 200+W1_MAGIC_ITEMS) state = g->inventory.items[order-200].location;
        else {
            if (!data) return -1;
            state = data[(uint16_t)(0xa24u + (uint16_t)order * 30u)];
        }
        if (state != W1_ITEM_ON_GROUND) return 1;
    }
    int id = order-100;
    if ((unsigned)id < W1_RUIN_COUNT) return ai->exploration->ruins[id].explored ||
        (id == 1 && g->seer_used) || (id == 7 && g->oracle_used);
    return w1_order_alias_explored(W1_RETAIL_210, order, memory, g->production.tiles,
                                   g->production.armies, g->production.high_water);
}

const char *w1_toggle_observe(int16_t *enabled)
{
    *enabled = !*enabled;
    return *enabled ? " Observe Off" : " Observe On ";
}

typedef struct {
    W1BattleState *war;
    W1MarchState *state;
} W1MarchDisplay;

static void show_marching_stack(void *context)
{
    W1MarchDisplay *display = context;
    W1BattleState *war = display->war;
    const W1Army *leader = war->selection->leader;
    /* 1A12:0B9A centres on the stack and redraws; with the stack gone (a lost neutral assault,
     * a hero killed at a ruin) 3257:04C6 and 1D88:1803 redraw at the current view (1A12:0214). */
    if (leader && leader->owner != -1) w1_center_selected_army(&war->game->view, leader);
    if (display->state->present_move) display->state->present_move(display->state->display);
}

int w1_run_ai_marches(W1Edition edition, W1SavedGame *g, const W1HeroRules *heroes, const int16_t *guardian_strength,
                        W1ComputerContext *context, const W1ComputerRules *rules,
                        const W1PlayerRules *p, W1MarchState *state,
                        const W1DemoOrderMemory *memory, uint32_t *rng)
{
    if (!w1_city_ai_indices_valid(edition,g)) return -1;
    W1ArmyMarch *m = &state->march;
    /* Demo 1fb6:35c7 passes a word local to this sweep back into the city selector. */
    int16_t demo_followup_city = state->last_followup_city;
    int16_t *followup_city = edition == W1_DEMO_102 ? &demo_followup_city : &state->last_followup_city;
    W1Selection *s = &m->selected;
    W1BattleRules combat;
    combat.terrain_classes = p->terrain;
    combat.movement_classes = context->movement;
    combat.hero_bonus = context->bonuses + 11;
    combat.defense_bonus = context->bonuses;
    combat.unit_terrain = p->unit_terrain;
    combat.side_terrain = p->side_terrain;
    combat.city_links = p->city_links;
    W1BattleState war = {0};
    war.edition = edition;
    war.game = g;
    war.selection = s;
    war.rules = &combat;
    war.present_message = state->present_message;
    war.present_ai_combat = state->present_combat;
    war.display = state->display;
    war.retail_city_priorities = state->retail_city_priorities;
    W1SiteSearch search;
    search.ai_cities = &context->ai;
    search.guardian_strengths = guardian_strength;
    search.ally_templates = heroes->templates;
    search.initial_ally_city = state->initial_ally_city;
    W1PathMap path;
    path.edition = edition;
    path.tiles = g->production.tiles;
    path.terrain_classes = p->terrain;
    path.movement_costs = g->group_costs;
    path.rng = rng;
    path.player = g->production.player;
    path.allow_water_destination = 0;
    W1MarchDisplay display;
    display.war = &war;
    display.state = state;
    W1ShowMove show = state->observe_all || (edition == W1_RETAIL_210 && g->observe[path.player]) ?
        show_marching_stack : NULL;
    m->second_pass = 0;
    for (;;) {
        w1_refresh_computer_context(context, rules, p, g);
        if (!w1_select_next_march(edition, g, &context->ai, m)) return 1;
        int redirect = edition == W1_DEMO_102 ? w1_redirect_demo_march(g, &context->ai, m) :
            w1_redirect_retail_march(g, &context->ai, m, memory ? memory->data_segment : NULL);
        if (redirect < 0) return -1;
        if (redirect) continue;
        s->group_active = m->count > 1;
        int from_x = s->leader->x, from_y = s->leader->y;
        path.avoid_stacks = 0;
        for (int i = 0; i < m->count; ++i)
            if (s->slot[i]->flags & 0x20u) path.avoid_stacks = 1;
        w1_calculate_group_travel(g, p, s);
        W1AIMovement move;
        memset(&move, 0, sizeof move);
        move.selection = s;
        move.armies = g->production.armies;
        move.inventory = &g->inventory;
        move.tiles = g->production.tiles;
        move.terrain_classes = p->terrain;
        move.group_costs = g->group_costs;
        move.army_count = g->production.high_water;
        move.player = g->production.player;
        move.selected_count = g->group_count;
        move.hero_selected = m->hero != NULL;
        search.hero = m->hero;
        war.attacking_hero = m->hero;
        int reconsider = 0;
        int expired = edition == W1_RETAIL_210 ?
            w1_retail_march_order_expired(g, &context->ai, s->leader->destination_x, memory) : 0;
        if (expired < 0) return -1;
        if (expired) {
            for (int i = 0; i < m->count; ++i) s->slot[i]->destination_x = -1;
            reconsider = 1;
        } else
            reconsider = m->callees && m->callees->execute ?
                m->callees->execute(m->callees->context, m, path.avoid_stacks) :
                w1_execute_observed_ai_order(&war, &move, &path, &context->map,
                                             &state->battlefield, &search, rng, show, &display);
        if (!s->group_active && s->leader && (s->leader->flags & 0x80u) && s->leader->destination_x == -1) {
            do {
                W1Army *a = s->leader;
                int previous_moves = a->moves;
                /* A captured city now belongs to this side when the next order is chosen. */
                w1_refresh_computer_context(context, rules, p, g);
                if (a->destination_x == -1 && !select_march_city(edition, &context->ai, m, g->production.player, 2,
                    context->movement[a->type] == 5, a->x, a->y, followup_city))
                    a->flags &= 0x7fu;
                else {
                    a->destination_x = *followup_city;
                    if (m->callees && m->callees->execute)
                        m->callees->execute(m->callees->context, m, path.avoid_stacks);
                    else
                        w1_execute_observed_ai_order(&war, &move, &path, &context->map,
                                                     &state->battlefield, &search, rng, show, &display);
                }
                if (!s->leader || !s->leader->moves || s->leader->moves == previous_moves) break;
            } while (1);
        }
        for (int i = 0; i < 8; ++i) {
            W1Army *a = s->slot[i];
            if (!a) continue;
            W1Army *flag_owner = edition == W1_RETAIL_210 ? a : s->leader;
            if (edition == W1_DEMO_102) a->flags |= 0x40u;
            if (!flag_owner) continue;
            if (a->x == from_x && a->y == from_y) {
                if (!(flag_owner->flags & 0x20u)) reconsider = 1;
                flag_owner->flags |= 0x20u;
            } else flag_owner->flags &= 0xdfu;
        }
        if (edition == W1_RETAIL_210 && !reconsider)
            for (int i = 0; i < 8; ++i) if (s->slot[i]) s->slot[i]->flags |= 0x40u;
    }
}

enum W1TurnPhase w1_march_computer_armies(W1TurnController *t, W1ComputerContext *c,
                                          const W1ComputerRules *rules, const W1PlayerRules *player_rules,
                                          W1MarchState *state, const W1MarchRules *march_rules,
                                          const W1DemoOrderMemory *memory)
{
    if (w1_start_computer_orders(t,c,rules,player_rules,memory) != W1_TURN_COMPUTER_ARMIES) return t->phase;
    if (t->edition == W1_RETAIL_210) state->last_followup_city = c->first_march_city;
    if (w1_run_ai_marches(t->edition,t->game,t->heroes,march_rules->guardian_strength,c,rules,
                          player_rules,state,memory,t->rng) == 1) {
        /* 27ED:0E03 passes a local, not a persistent target. Between sweeps
         * 29B2:0278 pushes BP over it, which supplies no city-neighbor bonus. */
        if (t->edition == W1_RETAIL_210) state->last_followup_city = -1;
        t->phase = W1_TURN_COMPUTER_CITIES;
    }
    return t->phase;
}
