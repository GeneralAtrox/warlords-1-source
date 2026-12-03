#ifndef WARLORDS1_CITY_ORDERS_H
#define WARLORDS1_CITY_ORDERS_H

#include "savegame.h"

enum { W1_CITY_MENU_SLOTS = 6 };
enum W1CityMenuMode { W1_CITY_CLOSED, W1_PICK_CITY, W1_REVIEW_CITY, W1_PICK_VECTOR, W1_CITY_UNIT_INFO };
enum W1CityOrderResult {
    W1_CITY_NO_CHANGE, W1_CITY_ORDER_PLACED, W1_CITY_TOO_EXPENSIVE, W1_CITY_SAME_DESTINATION,
    W1_CITY_VECTOR_LIMIT, W1_CITY_INVALID_VECTOR
};

typedef struct {
    enum W1CityMenuMode mode;
    int16_t city, slot, count, types[W1_CITY_MENU_SLOTS];
} W1CityOrders;

enum { W1_INCOMING_ROUTES = 4, W1_TRANSIT_STAGES = 2 };

typedef struct {
    int16_t destination, sources[W1_INCOMING_ROUTES];
    int16_t departing_units[W1_TRANSIT_STAGES];
    int16_t arriving_units[W1_INCOMING_ROUTES][W1_TRANSIT_STAGES];
} W1CityRoutes;

int16_t w1_find_initial_vector_dialog_city(const W1Production *world, int16_t x, int16_t y);
void w1_collect_vector_review_routes(const W1Production *world, int16_t city, W1CityRoutes *routes);
int16_t w1_owned_city_on_tile(const W1Production *world, int x, int y);
int w1_open_city_orders(W1CityOrders *orders, const W1Production *world, int16_t city);
int w1_select_city_unit(W1CityOrders *orders, int slot);
int w1_choose_city_unit(W1CityOrders *orders, int slot);
int w1_choose_city_vector(W1CityOrders *orders, const W1SavedGame *game);
enum W1CityOrderResult w1_build_selected_city_unit(W1CityOrders *orders, W1Edition edition, W1SavedGame *game);
enum W1CityOrderResult w1_send_selected_city_unit(W1CityOrders *orders, W1Edition edition,
                                                  W1SavedGame *game, int x, int y);
void w1_stop_city_order(W1CityOrders *orders, W1Production *world);
void w1_close_city_orders(W1CityOrders *orders);
#endif
