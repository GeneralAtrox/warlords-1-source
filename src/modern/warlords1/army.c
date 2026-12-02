#include "army.h"
#include <stddef.h>

static int16_t subtract_word(int16_t lhs, int rhs)
{
    uint16_t value = (uint16_t)((int32_t)lhs - rhs);
    return (int16_t)(value <= INT16_MAX ? (int32_t)value : (int32_t)value - 65536);
}

const W1Army *w1_find_army(const W1Army *armies, int16_t high_water, int16_t x, int16_t y,
                           const W1Army *group[8], int16_t *count)
{
    *count = 0;
    for (int i = 0; i < 8; ++i) group[i] = NULL;
    for (int i = high_water - 1; i >= 0; --i) {
        if (armies[i].x == x && armies[i].y == y) {
            if (*count < 8) group[*count] = &armies[i];
            ++*count;
        }
    }
    /* DOS rereads the selected army's priority and compares it to the copy
     * taken when that same army was selected. No later match can replace it. */
    return group[0];
}

uint32_t w1_refresh_tile_occupancy(uint16_t *tiles, const W1Army *armies, int16_t high_water,
                                   int16_t x, int16_t y)
{
    /* The descending DOS scan replaces its result on every match. */
    for (int i = 0; i < high_water; ++i) {
        if (armies[i].x == x && armies[i].y == y) {
            /* The original copies the offset into both the segment and offset
             * registers. Slot zero returns zero even when there is an army. */
            uint32_t offset = (uint32_t)i * sizeof(W1Army);
            return (offset << 16) | offset;
        }
    }
    tiles[y * W1_MAP_WIDTH + x] &= (uint16_t)~0x0800u;
    return 0;
}

uint32_t w1_refresh_army_tile_occupancy(uint16_t *tiles, const W1Army *armies,
                                        int16_t high_water, const W1Army *army)
{
    return w1_refresh_tile_occupancy(tiles, armies, high_water, army->x, army->y);
}

int16_t w1_mark_army_tile_occupied(uint16_t *tiles, const W1Army *army)
{
    tiles[army->y * W1_MAP_WIDTH + army->x] |= 0x0800u;
    return 1;
}

W1Army *w1_allocate_army_slot(W1Army armies[W1_ARMY_SLOTS], int16_t *high_water, int8_t owner)
{
    for (int i = 0; i < W1_ARMY_SLOTS; ++i) {
        W1Army *unit = &armies[i];
        if (unit->owner != -1) continue;
        if (*high_water <= i) *high_water = (int16_t)(i + 1);
        unit->owner = owner;
        unit->flags = 1;
        unit->secondary_flags = 0;
        unit->destination_x = unit->destination_y = -1;
        return unit;
    }
    return NULL;
}

int16_t w1_release_army_slot(W1Army *army, int16_t upkeep[8])
{
    if (army->owner != -1)
        upkeep[army->owner] = subtract_word(upkeep[army->owner], army->upkeep);
    army->type = army->owner = -1;
    army->x = army->y = army->destination_x = army->destination_y = -1;
    army->moves = 0;
    return 1;
}

int16_t w1_rebuild_army_occupancy(uint16_t *tiles, const W1Army *armies, int16_t high_water)
{
    /* Each AND only clears its own tile's occupancy flag. No army is examined
     * until the entire map has been cleared, so row order is immaterial. */
    for (int i = 0; i < W1_MAP_WIDTH * W1_MAP_HEIGHT; ++i)
        tiles[i] &= (uint16_t)~0x0800u;
    while (high_water > 0) {
        const W1Army *army = &armies[--high_water];
        if (army->owner != -1 && army->x != -1)
            tiles[army->y * W1_MAP_WIDTH + army->x] |= 0x0800u;
    }
    return 1;
}

static void enter_battle_tile(W1Army *army, int16_t x, int16_t y)
{
    army->x = x;
    army->y = y;
    uint8_t moves = (uint8_t)(army->moves - 2);
    army->moves = (int8_t)(moves <= INT8_MAX ? moves : (int)moves - 256);
}

int16_t w1_move_attacking_stack(W1Selection *selection, W1Viewport *view, int16_t x, int16_t y,
                                int16_t anchor_x, int16_t anchor_y)
{
    if (selection->group_active) {
        selection->group_moves = subtract_word(selection->group_moves, 2);
        for (int i = 7; i >= 0; --i)
            if (selection->slot[i])
                enter_battle_tile(selection->slot[i], x, y);
    } else {
        enter_battle_tile(selection->leader, x, y);
    }
    if (anchor_x == -1) return 1;
    if (view->left < anchor_x && anchor_x < view->right && view->top < anchor_y && anchor_y < view->bottom) {
        if (anchor_x < x && view->x + 1 < x && view->right < W1_MAP_WIDTH - 1) {
            ++view->x; ++view->left; ++view->right;
        }
        if (x < anchor_x && x < view->x && view->left > 0) {
            --view->x; --view->left; --view->right;
        }
        if (anchor_y < y && view->y + 1 < y && view->bottom < W1_MAP_HEIGHT - 1) {
            ++view->y; ++view->top; ++view->bottom;
        }
        if (y < anchor_y && y < view->y && view->top > 0) {
            --view->y; --view->top; --view->bottom;
        }
    } else {
        view->x = anchor_x;
        view->y = anchor_y;
        view->left = anchor_x < 4 ? 0 : (int16_t)(anchor_x - 4);
        view->right = anchor_x > W1_MAP_WIDTH - 5 ? W1_MAP_WIDTH - 1 : (int16_t)(anchor_x + 4);
        view->top = anchor_y < 4 ? 0 : (int16_t)(anchor_y - 4);
        view->bottom = anchor_y > W1_MAP_HEIGHT - 4 ? W1_MAP_HEIGHT - 1 : (int16_t)(anchor_y + 3);
    }
    return 1;
}
