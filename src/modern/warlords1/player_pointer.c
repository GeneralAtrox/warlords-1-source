/* Board pointer cursors and the orders a click issues. */
#include "player_orders_internal.h"
#include "army_pick.h"
#include <stdlib.h>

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
    else if (px > 8 && px < 367 && py > 5 && py < 164 && w1_valid_tile(column, row)) {
        if (city_order) {
            const W1Production *world = &o->game->production;
            uint16_t tile = world->tiles[row * W1_MAP_WIDTH + column];
            if (o->rules->terrain[tile & 127] == 10 && ((tile >> 7) & 15) == world->player)
                cursor = 13;
        } else cursor = cursor_on_tile(o, column, row, px, py, shift);
    }
    w1_board_pointer_tile(view, px + o->rules->cursor_hotspots[cursor][0], py + o->rules->cursor_hotspots[cursor][1],
                          x, y);
    return cursor;
}

void w1_board_pointer_tile(const W1Viewport *view, int px, int py, int16_t *x, int16_t *y)
{
    *x = (int16_t)(view->left + (px - 8) / 40);
    *y = (int16_t)(view->top + (py - 5) / 20);
}

int w1_attack_target(const W1PlayerOrders *o, int16_t direction, int16_t *x, int16_t *y)
{
    const W1Army *leader = o->selection.leader;
    if (o->presenter && o->presenter->clear_marker) o->presenter->clear_marker(o->display);
    if (abs(leader->x-*x) <= 1 && abs(leader->y-*y) <= 1) return 1;
    *x = leader->x;
    *y = leader->y;
    return w1_step_route_position(x, y, direction);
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
    if (!w1_valid_tile(x, y)) return 0;
    W1Army *leader = o->selection.leader;
    int cursor = apply_hotspot ? w1_player_pointer_tile(o,px,py,0,&x,&y) :
                                cursor_on_tile(o,x,y,px,py,0);
    int select = cursor == 10, attack = cursor == 12;
    if (cursor == 11 || !w1_valid_tile(x, y)) return 0;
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
        if (!w1_attack_target(o, attack_cursor_direction(o, px, py), &x, &y)) return 0;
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
