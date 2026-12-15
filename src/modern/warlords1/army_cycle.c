#include "army_cycle.h"
#include "army_commands.h"
#include "warlords1.h"

void w1_set_cycle_origin(W1ArmyCycle *cycle, int16_t side)
{
    static const uint8_t x[8] = {54,108,26,81,26,108,54,81};
    static const uint8_t y[8] = {155,77,77,155,155,155,77,77};
    if ((unsigned)side < 8) {
        cycle->x = x[side];
        cycle->y = y[side];
    }
}

void w1_begin_group_cycle(W1Production *world)
{
    for (int i = 0; i < world->high_water; ++i) {
        W1Army *unit = &world->armies[i];
        if (unit->owner == world->player) {
            unit->flags = (uint8_t)(unit->flags & ~0x40u);
            unit->secondary_flags = (uint8_t)(unit->secondary_flags & ~2u);
        }
    }
}

W1Army *find_next_group(W1Production *world, W1ArmyCycle *cycle)
{
    W1Army *best[2] = {NULL, NULL};
    int nearest[2] = {10000,10000};
    for (int i = world->high_water - 1; i >= 0; --i) {
        W1Army *unit = &world->armies[i];
        if (unit->owner != world->player || unit->x == -1 || (unit->flags & 0x41) != 1) continue;
        uint16_t dx = (uint16_t)unit->x - (uint16_t)cycle->x;
        uint16_t dy = (uint16_t)unit->y - (uint16_t)cycle->y;
        int16_t distance = (int16_t)((uint16_t)w1_ms_abs((int16_t)dx) + (uint16_t)w1_ms_abs((int16_t)dy));
        int visited = (unit->secondary_flags & 2) != 0;
        if (!distance) distance = 9000;
        if (distance < nearest[visited]) {
            nearest[visited] = distance;
            best[visited] = unit;
        }
    }
    W1Army *unit = best[0];
    if (!unit) {
        unit = best[1];
        if (!unit) return NULL;
        for (int i = 0; i < world->high_water; ++i)
            if (world->armies[i].owner == world->player)
                world->armies[i].secondary_flags = (uint8_t)(world->armies[i].secondary_flags & ~2u);
    }
    cycle->x = unit->x;
    cycle->y = unit->y;
    return unit;
}

int w1_select_cycle_group(W1PlayerOrders *orders, const W1Army *unit)
{
    if (!w1_select_player_tile(orders, unit->x, unit->y, 1)) return 0;
    for (int i = 0; i < 8; ++i)
        if (orders->selection.slot[i]) orders->selection.slot[i]->secondary_flags |= 2;
    return w1_center_selected_army(&orders->game->view, orders->selection.leader);
}

int w1_next_group(W1PlayerOrders *orders, W1ArmyCycle *cycle)
{
    W1Army *unit = find_next_group(&orders->game->production, cycle);
    if (unit) return w1_select_cycle_group(orders, unit);
    w1_deselect_player_army(orders);
    orders->game->selected_army_offset = 0;
    return 1;
}

void w1_quit_group(W1PlayerOrders *orders, W1ArmyCycle *cycle)
{
    w1_mark_group_done(orders);
    w1_next_group(orders, cycle);
}

int w1_defend_group(W1PlayerOrders *orders, W1ArmyCycle *cycle)
{
    W1Selection *s = &orders->selection;
    if (!s->leader) return 0;
    for (int i = s->group_active ? 7 : 0; i >= 0; --i) {
        W1Army *unit = s->group_active ? s->slot[i] : s->leader;
        if (unit) unit->flags = (uint8_t)(unit->flags & ~1u);
    }
    return w1_next_group(orders, cycle);
}
