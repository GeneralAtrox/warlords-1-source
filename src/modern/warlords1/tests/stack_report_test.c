#include "stack_report.h"
#include <string.h>

static W1SavedGame game;
static W1PlayerRules rules;
static W1Army pool[6];
static uint16_t tiles[W1_MAP_WIDTH * W1_MAP_HEIGHT];

int main(void)
{
    W1Production *world = &game.production;
    W1PlayerOrders orders;
    W1StackReport report;
    uint32_t seed = 71;
    world->armies = pool;
    world->tiles = tiles;
    world->high_water = 6;
    world->player = 3;
    for (int i = 0; i < 6; ++i) {
        pool[i].owner = 3;
        pool[i].x = 49;
        pool[i].y = 65;
        pool[i].moves = (int8_t)(10-i);
        pool[i].strength = 5;
        pool[i].type = (int8_t)i;
        rules.costs[i][0] = 2;
    }
    pool[0].type = pool[1].type = 15;
    pool[2].type = 12;
    pool[3].type = 8;
    pool[4].type = 10;
    pool[5].owner = 6;
    for (int i = 0; i < 16; ++i) { rules.priorities[i] = (int8_t)i; rules.costs[i][0] = 2; }
    for (int i = 0; i < 10; ++i) rules.hero_bonus[i] = (int16_t)(i/2);
    game.inventory.items[0].location = game.inventory.items[1].location = W1_ITEM_CARRIED;
    game.inventory.items[0].effect = 1;
    game.inventory.items[0].value = 6;
    game.inventory.items[1].effect = 2;
    game.inventory.items[1].value = 3;
    w1_open_player_orders(&orders,W1_DEMO_102,&game,&rules,&seed);
    memset(&report,0,sizeof report);
    if (w1_open_stack_report(&orders,&report)) return 1;
    orders.edition = W1_RETAIL_210;
    if (w1_open_stack_report(&orders,&report) || !w1_select_player_tile(&orders,49,65,1) ||
        !w1_open_stack_report(&orders,&report)) return 2;
    if (report.count != 5 || report.checked != 31 ||
        report.slots[0] != 1 || report.slots[1] != 0 || report.slots[2] != 2 || report.slots[3] != 4 ||
        report.strength[1] != 9 || report.bonus[1] != 7 || report.kind[2] != W1_STACK_DRAGON ||
        report.kind[3] != W1_STACK_SPECIAL || report.kind[4] != W1_STACK_FLYING) return 3;
    if (!w1_toggle_stack_member(&report,0) || !w1_toggle_stack_member(&report,4) ||
        w1_toggle_stack_member(&report,5)) return 4;
    w1_apply_stack_report(&orders,&report);
    if (orders.selection.group_active != 3 || orders.selection.leader != &pool[0] ||
        orders.selection.slot[0] != &pool[4] || orders.selection.slot[1] != &pool[2] ||
        orders.selection.slot[2] != &pool[0] || game.group_moves != 6 || game.group_count != 3) return 5;
    if (!w1_step_player_army(&orders,2) || pool[0].x != 50 || pool[2].x != 50 ||
        pool[4].x != 50 || pool[1].x != 49 || pool[3].x != 49 || game.group_moves != 4) return 6;
    if (!w1_open_stack_report(&orders,&report) || report.count != 3) return 7;
    report.checked = 0;
    w1_apply_stack_report(&orders,&report);
    if (orders.selection.leader || orders.selection.slot[0] || game.selected_army_offset ||
        orders.hero != &pool[0] || orders.selection.group_active != 3) return 8;
    return 0;
}
