/* Board pointer cursors and the orders a click issues. */
#include "player_orders_internal.h"
#include "army_pick.h"
#include <stdlib.h>

int16_t attack_cursor_direction(const W1PlayerOrders *o, int px, int py)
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

static int pointer_cursor(const W1PlayerOrders *o, int px, int py, int shift, int city_order)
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

static void pixel_tile(W1PixelClick *p)
{
    p->x = (int16_t)(p->left + (int16_t)(p->px - 8) / 40);
    p->y = (int16_t)(p->top + (int16_t)(p->py - 5) / 20);
}

static int prepare_pointer(W1PixelClick *p, const W1PlayerOrders *o, int px, int py, int shift, int city_order)
{
    int cursor = pointer_cursor(o, px, py, shift, city_order);
    p->px = (int16_t)(px + o->rules->cursor_hotspots[cursor][0]);
    p->py = (int16_t)(py + o->rules->cursor_hotspots[cursor][1]);
    p->left = o->game->view.left;
    p->top = o->game->view.top;
    return cursor;
}

static int pointer_tile(const W1PlayerOrders *o, int px, int py, int shift, int city_order,
                        int16_t *x, int16_t *y)
{
    W1PixelClick p;
    int cursor = prepare_pointer(&p, o, px, py, shift, city_order);
    pixel_tile(&p);
    *x = p.x;
    *y = p.y;
    return cursor;
}

/* 31e1:0042 stores the mode separately from the cursor sprite. Sprite 10
   on the side strip does not select an army. */
int16_t w1_pointer_mode(int cursor, int px)
{
    static const int16_t actions[14] = {999, 0, 0, 0, 0, 0, 0, 0, 0, 6, 3, 5, 1, 7};
    return cursor == 10 && px >= 367 ? 999 : actions[cursor];
}

void w1_prepare_player_pixel(W1PixelClick *p, const W1PlayerOrders *o, int px, int py, int shift, int city_order)
{
    int cursor = prepare_pointer(p, o, px, py, shift, city_order);
    p->side = o->game->production.player;
    p->cities = o->game->production.cities;
    p->selected = o->selection.leader != NULL;
    p->review = city_order;
    p->mode = w1_pointer_mode(cursor, px);
}

/* 3232:000e always acknowledges the event, even for an inactive cursor.
   The board applies the resulting order after the control calls. */
int16_t w1_dispatch_player_pixel(W1PixelClick *p, int16_t event, const W1PixelControls *controls)
{
    pixel_tile(p);
    p->action = W1_PIXEL_NONE;
    if (controls && controls->button(0x1b) == 0) controls->send(p->x, p->y);
    if (controls && controls->button(2) == 0) {
        p->city = controls->find_city(p->x, p->y);
        p->action = p->city >= 0 && p->cities[p->city].owner == p->side ? W1_PIXEL_REVIEW : W1_PIXEL_REJECT;
        return 1;
    }
    switch (p->mode) {
    case 0:
        p->action = event == 3 && p->selected ? W1_PIXEL_DESELECT : W1_PIXEL_MARCH;
        break;
    case 1:
    case 3:
        if (p->mode == 3 && p->review) break;
        if (event == 3) {
            if (p->selected) p->action = W1_PIXEL_DESELECT;
        } else p->action = p->mode == 1 ? W1_PIXEL_ATTACK : W1_PIXEL_PICK;
        break;
    case 5:
        if (!p->review) p->action = W1_PIXEL_INSPECT;
        break;
    }
    return 1;
}

int w1_player_pointer_tile(const W1PlayerOrders *o, int px, int py, int shift,
                           int16_t *x, int16_t *y)
{
    return pointer_tile(o, px, py, shift, 0, x, y);
}

int w1_city_order_pointer_tile(const W1PlayerOrders *o, int px, int py, int16_t *x, int16_t *y)
{
    return pointer_tile(o, px, py, 0, 1, x, y);
}

int16_t w1_apply_pixel_order(W1PlayerOrders *o, W1PickTiming *timing, const W1PixelClick *p,
                             int px, int py, int group)
{
    int16_t x = p->x, y = p->y;
    if (!w1_valid_tile(x, y)) return 0;
    switch (p->action) {
    case W1_PIXEL_DESELECT:
        w1_deselect_player_army(o);
        return 0;
    case W1_PIXEL_PICK:
        if (timing) return w1_pick_player_army(o, timing, x, y, 0, group);
        return w1_select_player_tile(o, x, y, group);
    case W1_PIXEL_ATTACK:
        if (!w1_attack_target(o, attack_cursor_direction(o, px, py), &x, &y)) return 0;
        return w1_attack_player_tile(o, x, y);
    case W1_PIXEL_MARCH:
        return w1_move_player_to(o, x, y);
    default:
        return 0;
    }
}

int16_t w1_order_player_tile(W1PlayerOrders *o, int16_t x, int16_t y, int group)
{
    int px = 28 + (x - o->game->view.left)*40, py = 15 + (y - o->game->view.top)*20;
    W1PixelClick p = {0};
    if (!w1_valid_tile(x, y)) return 0;
    int cursor = cursor_on_tile(o, x, y, px, py, 0);
    p.x = x;
    p.y = y;
    p.action = cursor == 10 ? W1_PIXEL_PICK : cursor == 11 ? W1_PIXEL_NONE :
               cursor == 12 ? W1_PIXEL_ATTACK : W1_PIXEL_MARCH;
    return w1_apply_pixel_order(o, NULL, &p, px, py, group);
}

static int16_t order_pixel(W1PlayerOrders *o, int16_t px, int16_t py, int group, W1PickTiming *timing, unsigned buttons)
{
    if (px <= 8 || px >= 367 || py <= 5 || py >= 164) return 0;
    if (!w1_valid_tile(o->game->view.left + (px-8)/40, o->game->view.top + (py-5)/20)) return 0;
    W1PixelClick p = {0};
    w1_prepare_player_pixel(&p, o, px, py, 0, 0);
    /* Demo uses right alone to deselect, except on an attack cursor. */
    if (o->edition == W1_DEMO_102)
        buttons = buttons == 2 && p.selected && p.mode != 1 && p.mode != 5 ? 3 : 1;
    w1_dispatch_player_pixel(&p, (int16_t)buttons, NULL);
    return w1_apply_pixel_order(o, timing, &p, px, py, group);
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
