#include "player_orders.h"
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

static int valid_tile(int x, int y)
{
    return x >= 0 && x < W1_MAP_WIDTH && y >= 0 && y < W1_MAP_HEIGHT;
}

int16_t w1_select_player_tile(W1PlayerOrders *o, int16_t x, int16_t y, int group)
{
    W1Selection *s = &o->selection;
    W1Production *w = &o->game->production;
    W1Army *best = NULL;
    int count = 0, priority = -1;
    memset(s->slot, 0, sizeof(s->slot));
    if (!valid_tile(x, y)) return 0;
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
    w1_deselect_player_army(o);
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
    if (old_x < x && v->x + 1 < x && v->right < W1_MAP_WIDTH-1) ++v->x;
    if (x < old_x && x < v->x && v->left > 0) --v->x;
    if (old_y < y && v->y + 1 < y && v->bottom < W1_MAP_HEIGHT-1) ++v->y;
    if (y < old_y && y < v->y && v->top > 0) --v->y;
    w1_center_viewport(v);
    if (selected_moves(o) < 1) spend_selection(o);
    return 1;
}

int16_t w1_move_player_to(W1PlayerOrders *o, int16_t x, int16_t y)
{
    W1Production *w = &o->game->production;
    W1Army *leader = o->selection.leader;
    if (!leader || !valid_tile(x, y)) return 1;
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
        w1_center_viewport(v);
    }
    for (int i = 0; i < W1_ROUTE_WORDS && route[i] != W1_ROUTE_END; ++i)
        if (!w1_step_player_army(o, route[i])) return 0;
    return 1;
}

