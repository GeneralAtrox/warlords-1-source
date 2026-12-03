#include "army_commands.h"
#include <string.h>

static W1SavedGame game;
static W1Army units[3];

int main(void)
{
    W1PlayerOrders orders;
    W1Viewport original;
    uint32_t seed = 1;
    game.production.player = 3;
    w1_open_player_orders(&orders, W1_RETAIL_210, &game, NULL, &seed);
    if (w1_request_disband(&orders) != W1_DISBAND_IDLE) return 1;
    game.player_records[3].capital_x = 0;
    game.player_records[3].capital_y = 155;
    w1_focus_player_capital(&game);
    if (game.view.x || game.view.y != 155 || game.view.left || game.view.right != 8 ||
        game.view.top != 148 || game.view.bottom != 155) return 2;
    original = game.view;
    if (w1_center_selected_army(&game.view, NULL) ||
        memcmp(&original, &game.view, sizeof original)) return 3;
    for (int i = 0; i < 3; ++i) {
        units[i].x = 108;
        units[i].y = 3;
        units[i].owner = 3;
        units[i].type = 15;
        units[i].upkeep = (int8_t)(i + 7);
        units[i].moves = 17;
    }
    orders.hero = orders.selection.leader = &units[0];
    orders.selection.slot[0] = &units[0];
    orders.selection.slot[5] = &units[1];
    orders.selection.slot[7] = &units[2];
    orders.selection.group_active = 3;
    if (w1_request_disband(&orders) != W1_DISBAND_HERO_ONLY ||
        !w1_center_selected_army(&game.view, orders.selection.leader) ||
        game.view.x != 108 || game.view.right != 108 || game.view.left != 100 ||
        game.view.y != 3 || game.view.top || game.view.bottom != 7) return 4;
    game.group_moves = 17;
    game.group_count = 3;
    game.production.upkeep[3] = 19;
    game.selected_army_offset = 24;
    units[1].type = 2;
    units[2].type = 4;
    if (w1_request_disband(&orders) != W1_DISBAND_CONFIRM) return 5;
    orders.selection.group_active = 0;
    if (w1_request_disband(&orders) != W1_DISBAND_HERO_ONLY) return 6;
    orders.selection.group_active = 3;
    w1_disband_selected_armies(&orders);
    if (units[0].type != 15 || units[0].moves != 17 || units[1].owner != -1 ||
        units[2].x != -1 || game.production.upkeep[3] != 2 || game.selected_army_offset ||
        orders.selection.leader || orders.selection.group_active || orders.hero != &units[0] ||
        orders.selection.slot[5] != &units[1] || game.group_moves != 17 || game.group_count != 3)
        return 7;
    return 0;
}
