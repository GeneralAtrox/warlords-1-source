#include "player_orders_internal.h"
#include "army_pick.h"
#include <stdlib.h>
#include <string.h>

int w1_read_player_rules(FILE *file, W1PlayerRules *rules)
{
    char header[8];
    W1PlayerRules table;
    if (!file || !rules || fread(header, 1, 8, file) != 8 || memcmp(header, "W1MOVE1", 8) ||
        fread(table.priorities, 1, 16, file) != 16) return 0;
    /* All remaining fields are little-endian DOS words. */
    unsigned char *out = (unsigned char *)&table + offsetof(W1PlayerRules, terrain);
    for (size_t i = 0; i < sizeof(table) - offsetof(W1PlayerRules, terrain); i += 2) {
        int lo = getc(file), hi = getc(file);
        if (lo == EOF || hi == EOF) return 0;
        uint16_t word = (uint16_t)(lo | (unsigned)hi << 8);
        memcpy(out + i, &word, sizeof(word));
    }
    *rules = table;
    return 1;
}

void w1_open_player_orders(W1PlayerOrders *o, W1Edition edition, W1SavedGame *game,
                           const W1PlayerRules *rules, uint32_t *rng)
{
    memset(o, 0, sizeof(*o));
    o->edition = edition;
    o->game = game;
    o->rules = rules;
    o->rng = rng;
    o->selection.group_moves = game->group_moves;
}

void w1_deselect_player_army(W1PlayerOrders *o)
{
    if (o->selection.leader) {
        o->selection.leader = NULL;
        o->game->selected_army_offset = 0;
    }
}

void w1_calculate_group_travel(W1SavedGame *g, const W1PlayerRules *rules, W1Selection *selection)
{
    int boat = 0, boats_move = 20, all_heroes = 1;
    g->group_count = 0;
    g->group_moves = 100;
    for (int i = 0; i < 8; ++i) {
        const W1Army *u = selection->slot[i];
        if (!u) continue;
        ++g->group_count;
        if (u->moves < g->group_moves) g->group_moves = u->moves;
        if (u->type != 15) all_heroes = 0;
        if (u->type == 5) {
            boat = 1;
            if (u->moves < boats_move) boats_move = u->moves;
        }
    }
    if (boat) {
        g->group_moves = (int16_t)boats_move;
        memcpy(g->group_costs, rules->costs[5], sizeof(g->group_costs));
    } else {
        for (int t = 0; t < 12; ++t) {
            int16_t cost = all_heroes ? rules->costs[15][t] : 0;
            for (int i = 0; i < 8; ++i) {
                const W1Army *u = selection->slot[i];
                if (u && u->type != 15 && rules->costs[u->type][t] > cost)
                    cost = rules->costs[u->type][t];
            }
            g->group_costs[t] = cost;
        }
    }
    selection->group_moves = g->group_moves;
}

void w1_mark_player_selection(W1PlayerOrders *o, int group)
{
    W1Selection *s = &o->selection;
    s->group_active = s->slot[1] ? (int16_t)group : 0;
    o->hero = NULL;
    for (int i = group ? 7 : 0; i >= 0; --i) {
        W1Army *unit = group ? s->slot[i] : s->leader;
        if (unit) {
            unit->flags |= 1;
            if (unit->type == 15) o->hero = unit;
        }
    }
}

int16_t w1_select_player_tile(W1PlayerOrders *o, int16_t x, int16_t y, int group)
{
    W1Selection *s = &o->selection;
    W1Production *w = &o->game->production;
    W1Army *best = NULL;
    int count = 0, priority = -1;
    memset(s->slot, 0, sizeof(s->slot));
    if (!w1_valid_tile(x, y)) return 0;
    for (int i = w->high_water - 1; i >= 0; --i) {
        W1Army *u = &w->armies[i];
        if (u->x != x || u->y != y || u->owner != w->player) continue;
        if (count == 8 || (unsigned)u->type >= 16) return 0;
        s->slot[count++] = u;
        if (o->rules->priorities[u->type] > priority) {
            priority = o->rules->priorities[u->type];
            best = u;
        }
    }
    if (!count) return 0;
    if (!s->leader || group) s->leader = best ? best : w->armies;
    else {
        int i = 0;
        while (i < count && s->slot[i] != s->leader) ++i;
        if (i == count) return 0;
        if (!s->group_active) i = (i + 1) % count;
        s->leader = s->slot[i];
    }
    if (group) w1_calculate_group_travel(o->game,o->rules,&o->selection);
    w1_mark_player_selection(o, group);
    o->game->selected_army_offset = (uint16_t)((s->leader - w->armies) * sizeof(W1Army));
    return 1;
}

