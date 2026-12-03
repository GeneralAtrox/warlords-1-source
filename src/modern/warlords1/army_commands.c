#include "army_commands.h"

W1CommandButton w1_command_bar_button(int x, int y)
{
    static const uint8_t top[] = {5, 44, 84, 102, 118, 134, 150};
    static const uint8_t height[] = {38, 39, 17, 15, 15, 15, 15};
    if (x < 370 || x >= 406) return W1_NO_COMMAND_BUTTON;
    for (int i = 0; i < 7; ++i)
        if (y >= top[i] && y < top[i] + height[i]) return (W1CommandButton)(i+1);
    return W1_NO_COMMAND_BUTTON;
}

W1Disband w1_request_disband(const W1PlayerOrders *orders)
{
    const W1Selection *s = &orders->selection;
    if (!s->leader) return W1_DISBAND_IDLE;
    for (int i = 0; i < (s->group_active ? 8 : 1); ++i) {
        const W1Army *unit = s->group_active ? s->slot[i] : s->leader;
        if (unit && unit->type != 15) return W1_DISBAND_CONFIRM;
    }
    return W1_DISBAND_HERO_ONLY;
}

void w1_disband_selected_armies(W1PlayerOrders *orders)
{
    W1Selection *s = &orders->selection;
    if (!s->leader) return;
    for (int i = 0; i < (s->group_active ? 8 : 1); ++i) {
        W1Army *unit = s->group_active ? s->slot[i] : s->leader;
        if (unit && unit->type != 15)
            w1_release_army_slot(unit,orders->game->production.upkeep);
    }
    s->group_active = 0;
    w1_deselect_player_army(orders);
    w1_center_viewport(&orders->game->view);
}

int w1_center_selected_army(W1Viewport *view, const W1Army *unit)
{
    if (!unit) return 0;
    view->x = unit->x;
    view->y = unit->y;
    w1_center_viewport(view);
    return 1;
}

void w1_focus_player_capital(W1SavedGame *game)
{
    const W1SavedPlayer *side = &game->player_records[game->production.player];
    game->view.x = side->capital_x;
    game->view.y = side->capital_y;
    w1_center_viewport(&game->view);
}

void w1_page_map(W1Viewport *view, W1MapPage direction)
{
    /* The originals compare the starting focus to these thresholds. A step
       from x=98 reaches 107, and pressing right again returns it to 99. */
    switch (direction) {
    case W1_PAGE_UP:    view->y = view->y < 9 ? 0 : view->y - 8; break;
    case W1_PAGE_DOWN:  view->y = view->y < 147 ? view->y + 8 : 147; break;
    case W1_PAGE_LEFT:  view->x = view->x < 10 ? 0 : view->x - 9; break;
    case W1_PAGE_RIGHT: view->x = view->x < 99 ? view->x + 9 : 99; break;
    }
    w1_center_viewport(view);
}
