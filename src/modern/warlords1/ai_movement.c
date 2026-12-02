#include "ai_movement.h"
#include "warlords1.h"

static const int8_t dx[9] = {0, 1, 1, 1, 0, -1, -1, -1, 0};
static const int8_t dy[9] = {-1, -1, 0, 1, 1, 1, 0, -1, 0};

int16_t w1_claim_nearby_towers(uint16_t *tiles, const int16_t terrain_classes[128],
                               int16_t player, int16_t x, int16_t y)
{
    for (int i = 8; i >= 0; --i) {
        int xx = x + dx[i], yy = y + dy[i];
        if (xx < 0 || xx >= W1_MAP_WIDTH || yy < 0 || yy >= W1_MAP_HEIGHT) continue;
        uint16_t *tile = &tiles[yy * W1_MAP_WIDTH + xx];
        if ((*tile & 0x0800u) && ((*tile >> 7) & 15u) != (uint16_t)player) continue;
        if (terrain_classes[*tile & 127u] == 9)
            *tile = (uint16_t)((*tile & 0xff80u) | (player + 2u));
    }
    return 1;
}

static void step_army(W1Army *army, int16_t x, int16_t y, int16_t cost)
{
    int remaining = army->moves - (int8_t)(uint8_t)cost;
    army->moves = remaining < 0 ? 0 : (int8_t)remaining;
    army->x = x;
    army->y = y;
}

int16_t w1_move_ai_towards(W1AIMovement *move, int16_t target_x, int16_t target_y,
                           W1BuildRoute build_route, W1ShowMove show_move, void *context)
{
    W1Selection *stack = move->selection;
    if (!stack->leader) return W1_MOVE_STOPPED;
    int16_t route[W1_ROUTE_WORDS];
    move->next_x = stack->leader->x;
    move->next_y = stack->leader->y;
    build_route(context, target_x, target_y, route);
    for (int i = 0; i < W1_ROUTE_WORDS; ++i) {
        if (route[i] == W1_ROUTE_END || i == W1_ROUTE_WORDS - 1) {
            int16_t distance = w1_lords_distance(target_x, target_y, move->next_x, move->next_y);
            if (!distance) return W1_MOVE_AT_TARGET;
            if (distance == 1) return W1_MOVE_ADJACENT;
            return i == 0 ? W1_MOVE_NO_ROUTE : W1_MOVE_STOPPED;
        }
        int16_t old_x = stack->leader->x, old_y = stack->leader->y;
        if (move->hero_selected)
            w1_pick_up_tile_items(move->inventory, move->armies, move->army_count, old_x, old_y);
        int16_t x = (int16_t)(old_x + dx[route[i]]), y = (int16_t)(old_y + dy[route[i]]);
        move->next_x = x;
        move->next_y = y;
        uint16_t *tile = &move->tiles[y * W1_MAP_WIDTH + x];
        int terrain = move->terrain_classes[*tile & 127u];
        int16_t cost = move->group_costs[terrain];
        if (cost > stack->group_moves)
            return x == target_x && y == target_y ? W1_MOVE_AT_TARGET : W1_MOVE_STOPPED;
        if (((*tile >> 7) & 15u) != (uint16_t)move->player) {
            if (terrain == 10) return W1_MOVE_ADJACENT;
            if (*tile & 0x0800u) return W1_MOVE_ENEMY_ARMY;
        }
        int16_t count;
        w1_find_army(move->armies, move->army_count, x, y, move->found, &count);
        if (count + move->selected_count > 8) return W1_MOVE_STOPPED;
        stack->group_moves = (int16_t)(stack->group_moves - cost);
        if (stack->group_moves < 0) stack->group_moves = 0;
        w1_claim_nearby_towers(move->tiles, move->terrain_classes, move->player, x, y);
        if (stack->group_active) {
            for (int j = 7; j >= 0; --j)
                if (stack->slot[j]) step_army(stack->slot[j], x, y, cost);
        } else {
            step_army(stack->leader, x, y, cost);
        }
        *tile = (uint16_t)((*tile & 0xf87fu) | ((uint16_t)move->player << 7));
        w1_mark_army_tile_occupied(move->tiles, stack->leader);
        w1_refresh_tile_occupancy(move->tiles, move->armies, move->army_count, old_x, old_y);
        if (show_move) show_move(context);
        if (!stack->group_moves) return W1_MOVE_STOPPED;
    }
    return W1_MOVE_STOPPED;
}
