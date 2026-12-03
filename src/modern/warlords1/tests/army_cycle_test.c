#include "army_cycle.h"
#include <string.h>

static W1SavedGame game;
static W1PlayerRules rules;
static W1Army units[6];

int main(void)
{
    W1Production *world = &game.production;
    W1PlayerOrders orders;
    W1ArmyCycle cycle = {20,20};
    uint32_t rng = 1;
    world->armies = units;
    world->player = 2;
    world->high_water = 6;
    for (int i = 0; i < 6; ++i) {
        units[i].owner = 2;
        units[i].x = units[i].y = 20;
        units[i].flags = 1;
        units[i].type = (int8_t)i;
        units[i].moves = 8;
        rules.priorities[i] = (int8_t)i;
    }
    units[1].x = 19;
    units[2].x = units[3].x = 21;
    units[3].moves = 0;
    units[4].owner = 7;
    units[4].secondary_flags = 2;
    units[5].x = -1;
    units[5].secondary_flags = 2;
    w1_open_player_orders(&orders, W1_RETAIL_210, &game, &rules, &rng);
    /* An absent selection leaves Defend idle. Two equally near squares beat
     * the current tile, and the higher slot wins the tie regardless of moves. */
    if (w1_defend_group(&orders,&cycle) || cycle.x != 20 || !w1_next_group(&orders,&cycle) ||
        orders.selection.leader != &units[3] || !orders.selection.group_active ||
        cycle.x != 21 || game.group_moves || game.view.x != 21) return 1;
    if (!(units[2].secondary_flags & units[3].secondary_flags & 2)) return 2;
    /* Defenders remain out on later turns. Quit lasts only until the new
     * turn opens. Visited flags survive a wrap for foreign armies only. */
    w1_defend_group(&orders,&cycle);
    if ((units[2].flags | units[3].flags) & 1 || orders.selection.leader != &units[0]) return 3;
    w1_quit_group(&orders,&cycle);
    if (!(units[0].flags & 0x40) || orders.selection.leader != &units[1]) return 4;
    w1_next_group(&orders,&cycle);
    if (orders.selection.leader != &units[1] || units[5].secondary_flags ||
        units[4].secondary_flags != 2 || units[0].secondary_flags) return 5;
    w1_quit_group(&orders,&cycle);
    if (orders.selection.leader || game.selected_army_offset || cycle.x != 19) return 6;
    w1_begin_group_cycle(world);
    w1_set_cycle_origin(&cycle,world->player);
    if (cycle.x != 26 || cycle.y != 77 || units[0].flags != 1 || units[1].flags != 1 ||
        units[2].flags || units[3].flags || units[4].secondary_flags != 2) return 7;
    if (!w1_select_player_tile(&orders,21,20,0) || !(units[3].flags & 1) || units[2].flags)
        return 8;
    /* Next collects every co-located friendly unit, even an inactive one. */
    cycle.x = 22;
    cycle.y = 20;
    w1_next_group(&orders,&cycle);
    if (orders.selection.leader != &units[3] || !(units[2].flags & 1) ||
        !(units[2].secondary_flags & 2)) return 9;
    return 0;
}
