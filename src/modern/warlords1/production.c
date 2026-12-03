#include "production.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>

static int16_t add_word(int16_t a, int16_t b)
{
    uint16_t sum = (uint16_t)((int32_t)a + b);
    return (int16_t)(sum <= INT16_MAX ? (int32_t)sum : (int32_t)sum - 65536);
}

static void charge_and_schedule(W1ProductionCity *origin, int16_t type, int enhanced, int16_t *gold)
{
    *gold = add_word(*gold, -origin->cost[type]);
    origin->elapsed = 0;
    int turns = origin->build_time[type];
    origin->remaining = (int8_t)(enhanced ? (turns - 1) / 2 + 1 : turns);
}

int w1_repeat_city_production(W1ProductionCity *city, int enhanced, int16_t *gold)
{
    int type = city->unit_type;
    if ((unsigned)type >= W1_CITY_UNIT_TYPES || *gold < city->cost[type]) return 0;
    charge_and_schedule(city, (int16_t)type, enhanced, gold);
    return 1;
}

static void start_production(W1Production *world, int16_t city, int16_t type, int16_t destination,
                             int enhanced, int16_t *gold)
{
    W1ProductionCity *origin = &world->cities[city];
    charge_and_schedule(origin, type, enhanced, gold);
    origin->unit_type = (int8_t)type;
    origin->vector_enabled = destination != -1;
    if (destination != -1) {
        origin->vector_x = world->cities[destination].x;
        origin->vector_y = world->cities[destination].y;
    }
}

int w1_queue_city_unit(W1Production *world, int16_t city, int16_t type, int16_t destination,
                       int enhanced, int16_t *gold)
{
    if ((unsigned)city >= W1_CITY_COUNT || (unsigned)type >= W1_CITY_UNIT_TYPES ||
        destination < -1 || destination >= W1_CITY_COUNT || *gold < world->cities[city].cost[type])
        return 0;
    start_production(world, city, type, destination, enhanced, gold);
    return 1;
}

/* The separate retail city overview always charges the full build time. */
void w1_set_production_order(W1Production *world, int16_t city, int16_t type, int16_t destination,
                             int16_t *gold)
{
    w1_queue_city_unit(world, city, type, destination, 0, gold);
}

int16_t w1_set_ai_production_order(W1Edition edition, W1Production *world, int16_t city,
                                   int16_t preference, int16_t type, int vector, int16_t destination,
                                   int16_t turn, int enhanced, int16_t *gold)
{
    W1ProductionCity *origin = &world->cities[city];
    if (edition == W1_DEMO_102) {
        if (type == -1)
            type = origin->preferred_units[preference == 0 ? 0 : preference == 1 ? 1 : 2];
        if (vector && (type == W1_PORT_UNIT || destination == city))
            return 0;
    }
    if (turn > 5 && *gold < origin->cost[type] + 30)
        return 0;
    start_production(world, city, type, vector ? destination : -1, enhanced, gold);
    return 1;
}

int16_t w1_get_city_production(const W1Production *world, int16_t city, int16_t *type,
                               int16_t *remaining, int16_t *vector, int16_t *destination)
{
    const W1ProductionCity *origin = &world->cities[city];
    *destination = *vector = *remaining = *type = 0;
    if (origin->remaining <= 0)
        return 0;
    *type = origin->unit_type;
    *remaining = origin->remaining;
    *vector = origin->vector_enabled;
    if (!*vector) {
        *destination = city;
    } else {
        for (int i = 0; i < W1_CITY_COUNT; ++i) {
            if (world->cities[i].x == origin->vector_x && world->cities[i].y == origin->vector_y) {
                *destination = (int16_t)i;
                break;
            }
        }
    }
    return 1;
}

W1Army *w1_produce_city_unit(W1Production *world, int16_t index, int16_t x, int16_t y,
                             int16_t vector_city)
{
    W1ProductionCity *city = &world->cities[index];
    int type = city->unit_type;
    if (type == W1_PORT_UNIT) {
        x += world->port_dx[city->port];
        y += world->port_dy[city->port];
    }
    W1Army *unit = w1_allocate_army_slot(world->armies, &world->high_water, (int8_t)world->player);
    if (!unit) return NULL;
    unit->type = city->unit_type;
    unit->max_moves = unit->moves = city->moves[type];
    unit->strength = city->strength[type];
    unit->home_city = (int8_t)index;
    unit->serial = world->serials[index][type];
    world->serials[index][type] = add_word(unit->serial, 1);
    unit->hp = 1;
    unit->reserved14 = 0;
    unit->upkeep = (int8_t)(city->cost[type] / 2);
    world->upkeep[world->player] = add_word(world->upkeep[world->player], unit->upkeep);
    city->remaining = 0;
    if (vector_city == -1) {
        unit->x = x;
        unit->y = y;
        w1_mark_army_tile_occupied(world->tiles, unit);
    } else {
        unit->destination_x = vector_city;
        unit->destination_y = 100;
    }
    if (type == W1_PORT_UNIT) {
        uint16_t *tile = &world->tiles[y * W1_MAP_WIDTH + x];
        *tile = (uint16_t)((*tile & 0xf87fu) | ((uint16_t)world->player << 7));
    }
    return unit;
}

