#include "vector_review.h"
#include "warlords1.h"
#include <stdlib.h>

/* Button origins in the 332 by 146 production client, in DOS descriptor order. */
const W1ReviewButton w1_review_buttons[] = {
    {267,132,60," OK "}, {156,56,60,"Prod"}, {222,56,48,"Loc"},
    {156,56,60," <- "}, {276,56,54," -> "}, {222,56,48," * "},
    {276,56,54,"Stop"}, {5,56,60,"Next"}, {70,56,60,"Prev"},
    {4,73,28," ^ "}, {4,88,28," ^ "}, {4,103,28," ^ "}, {4,118,28," ^ "}, {4,133,36," -> "}
};

int w1_review_button_visible(unsigned control, int choosing_destination)
{
    if (control >= W1_REVIEW_FORWARD && control <= W1_REVIEW_CONFIRM) return choosing_destination;
    if (control == W1_REVIEW_PRODUCE || control == W1_REVIEW_LOCATE || control == W1_REVIEW_STOP)
        return !choosing_destination;
    return control >= W1_REVIEW_OK && control <= W1_REVIEW_OUTGOING;
}

unsigned w1_next_review_focus(unsigned current, unsigned key, int choosing_destination)
{
    int x = 0, y = 0, nearest = 32767, lateral = 32767;
    if (current >= W1_REVIEW_OK && current <= W1_REVIEW_OUTGOING) {
        x = w1_review_buttons[current-W1_REVIEW_OK].x;
        y = w1_review_buttons[current-W1_REVIEW_OK].y;
    }
    int horizontal = key == 9 || key == 0x10f || key == 0x14b || key == 0x14d;
    int sign = key == 0x148 || key == 0x14b || key == 0x10f ? -1 : 1;
    for (unsigned id = W1_REVIEW_OK; id <= W1_REVIEW_OUTGOING; ++id) {
        if (!w1_review_button_visible(id, choosing_destination)) continue;
        const W1ReviewButton *button = &w1_review_buttons[id-W1_REVIEW_OK];
        int forward = sign * (horizontal ? button->x-x : button->y-y);
        int across = abs(horizontal ? button->y-y : button->x-x);
        if (forward <= 0 || (horizontal && across)) continue;
        if (forward < nearest || (forward == nearest && across < lateral)) {
            nearest = forward;
            lateral = across;
            current = id;
        }
    }
    return current;
}

static void review_city(W1VectorReview *panel, const W1Production *world, int16_t index)
{
    if (index != panel->city) panel->notice = W1_ROUTE_READY;
    panel->city = index;
    panel->target = panel->selected = panel->last_invalid_slot = -1;
    panel->count = 0;
    for (int type = 0; type < W1_CITY_UNIT_TYPES && panel->count < 4; ++type)
        if (world->cities[index].available[type])
            panel->types[panel->count++] = (int16_t)type;
    w1_collect_vector_review_routes(world, index, &panel->routes);
    panel->displayed_destination = panel->routes.destination;
}

int w1_open_vector_review(W1VectorReview *panel, const W1Production *world, int16_t x, int16_t y)
{
    int16_t city = w1_find_initial_vector_dialog_city(world, x, y);
    panel->notice = W1_ROUTE_READY;
    panel->focus = 0;
    panel->alert_pending = 0;
    panel->active = city >= 0;
    if (panel->active) review_city(panel, world, city);
    return panel->active;
}

void w1_select_vector_production_slot(W1VectorReview *panel, int slot)
{
    if (slot >= panel->count) {
        if (slot != panel->last_invalid_slot) panel->alert_pending = 1;
        panel->last_invalid_slot = (int16_t)slot;
    } else if (slot == -1 || (slot >= 0 && slot != panel->selected)) {
        panel->last_invalid_slot = -1;
        panel->selected = (int16_t)slot;
        panel->target = -1;
        panel->displayed_destination = panel->routes.destination;
    }
}

