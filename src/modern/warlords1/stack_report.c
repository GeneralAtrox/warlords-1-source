#include "stack_report.h"
#include <string.h>

static void sort_stack_rows(const W1Army *pool, int16_t *slots, int count)
{
    for (int i = 1; i < count; ++i) {
        int16_t slot = slots[i];
        int j = i;
        while (j > 0 && pool[slots[j-1]].type < pool[slot].type) {
            slots[j] = slots[j-1];
            --j;
        }
        slots[j] = slot;
    }
}

int w1_open_stack_report(W1PlayerOrders *orders, W1StackReport *report)
{
    W1Production *world = &orders->game->production;
    W1Inventory *items = &orders->game->inventory;
    W1Army *leader = orders->selection.leader;
    if (orders->edition != W1_RETAIL_210 || !leader) return 0;
    memset(report, 0, sizeof(*report));
    for (int i = 0; i < 8; ++i) report->slots[i] = -1;
    for (int i = world->high_water-1; i >= 0 && report->count < 8; --i) {
        W1Army *unit = &world->armies[i];
        if (unit->owner == world->player && unit->x == leader->x && unit->y == leader->y)
            report->slots[report->count++] = (int16_t)i;
    }
    sort_stack_rows(world->armies, report->slots, report->count);
    for (int row = 0; row < report->count; ++row) {
        W1Army *unit = &world->armies[report->slots[row]];
        int selected = unit == leader;
        if (orders->selection.group_active) {
            selected = 0;
            for (int i = 0; i < 8; ++i)
                if (orders->selection.slot[i] == unit) { selected = 1; break; }
        }
        if (selected) report->checked |= (uint8_t)(1u << row);
        int strength = unit->strength;
        if (unit->type == 15) {
            report->kind[row] = W1_STACK_HERO;
            strength += w1_hero_strength_item_bonus(items, world->armies, world->high_water, unit);
            if (strength > 9) strength = 9;
            /* Illuria hero strengths index a ten-element table. */
            if (strength >= 0) report->bonus[row] = orders->rules->hero_bonus[strength];
            for (int i = 0; i < items->list.count; ++i) {
                const W1ItemRecord *item = &items->items[items->list.ids[i]];
                if (item->effect == 2) report->bonus[row] += item->value;
            }
        } else if (unit->type == 12) report->kind[row] = W1_STACK_DRAGON;
        else if (unit->type >= 10 && unit->type <= 14) report->kind[row] = W1_STACK_SPECIAL;
        else if (unit->type == 8 || unit->type == 9) report->kind[row] = W1_STACK_FLYING;
        report->strength[row] = (int16_t)strength;
    }
    return 1;
}

int w1_toggle_stack_member(W1StackReport *report, int row)
{
    if (row < 0 || row >= report->count) return 0;
    report->checked ^= (uint8_t)(1u << row);
    return 1;
}

void w1_apply_stack_report(W1PlayerOrders *orders, const W1StackReport *report)
{
    W1Selection *selection = &orders->selection;
    W1Production *world = &orders->game->production;
    int count = 0, priority = -1;
    memset(selection->slot, 0, sizeof(selection->slot));
    selection->leader = NULL;
    orders->game->selected_army_offset = 0;
    for (int row = report->count-1; row >= 0; --row) {
        if (!(report->checked & (1u << row))) continue;
        W1Army *unit = &world->armies[report->slots[row]];
        selection->slot[count++] = unit;
        if ((unsigned)unit->type < 16 && orders->rules->priorities[unit->type] > priority) {
            priority = orders->rules->priorities[unit->type];
            selection->leader = unit;
        }
    }
    if (!count) return;
    if (!selection->leader) selection->leader = world->armies;
    orders->game->selected_army_offset = (uint16_t)((selection->leader-world->armies) * sizeof(W1Army));
    if (count > 1) w1_calculate_group_travel(orders->game,orders->rules,selection);
    w1_mark_player_selection(orders,count);
}