static int has_room(W1Production *world, int16_t x, int16_t y)
{
    int16_t count;
    w1_find_army(world->armies, world->high_water, x, y, world->found_group, &count);
    return count < 8;
}

static int find_free_city_tile(W1Production *world, int16_t *x, int16_t *y)
{
    for (int tile = 0; tile < 4; ++tile) {
        int16_t tx = (int16_t)(*x + (tile & 1)), ty = (int16_t)(*y + (tile >> 1));
        if (has_room(world, tx, ty)) {
            *x = tx;
            *y = ty;
            return 1;
        }
    }
    return 0;
}

int w1_decode_vector_arrival_key(unsigned key)
{
    return key != 27 && key != 'e';
}

int w1_hit_test_vector_arrival_buttons(int x, int y)
{
    if (y < 183 || y >= 196) return -1;
    if (x >= 48 && x < 96) return 1;
    if (x >= 520 && x < 616) return 0;
    return -1;
}

int w1_continue_vector_deliveries(W1Production *world, W1DeliveryPass *pass, int show_notices)
{
    if (pass->pending_army >= 0) {
        w1_mark_army_tile_occupied(world->tiles, &world->armies[pass->pending_army]);
        pass->pending_army = -1;
    }
    world->arrival_dialog = (int16_t)show_notices;
    while (pass->next_army > 0) {
        int i = --pass->next_army;
        W1Army *unit = &world->armies[i];
        if (unit->owner != world->player) continue;
        if (unit->destination_y == 100) {
            unit->destination_y = 101;
            continue;
        }
        if (unit->destination_y != 101) continue;
        int16_t destination = unit->destination_x;
        W1ProductionCity *city = &world->cities[destination];
        unit->destination_x = unit->destination_y = -1;
        int tile;
        for (tile = 0; tile < 4; ++tile) {
            int16_t x = city->x + world->city_tile_dx[tile];
            int16_t y = city->y + world->city_tile_dy[tile];
            if (!has_room(world, x, y)) continue;
            if (city->owner == world->player) {
                unit->x = x;
                unit->y = y;
                if (show_notices) {
                    pass->pending_army = (int16_t)i;
                    pass->city = destination;
                    return 1;
                }
                w1_mark_army_tile_occupied(world->tiles, unit);
            }
            break;
        }
        if (tile == 4 || city->owner != world->player)
            w1_release_army_slot(unit, world->upkeep);
    }
    world->arrival_dialog = 0;
    return 0;
}

void w1_deliver_vectored_units(W1Production *world)
{
    W1DeliveryPass pass;
    pass.next_army = world->high_water;
    pass.pending_army = -1;
    w1_continue_vector_deliveries(world, &pass, 0);
}

int16_t w1_advance_city_production(W1Production *world)
{
    w1_deliver_vectored_units(world);
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        W1ProductionCity *city = &world->cities[i];
        if (city->owner != world->player) continue;
        if (city->remaining > 1) {
            --city->remaining;
            ++city->elapsed;
            continue;
        }
        if (city->remaining != 1) continue;
        int16_t x = city->x, y = city->y, destination = -1;
        if (city->vector_enabled) {
            x = city->vector_x;
            y = city->vector_y;
            for (destination = 0; destination < W1_CITY_COUNT; ++destination)
                if (world->cities[destination].x == x && world->cities[destination].y == y) break;
            if (destination == W1_CITY_COUNT || world->cities[destination].owner != world->player) {
                city->remaining = 0;
                city->vector_enabled = 0;
                continue;
            }
        }
        if (city->unit_type == W1_PORT_UNIT) {
            int16_t dock_x = x + world->port_dx[city->port], dock_y = y + world->port_dy[city->port];
            uint16_t owner = (world->tiles[dock_y * W1_MAP_WIDTH + dock_x] >> 7) & 15u;
            int16_t count;
            w1_find_army(world->armies, world->high_water, dock_x, dock_y, world->found_group, &count);
            if (count && owner != world->player) continue;
            if (count >= 8) {
                city->remaining = 0;
                continue;
            }
            destination = -1;
        } else if (destination == -1 && !find_free_city_tile(world, &x, &y)) continue;
        w1_produce_city_unit(world, (int16_t)i, x, y, destination);
    }
    return 1;
}