static const int16_t *selected_costs(const W1PlayerOrders *o)
{
    return o->selection.group_active ? o->game->group_costs : o->rules->costs[o->selection.leader->type];
}

static int selected_moves(const W1PlayerOrders *o)
{
    return o->selection.group_active ? o->selection.group_moves : o->selection.leader->moves;
}

int w1_mark_group_done(W1PlayerOrders *o)
{
    W1Selection *s = &o->selection;
    if (!s->leader) return 0;
    if (s->group_active) {
        for (int i = 0; i < 8; ++i)
            if (s->slot[i]) s->slot[i]->flags |= 0x40;
    } else s->leader->flags |= 0x40;
    return 1;
}

static void spend_selection(W1PlayerOrders *o)
{
    w1_mark_group_done(o);
    if (o->presenter && o->presenter->spend) o->presenter->spend(o->display);
    w1_deselect_player_army(o);
}

static void redraw_view(W1PlayerOrders *o, W1Viewport *v)
{
    if (o->presenter && o->presenter->redraw) o->presenter->redraw(o->display);
    else w1_center_viewport(v);
}

void w1_center_viewport(W1Viewport *v)
{
    v->left = v->x < 4 ? 0 : v->x - 4;
    v->top = v->y < 4 ? 0 : v->y - 4;
    if (v->left > W1_MAP_WIDTH-9) v->left = W1_MAP_WIDTH-9;
    if (v->top > W1_MAP_HEIGHT-8) v->top = W1_MAP_HEIGHT-8;
    v->right = v->left + 8;
    v->bottom = v->top + 7;
}

/* The marker position and tactical viewport have different upper bounds. */
static int16_t marker_target(int16_t focus, int16_t maximum)
{
    if (focus <= 4) return 0;
    return focus - 4 > maximum ? maximum : focus - 4;
}

W1FocusMarker w1_focus_marker_target(int16_t x, int16_t y)
{
    W1FocusMarker target;
    target.x = marker_target(x, 209);
    target.y = marker_target(y, 152);
    return target;
}

static int16_t move_marker_axis(int16_t current, int16_t target)
{
    if (target - current > 2) return current + 2;
    if (current - target > 2) return current - 2;
    return target;
}

int16_t w1_center_board_focus(W1Viewport *view, W1FocusMarker *marker, int16_t x, int16_t y,
                                W1FocusStep step, void *context)
{
    W1FocusMarker target = w1_focus_marker_target(x, y);
    if (!step) *marker = target;
    while (marker->x != target.x || marker->y != target.y) {
        W1FocusMarker from = *marker;
        marker->x = move_marker_axis(from.x, target.x);
        marker->y = move_marker_axis(from.y, target.y);
        step(context, from, *marker);
    }
    view->x = x;
    view->y = y;
    w1_center_viewport(view);
    return 1;
}

