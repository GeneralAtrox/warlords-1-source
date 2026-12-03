#include "army_commands.h"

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