int16_t w1_format_army_name(int16_t serial, const char *city, int16_t type, const char *const units[16],
                            char *out, size_t size)
{
    if (type >= 10) {
        snprintf(out, size, "%s", units[type]);
        return 1;
    }
    int hundreds = serial / 100, tens = serial % 100 / 10, ones = serial % 10;
    const char *suffix = "th";
    if (tens != 1 && ones != 0 && ones < 4)
        suffix = ones == 1 ? "st" : ones == 2 ? "nd" : "rd";
    if (hundreds)
        snprintf(out, size, "%s %d%d%d%s %s", city, hundreds, tens, ones, suffix, units[type]);
    else if (tens)
        snprintf(out, size, "%s %d%d%s %s", city, tens, ones, suffix, units[type]);
    else
        snprintf(out, size, "%s %d%s %s", city, ones, suffix, units[type]);
    return 1;
}

static void display(const W1ProductionReport *report, enum W1ReportAction action,
                    int16_t city, int16_t flag, const char *message)
{
    if (report && report->display) report->display(report->context, action, city, flag, message);
}

void w1_cancel_city_vector(W1Production *world, const W1ProductionReport *report)
{
    int16_t selected = report->selected_city;
    display(report, W1_REDRAW_MAP, 0, 0, NULL);
    world->cities[selected].vector_enabled = 0;
}

static void append_text(char *out, size_t size, const char *suffix)
{
    if (size) {
        size_t used = strlen(out);
        snprintf(out + used, size - used, "%s", suffix);
    }
}

int16_t w1_report_city_production(W1Edition edition, W1Production *world, const W1ProductionReport *report,
                                  int16_t index, char *out, size_t size)
{
    W1ProductionCity *city = &world->cities[index];
    if (city->owner != world->player || !city->remaining) return 0;
    if (city->remaining > 1) {
        --city->remaining;
        ++city->elapsed;
        return 0;
    }
    display(report, W1_REDRAW_MAP, 0, 0, NULL);
    int16_t x = city->x, y = city->y, dest = -1;
    if (city->vector_enabled) {
        x = city->vector_x;
        y = city->vector_y;
        for (dest = 0; dest < W1_CITY_COUNT; ++dest)
            if (world->cities[dest].x == x && world->cities[dest].y == y) break;
        if (dest == W1_CITY_COUNT) return 0;
    }
    const char *error = NULL;
    int port_blocked = 0, city_full = 0;
    if (city->unit_type == W1_PORT_UNIT || dest < 0) {
        display(report, W1_MARK_CITY, index, 0, NULL);
        display(report, W1_SHOW_MAP, 0, 0, NULL);
    }
    if (city->unit_type == W1_PORT_UNIT) {
        int16_t dock_x = x + world->port_dx[city->port], dock_y = y + world->port_dy[city->port];
        int16_t count;
        uint16_t tile = world->tiles[dock_y * W1_MAP_WIDTH + dock_x];
        w1_find_army(world->armies, world->high_water, dock_x, dock_y, world->found_group, &count);
        if (count && ((tile >> 7) & 15u) != (uint16_t)world->player) {
            error = report ? report->port_blocked : "";
            port_blocked = 1;
        } else if (count >= 8) {
            error = report ? report->port_full : "";
            city->remaining = 0;
        }
        dest = -1;
    } else if (dest < 0 && !find_free_city_tile(world, &x, &y)) {
        error = report ? report->city_full : "";
        city_full = 1;
    }
    if (error) {
        if (!report) {
            if (city_full) city->vector_enabled = 0;
            return (int16_t)(edition == W1_DEMO_102 && port_blocked);
        }
        snprintf(out, size, "%s%s", city->name, error);
        if (city_full) w1_cancel_city_vector(world, report);
        display(report, W1_SHOW_PRODUCTION_MESSAGE, 0, 0, out);
        display(report, W1_REDRAW_MAP, 0, 0, NULL);
        return (int16_t)(edition == W1_DEMO_102 && port_blocked);
    }
    W1Army *unit = w1_produce_city_unit(world, index, x, y, dest);
    if (!unit) return 0;
    if (!report) return 1;
    w1_format_army_name(unit->serial, city->name, unit->type, report->units, out, size);
    if (dest >= 0) {
        append_text(out, size, report->to_city);
        append_text(out, size, world->cities[dest].name);
        display(report, W1_MARK_CITY, index, 1, NULL);
        display(report, W1_MARK_CITY, dest, 0, NULL);
        display(report, W1_SHOW_MAP, 0, 0, NULL);
    } else {
        append_text(out, size, report->produced);
    }
    return 1;
}
