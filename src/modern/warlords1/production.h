#ifndef WARLORDS1_PRODUCTION_H
#define WARLORDS1_PRODUCTION_H
#include "cities.h"
#include <stddef.h>

enum { W1_CITY_UNIT_TYPES = 10, W1_PORT_OFFSETS = 13, W1_PORT_UNIT = 5 };

typedef struct {
    int16_t x, y;
    char name[20];
    int8_t defense, owner;
    int8_t available[W1_CITY_UNIT_TYPES], build_time[W1_CITY_UNIT_TYPES];
    int8_t strength[W1_CITY_UNIT_TYPES], moves[W1_CITY_UNIT_TYPES], cost[W1_CITY_UNIT_TYPES];
    int8_t unit_type;
    uint8_t elapsed;
    int8_t remaining, port;
    int16_t income, reserved82, vector_enabled, vector_x, vector_y;
    int16_t ai_target_city, preferred_units[3], alternate_assault_unit; /* Demo production roster index at +98. */
} W1ProductionCity;

typedef struct {
    W1ProductionCity cities[W1_CITY_COUNT];
    int16_t serials[W1_CITY_COUNT][W1_CITY_UNIT_TYPES], upkeep[8];
    int16_t port_dx[W1_PORT_OFFSETS], port_dy[W1_PORT_OFFSETS];
    int16_t city_tile_dx[4], city_tile_dy[4];
    W1Army *armies;
    uint16_t *tiles;
    const W1Army *found_group[8];
    int16_t high_water, player, arrival_dialog;
} W1Production;

W1Army *w1_produce_city_unit(W1Production *world, int16_t city, int16_t x, int16_t y,
                             int16_t vector_city);
int16_t w1_advance_city_production(W1Production *world);
typedef struct {
    int16_t next_army, pending_army, city;
} W1DeliveryPass;
int w1_continue_vector_deliveries(W1Production *world, W1DeliveryPass *pass, int show_notices);
int w1_decode_vector_arrival_key(unsigned key);
int w1_hit_test_vector_arrival_buttons(int x, int y);
void w1_deliver_vectored_units(W1Production *world);
int w1_repeat_city_production(W1ProductionCity *city, int enhanced, int16_t *gold);
int w1_queue_city_unit(W1Production *world, int16_t city, int16_t type, int16_t destination,
                       int enhanced, int16_t *gold);
void w1_set_production_order(W1Production *world, int16_t city, int16_t type, int16_t destination,
                             int16_t *gold);
int16_t w1_set_ai_production_order(W1Edition edition, W1Production *world, int16_t city,
                                   int16_t preference, int16_t type, int vector, int16_t destination,
                                   int16_t turn, int enhanced, int16_t *gold);
int16_t w1_get_city_production(const W1Production *world, int16_t city, int16_t *type,
                               int16_t *remaining, int16_t *vector, int16_t *destination);

enum W1ReportAction { W1_REDRAW_MAP, W1_MARK_CITY, W1_SHOW_MAP, W1_SHOW_PRODUCTION_MESSAGE };
typedef void (*W1ReportDisplay)(void *context, enum W1ReportAction action, int16_t city, int16_t flag,
                                const char *message);
typedef struct {
    const char *units[16], *port_blocked, *port_full, *city_full, *produced, *to_city;
    int16_t selected_city;
    W1ReportDisplay display;
    void *context;
} W1ProductionReport;

int16_t w1_format_army_name(int16_t serial, const char *city, int16_t type, const char *const units[16],
                            char *out, size_t size);
void w1_cancel_city_vector(W1Production *world, const W1ProductionReport *report);
/* Passing NULL for report applies the player's production without drawing or formatting a message. */
int16_t w1_report_city_production(W1Edition edition, W1Production *world, const W1ProductionReport *report,
                                  int16_t city, char *out, size_t size);
#endif