int16_t w1_attack_player_tile(W1PlayerOrders *o, int16_t x, int16_t y)
{
    W1SavedGame *g = o->game;
    W1Production *w = &g->production;
    W1Army *leader = o->selection.leader;
    if (!leader || !valid_tile(x, y) || abs(x-leader->x) > 1 || abs(y-leader->y) > 1 ||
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
    war.edition = o->edition;
    war.game = g;
    war.selection = &o->selection;
    war.rules = &rules;
    war.retail_city_priorities = priorities;
    war.present_combat = o->present_combat;
    war.display = o->display;
    W1Battlefield battle;
    w1_move_attacking_stack(&o->selection, &g->view, x, y, leader->x, leader->y);
    g->group_moves = o->selection.group_moves;
    if (enemy == 15) {
        w1_resolve_neutral_assault(&war, &battle, o->rng, x, y);
        w1_deselect_player_army(o);
        g->selected_army_offset = 0;
        w1_center_viewport(&g->view);
        return 0;
    }
    if (!w1_prepare_battle(&war, x, y, &battle)) return 0;
    int won = w1_fight_prepared_battle(&war, &battle, o->rng);
    if (war.present_combat) war.present_combat(war.display, &battle, won);
    /* Human combat redraws occupancy before removing casualties. This matters
     * when defenders were stationed on multiple squares of the same city. */
    w1_rebuild_army_occupancy(w->tiles, w->armies, w->high_water);
    int result = w1_apply_battle_result(&war, &battle, won, x, y);
    if (won) *tile |= 0x0800u;
    if (result == 33) w1_deselect_player_army(o);
    leader = o->selection.leader;
    g->selected_army_offset = leader ? (uint16_t)((leader - w->armies) * sizeof(W1Army)) : 0;
    w1_center_viewport(&g->view);
    return 1;
}

static int16_t attack_cursor_direction(const W1PlayerOrders *o, int px, int py)
{
    const W1Viewport *v = &o->game->view;
    const W1Army *a = o->selection.leader;
    int dx = px - ((a->x - v->left)*40 - 159);
    int dy = py - ((a->y - v->top)*78/4 - 69);
    if (dy <= dx/4 + 40) {
        if (dy <= 254-dx) return dy > dx-89 ? 7 : 0;
        return dy > 125 + (-dx)/4 ? 2 : 1;
    }
    if (dy <= 254-dx) return dy > 125 + (-dx)/4 ? 5 : 6;
    return dy > dx-89 ? 4 : 3;
}

static int cursor_on_tile(const W1PlayerOrders *o, int x, int y, int px, int py, int shift)
{
    const W1Army *leader = o->selection.leader;
    const W1Production *world = &o->game->production;
    uint16_t tile = world->tiles[y * W1_MAP_WIDTH + x];
    int friendly = ((tile >> 7) & 15) == world->player;
    if (shift) return 11;
    if (!leader) return (tile & 0x0800u) && friendly ? 10 : 11;
    if (leader->x == x && leader->y == y) return 10;
    if (!friendly && ((tile & 0x0800u) || o->rules->terrain[tile & 127] == 10)) return 12;
    return attack_cursor_direction(o, px, py) + 1;
}

static int pointer_tile(const W1PlayerOrders *o, int px, int py, int shift, int city_order,
                        int16_t *x, int16_t *y)
{
    const W1Viewport *view = &o->game->view;
    int column = view->left + (px - 8) / 40;
    int row = view->top + (py - 5) / 20;
    int cursor = 0;
    if (px >= 367 && px <= 404 && py >= 5 && py <= 164) cursor = 10;
    else if (px > 404 && px < 624 && py > 0 && py < 165) cursor = 9;
    else if (px > 8 && px < 367 && py > 5 && py < 164 && valid_tile(column, row)) {
        if (city_order) {
            const W1Production *world = &o->game->production;
            uint16_t tile = world->tiles[row * W1_MAP_WIDTH + column];
            if (o->rules->terrain[tile & 127] == 10 && ((tile >> 7) & 15) == world->player)
                cursor = 13;
        } else cursor = cursor_on_tile(o, column, row, px, py, shift);
    }
    *x = (int16_t)(view->left + (px + o->rules->cursor_hotspots[cursor][0] - 8) / 40);
    *y = (int16_t)(view->top + (py + o->rules->cursor_hotspots[cursor][1] - 5) / 20);
    return cursor;
}

int w1_player_pointer_tile(const W1PlayerOrders *o, int px, int py, int shift,
                           int16_t *x, int16_t *y)
{
    return pointer_tile(o, px, py, shift, 0, x, y);
}

void w1_city_order_pointer_tile(const W1PlayerOrders *o, int px, int py, int16_t *x, int16_t *y)
{
    pointer_tile(o, px, py, 0, 1, x, y);
}

static int16_t issue_board_order(W1PlayerOrders *o, int16_t x, int16_t y, int px, int py, int group,
                                 int apply_hotspot, W1PickTiming *timing, unsigned buttons)
{
    if (!valid_tile(x, y)) return 0;
    W1Army *leader = o->selection.leader;
    int cursor = apply_hotspot ? w1_player_pointer_tile(o,px,py,0,&x,&y) :
                                cursor_on_tile(o,x,y,px,py,0);
    int select = cursor == 10, attack = cursor == 12;
    if (cursor == 11 || !valid_tile(x, y)) return 0;
    /* The demo uses right alone. Retail uses both buttons together and
       also cancels an attack when an enemy cursor is showing. */
    if ((o->edition == W1_DEMO_102 && buttons == 2 && !attack) ||
        (o->edition == W1_RETAIL_210 && buttons == 3)) {
        if (leader) w1_deselect_player_army(o);
        if (leader || (o->edition == W1_RETAIL_210 && (select || attack))) return 0;
    }
    if (select && timing) return w1_pick_player_army(o, timing, x, y, 0, group);
    if (select) return w1_select_player_tile(o, x, y, group);
    if (attack) {
        if (abs(leader->x-x) > 1 || abs(leader->y-y) > 1) {
            x = leader->x;
            y = leader->y;
            if (!w1_step_route_position(&x, &y, attack_cursor_direction(o, px, py))) return 0;
        }
        return w1_attack_player_tile(o, x, y);
    }
    return w1_move_player_to(o, x, y);
}

int16_t w1_order_player_tile(W1PlayerOrders *o, int16_t x, int16_t y, int group)
{
    int px = 28 + (x - o->game->view.left)*40, py = 15 + (y - o->game->view.top)*20;
    return issue_board_order(o, x, y, px, py, group, 0, NULL, 1);
}

static int16_t order_pixel(W1PlayerOrders *o, int16_t px, int16_t py, int group, W1PickTiming *timing, unsigned buttons)
{
    if (px <= 8 || px >= 367 || py <= 5 || py >= 164) return 0;
    int16_t x = o->game->view.left + (px-8)/40;
    int16_t y = o->game->view.top + (py-5)/20;
    return issue_board_order(o, x, y, px, py, group, 1, timing, buttons);
}

int16_t w1_order_player_pixel(W1PlayerOrders *o, int16_t px, int16_t py, int group)
{
    return order_pixel(o, px, py, group, NULL, 1);
}

int16_t w1_order_player_mouse(W1PlayerOrders *o, W1PickTiming *timing, int16_t px, int16_t py,
                              unsigned buttons)
{
    return order_pixel(o, px, py, 0, timing, buttons);
}