int w1_review_control_enabled(const W1VectorReview *panel, const W1SavedGame *game, unsigned control)
{
    if (!panel->active) return 0;
    if (control == W1_REVIEW_OK) return 1;
    if (!w1_review_button_visible(control, panel->target >= 0)) return 0;
    if (control >= W1_REVIEW_FORWARD && control <= W1_REVIEW_CONFIRM) return 1;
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

static void w1_cycle_vector_review_city(W1VectorReview *panel, const W1Production *world, int step)
{
    int16_t next = cycle_review_city(world, panel->city, step);
    if (next != panel->city) review_city(panel, world, next);
}

static void w1_cycle_vector_dialog_city(W1VectorReview *panel, const W1Production *world, int step)
{
    int16_t next = cycle_review_city(world, panel->target, step);
    if (next != panel->target) {
        panel->displayed_destination = next;
        panel->target = next;
    }
}

static void w1_review_vector_linked_city(W1VectorReview *panel, const W1Production *world, int row)
{
    int16_t city = row ? panel->routes.sources[row-1] : panel->routes.destination;
    review_city(panel, world, city);
}

static void confirm_target(W1VectorReview *panel, W1SavedGame *game, int16_t destination)
{
    W1Production *world = &game->production;
    const W1ProductionCity *target = &world->cities[destination];
    int incoming = 0;
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        const W1ProductionCity *city = &world->cities[i];
        if (city->owner == world->player && city->vector_enabled &&
            city->vector_x == target->x && city->vector_y == target->y &&
            ++incoming == W1_INCOMING_ROUTES) break;
    }
    panel->notice = W1_ROUTE_READY;
    if (incoming == W1_INCOMING_ROUTES) panel->notice = W1_ROUTE_FULL;
    else if (destination == panel->city) panel->notice = W1_ROUTE_SELF;
    else w1_set_production_order(world, panel->city, panel->types[panel->selected], destination,
                                 &game->player_records[world->player].gold);
    panel->alert_pending = panel->notice != W1_ROUTE_READY;
    if (panel->focus) panel->focus = W1_REVIEW_LOCATE;
    review_city(panel, world, panel->city);
}

void w1_apply_review_control(W1VectorReview *panel, W1SavedGame *game, unsigned control)
{
    if (!w1_review_control_enabled(panel, game, control)) return;
    W1Production *world = &game->production;
    int16_t index = panel->city;
    switch (control) {
    case W1_REVIEW_OK: panel->active = 0; return;
    case W1_REVIEW_LOCATE:
        panel->target = index;
        if (panel->focus) panel->focus = W1_REVIEW_CONFIRM;
        return;
    case W1_REVIEW_FORWARD: case W1_REVIEW_BACKWARD:
        w1_cycle_vector_dialog_city(panel, world, control == W1_REVIEW_FORWARD ? 1 : -1);
        return;
    case W1_REVIEW_CONFIRM:
        w1_pick_vector_dialog_city(panel, game, world->cities[panel->target].x, world->cities[panel->target].y);
        return;
    case W1_REVIEW_PRODUCE:
        w1_set_production_order(world, index, panel->types[panel->selected], -1,
                                &game->player_records[world->player].gold);
        break;
    case W1_REVIEW_STOP:
        world->cities[index].remaining = 0;
        world->cities[index].vector_enabled = 0;
        break;
    case W1_REVIEW_NEXT: case W1_REVIEW_PREV:
        w1_cycle_vector_review_city(panel, world, control == W1_REVIEW_NEXT ? 1 : -1);
        return;
    default:
        w1_review_vector_linked_city(panel, world, control == W1_REVIEW_OUTGOING ? 0 : control-W1_REVIEW_INCOMING+1);
        return;
    }
    review_city(panel, world, index);
}

void w1_pick_vector_dialog_city(W1VectorReview *panel, W1SavedGame *game, int16_t x, int16_t y)
{
    int16_t nearest = w1_find_initial_vector_dialog_city(&game->production, x, y);
    if (nearest < 0) return;
    const W1ProductionCity *city = &game->production.cities[nearest];
    if (w1_lords_distance(city->x, city->y, x, y) > 6) return;
    panel->picked = nearest;
    if (panel->target < 0) review_city(panel, &game->production, nearest);
    else confirm_target(panel, game, nearest);
}
