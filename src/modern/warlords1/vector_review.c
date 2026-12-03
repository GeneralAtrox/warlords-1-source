#include "vector_review.h"
#include "warlords1.h"

static void review_city(W1VectorReview *panel, const W1Production *world, int16_t index)
{
    panel->city = index;
    panel->target = panel->selected = -1;
    panel->count = 0;
    for (int type = 0; type < W1_CITY_UNIT_TYPES && panel->count < 4; ++type)
        if (world->cities[index].available[type])
            panel->types[panel->count++] = (int16_t)type;
    w1_collect_vector_review_routes(world, index, &panel->routes);
}

int w1_open_vector_review(W1VectorReview *panel, const W1Production *world, int16_t x, int16_t y)
{
    int16_t city = w1_find_initial_vector_dialog_city(world, x, y);
    panel->active = city >= 0;
    if (panel->active) review_city(panel, world, city);
    return panel->active;
}

void w1_select_review_unit(W1VectorReview *panel, int slot)
{
    if (slot >= 0 && slot < panel->count && slot != panel->selected) {
        panel->selected = (int16_t)slot;
        panel->target = -1;
    }
}

int w1_review_control_enabled(const W1VectorReview *panel, const W1SavedGame *game, unsigned control)
{
    if (!panel->active) return 0;
    if (control == W1_REVIEW_OK) return 1;
    if (panel->target >= 0)
        return control == W1_REVIEW_FORWARD || control == W1_REVIEW_BACKWARD || control == W1_REVIEW_CONFIRM;
    const W1ProductionCity *city = &game->production.cities[panel->city];
    if (control == W1_REVIEW_PRODUCE || control == W1_REVIEW_LOCATE) {
        if (panel->selected < 0) return 0;
        int type = panel->types[panel->selected];
        return city->cost[type] <= game->player_records[game->production.player].gold &&
               (control == W1_REVIEW_PRODUCE || type != W1_PORT_UNIT);
    }
    if (control == W1_REVIEW_STOP) return city->remaining != 0;
    if (control == W1_REVIEW_OUTGOING) return panel->routes.destination >= 0;
    if (control >= W1_REVIEW_INCOMING && control < W1_REVIEW_OUTGOING)
        return panel->routes.sources[control - W1_REVIEW_INCOMING] >= 0;
    return control == W1_REVIEW_NEXT || control == W1_REVIEW_PREV;
}

static int16_t cycle_review_city(const W1Production *world, int index, int step)
{
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        index = (index + step + W1_CITY_COUNT) % W1_CITY_COUNT;
        if (world->cities[index].owner == world->player) break;
    }
    return (int16_t)index;
}

static void confirm_target(W1VectorReview *panel, W1SavedGame *game)
{
    W1Production *world = &game->production;
    const W1ProductionCity *target = &world->cities[panel->target];
    int incoming = 0;
    if (panel->target != panel->city) {
        for (int i = 0; i < W1_CITY_COUNT; ++i) {
            const W1ProductionCity *city = &world->cities[i];
            if (city->owner == world->player && city->vector_enabled &&
                city->vector_x == target->x && city->vector_y == target->y &&
                ++incoming == W1_INCOMING_ROUTES) break;
        }
        if (incoming < W1_INCOMING_ROUTES)
            w1_set_production_order(world, panel->city, panel->types[panel->selected], panel->target,
                                    &game->player_records[world->player].gold);
    }
    review_city(panel, world, panel->city);
}

void w1_apply_review_control(W1VectorReview *panel, W1SavedGame *game, unsigned control)
{
    if (!w1_review_control_enabled(panel, game, control)) return;
    W1Production *world = &game->production;
    int16_t index = panel->city;
    switch (control) {
    case W1_REVIEW_OK: panel->active = 0; return;
    case W1_REVIEW_LOCATE: panel->target = index; return;
    case W1_REVIEW_FORWARD: case W1_REVIEW_BACKWARD:
        panel->target = cycle_review_city(world, panel->target, control == W1_REVIEW_FORWARD ? 1 : -1);
        return;
    case W1_REVIEW_CONFIRM: confirm_target(panel, game); return;
    case W1_REVIEW_PRODUCE:
        w1_set_production_order(world, index, panel->types[panel->selected], -1,
                                &game->player_records[world->player].gold);
        break;
    case W1_REVIEW_STOP:
        world->cities[index].remaining = 0;
        world->cities[index].vector_enabled = 0;
        break;
    case W1_REVIEW_NEXT: case W1_REVIEW_PREV:
        index = cycle_review_city(world, index, control == W1_REVIEW_NEXT ? 1 : -1);
        break;
    case W1_REVIEW_OUTGOING: index = panel->routes.destination; break;
    default: index = panel->routes.sources[control - W1_REVIEW_INCOMING]; break;
    }
    review_city(panel, world, index);
}

void w1_review_map_click(W1VectorReview *panel, W1SavedGame *game, int16_t x, int16_t y)
{
    int16_t nearest = w1_find_initial_vector_dialog_city(&game->production, x, y);
    if (nearest < 0) return;
    const W1ProductionCity *city = &game->production.cities[nearest];
    if (w1_lords_distance(city->x, city->y, x, y) > 6) return;
    if (panel->target < 0) review_city(panel, &game->production, nearest);
    else {
        panel->target = nearest;
        confirm_target(panel, game);
    }
}