int16_t w1_step_player_army(W1PlayerOrders *o, int16_t direction)
{
    W1SavedGame *g = o->game;
    W1Production *w = &g->production;
    W1Selection *s = &o->selection;
    if (o->presenter && o->presenter->refresh_cursor) o->presenter->refresh_cursor(o->display);
    if (!s->leader || (unsigned)direction >= 8) return 0;
    int16_t old_x = s->leader->x, old_y = s->leader->y, x = old_x, y = old_y;
    if (!w1_step_route_position(&x, &y, direction)) return 0;
    uint16_t *tile = &w->tiles[y * W1_MAP_WIDTH + x];
    int terrain = o->rules->terrain[*tile & 127], owner = (*tile >> 7) & 15;
    if ((unsigned)terrain >= 12) return 0;
    int cost = selected_costs(o)[terrain];
    if (*tile & 0x0800u) {
        if (owner != w->player) return 0;
        int16_t residents;
        const W1Army *at[8];
        w1_find_army(w->armies, w->high_water, x, y, at, &residents);
        if (residents + (s->group_active ? g->group_count : 1) > 8) return 0;
        if (terrain >= 1 && terrain <= 3) {
            for (int i = 0; i < residents; ++i)
                if (at[i]->owner == w->player) { cost = 2; break; }
        }
    }
    if (selected_moves(o) < cost) { spend_selection(o); return 0; }
    if (terrain == 10 && owner != w->player) return 0;
    *tile = (uint16_t)((*tile & 0xf87fu) | (w->player << 7));
    w1_claim_nearby_towers(w->tiles, o->rules->terrain, w->player, x, y);
    if (s->group_active) {
        s->group_moves -= (int16_t)cost;
        g->group_moves = s->group_moves;
    }
    for (int i = s->group_active ? 7 : 0; i >= 0; --i) {
        W1Army *unit = s->group_active ? s->slot[i] : s->leader;
        if (!unit) continue;
        unit->moves = (int8_t)(unit->moves > cost ? unit->moves - cost : 0);
        unit->x = x;
        unit->y = y;
    }
    w1_mark_army_tile_occupied(w->tiles, s->leader);
    w1_refresh_tile_occupancy(w->tiles, w->armies, w->high_water, old_x, old_y);
    W1Viewport *v = &g->view;
    /* DOS scrolls the whole view one tile; the redraw then recentres it. */
    if (old_x < x && v->x + 1 < x && v->right < W1_MAP_WIDTH-1) { ++v->x; ++v->left; ++v->right; }
    if (x < old_x && x < v->x && v->left > 0) { --v->x; --v->left; --v->right; }
    if (old_y < y && v->y + 1 < y && v->bottom < W1_MAP_HEIGHT-1) { ++v->y; ++v->top; ++v->bottom; }
    if (y < old_y && y < v->y && v->top > 0) { --v->y; --v->top; --v->bottom; }
    redraw_view(o, v);
    if (o->presenter && o->presenter->army_status) o->presenter->army_status(o->display);
    if (selected_moves(o) < 1) spend_selection(o);
    return 1;
}

int16_t w1_move_player_to(W1PlayerOrders *o, int16_t x, int16_t y)
{
    W1Production *w = &o->game->production;
    W1Army *leader = o->selection.leader;
    if (!leader || !w1_valid_tile(x, y)) return 1;
    uint16_t tile = w->tiles[y * W1_MAP_WIDTH + x];
    int terrain = o->rules->terrain[tile & 127], landing = 0;
    if ((unsigned)terrain >= 12) return 0;
    if (terrain >= 1 && terrain <= 3 && (tile & 0x0800u)) {
        for (int i = 0; i < w->high_water; ++i) {
            const W1Army *u = &w->armies[i];
            if (u->x == x && u->y == y && u->owner == w->player &&
                (o->edition == W1_DEMO_102 || u->type == 5)) { landing = 1; break; }
        }
    }
    const int16_t *costs = selected_costs(o);
    if (!landing && costs[terrain] == 66) {
        o->blocked_move_alert = 1;
        return 0;
    }
    W1PathMap map;
    map.edition = o->edition;
    map.tiles = w->tiles;
    map.terrain_classes = o->rules->terrain;
    map.movement_costs = costs;
    map.rng = o->rng;
    map.player = w->player;
    map.avoid_stacks = 0;
    map.allow_water_destination = (int16_t)landing;
    int16_t route[W1_ROUTE_WORDS];
    w1_build_selected_route(&map, leader, x, y, route);
    W1Viewport *v = &o->game->view;
    if (leader->x < v->left || leader->x > v->right || leader->y < v->top || leader->y > v->bottom) {
        v->x = leader->x;
        v->y = leader->y;
        redraw_view(o, v);
    }
    void (*pace)(void *, int) = o->presenter ? o->presenter->route_step : NULL;
    for (int i = 0; i < W1_ROUTE_WORDS && route[i] != W1_ROUTE_END; ++i) {
        if (pace) pace(o->display, 0);
        if (!w1_step_player_army(o, route[i])) return 0;
        if (pace) pace(o->display, 1);
    }
    return 1;
}

int16_t w1_attack_player_tile(W1PlayerOrders *o, int16_t x, int16_t y)
{
    W1SavedGame *g = o->game;
    W1Production *w = &g->production;
    W1Army *leader = o->selection.leader;
    if (!leader || !w1_valid_tile(x, y) || abs(x-leader->x) > 1 || abs(y-leader->y) > 1 ||
        selected_moves(o) < 2) return 0;
    uint16_t *tile = &w->tiles[y * W1_MAP_WIDTH + x];
    int terrain = o->rules->terrain[*tile & 127], enemy = (*tile >> 7) & 15;
    if ((unsigned)terrain >= 12 || selected_costs(o)[terrain] == 66 || enemy == w->player ||
        (terrain != 10 && !(*tile & 0x0800u))) return 0;
    if (enemy >= 8 && !(terrain == 10 && enemy == 15)) return 0;

    const W1PlayerRules *r = o->rules;
    W1BattleRules rules;
    rules.terrain_classes = r->terrain;
    rules.movement_classes = r->movement;
    rules.hero_bonus = r->hero_bonus;
    rules.defense_bonus = r->defense_bonus;
    rules.unit_terrain = r->unit_terrain;
    rules.side_terrain = r->side_terrain;
    rules.city_links = r->city_links;
    int16_t priorities[W1_CITY_COUNT];
    W1BattleState war = {0};
    const W1OrderPresenter *p = o->presenter;
    war.edition = o->edition;
    war.game = g;
    war.selection = &o->selection;
    war.rules = &rules;
    war.retail_city_priorities = priorities;
    war.present_combat = o->present_combat;
    war.display = o->display;
    war.assault_presenter = p ? p->neutral_assault : NULL;
    war.present_loot = p ? p->loot : NULL;
    W1Battlefield own, *battle = o->battle ? o->battle : &own;
    if (enemy == 15) { /* 2491:000a moves the stack in, settles the city and deselects */
        if (w1_resolve_neutral_assault(&war, battle, o->rng, x, y) != 33 && p && p->panel) p->panel(o->display);
        return 0;
    }
    const W1AssaultPresenter *show = p ? p->attack : NULL;
    if (show && show->prelude) show->prelude(o->display, x, y);
    w1_move_attacking_stack(&o->selection, &g->view, x, y, leader->x, leader->y);
    g->group_moves = o->selection.group_moves;
    if (!w1_prepare_battle(&war, x, y, battle)) return 0;
    int won = w1_fight_prepared_battle(&war, battle, o->rng);
    if (war.present_combat) war.present_combat(war.display, battle, won);
    if (show && show->battle) show->battle(o->display, battle, won);
    /* Human combat redraws occupancy before removing casualties. This matters
     * when defenders were stationed on multiple squares of the same city. */
    w1_rebuild_army_occupancy(w->tiles, w->armies, w->high_water);
    if (show && show->notice) show->notice(o->display, battle, won);
    int result = w1_apply_battle_result(&war, battle, won, x, y);
    if (won) *tile |= 0x0800u;
    if (show && show->redraw) show->redraw(o->display);
    else w1_center_viewport(&g->view);
    if (result == 33) {
        w1_deselect_player_army(o);
        if (show && show->review) show->review(o->display, battle->city);
    } else if (p && p->panel) p->panel(o->display);
    leader = o->selection.leader;
    g->selected_army_offset = leader ? (uint16_t)((leader - w->armies) * sizeof(W1Army)) : 0;
    return 1;
}
