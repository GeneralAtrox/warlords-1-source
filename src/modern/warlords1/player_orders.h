#ifndef WARLORDS1_PLAYER_ORDERS_H
#define WARLORDS1_PLAYER_ORDERS_H

#include "battlefield.h"

typedef struct {
    int8_t priorities[16];
    int16_t terrain[128], costs[16][12], movement[16], hero_bonus[10], defense_bonus[11];
    int16_t unit_terrain[16][12], side_terrain[8][12], city_links[80][W1_CITY_LINKS];
    int16_t cursor_hotspots[14][2];
} W1PlayerRules;

typedef struct {
    W1Edition edition;
    W1SavedGame *game;
    const W1PlayerRules *rules;
    uint32_t *rng;
    W1Selection selection;
    W1Army *hero;
    uint8_t blocked_move_alert;
    W1PresentCombat present_combat;
    void *display;
} W1PlayerOrders;

int w1_read_player_rules(FILE *file, W1PlayerRules *rules);
void w1_calculate_group_travel(W1SavedGame *game, const W1PlayerRules *rules, W1Selection *selection);
typedef struct { int16_t x, y; } W1FocusMarker;
W1FocusMarker w1_focus_marker_target(int16_t x, int16_t y);
typedef void (*W1FocusStep)(void *context, W1FocusMarker from, W1FocusMarker to);
int16_t w1_center_board_focus(W1Viewport *view, W1FocusMarker *marker, int16_t x, int16_t y,
                                W1FocusStep step, void *context);
void w1_center_viewport(W1Viewport *view);
void w1_open_player_orders(W1PlayerOrders *orders, W1Edition edition, W1SavedGame *game,
                           const W1PlayerRules *rules, uint32_t *rng);
void w1_deselect_player_army(W1PlayerOrders *orders);
void w1_mark_player_selection(W1PlayerOrders *orders, int group);
int w1_mark_group_done(W1PlayerOrders *orders);
int16_t w1_select_player_tile(W1PlayerOrders *orders, int16_t x, int16_t y, int group);
int16_t w1_step_player_army(W1PlayerOrders *orders, int16_t direction);
int16_t w1_move_player_to(W1PlayerOrders *orders, int16_t x, int16_t y);
/* This accepts an adjacent destination. DOS returns 0 even after a neutral city capture. */
int16_t w1_attack_player_tile(W1PlayerOrders *orders, int16_t x, int16_t y);
/* A regular board click cycles on the selected tile, attacks an adjacent enemy, or walks. */
int16_t w1_order_player_tile(W1PlayerOrders *orders, int16_t x, int16_t y, int group);
/* Coordinates are in the original 640 x 200 display. Distant attack clicks use
 * the cursor's directional sector to choose a square adjacent to the army. */
int w1_city_order_pointer_tile(const W1PlayerOrders *orders, int px, int py, int16_t *x, int16_t *y);
int w1_player_pointer_tile(const W1PlayerOrders *orders, int px, int py, int shift,
                           int16_t *x, int16_t *y);
/* The attack sector 0..7 of the pointer around the selected army (31e1:0042 stores it plus one). */
int16_t attack_cursor_direction(const W1PlayerOrders *orders, int px, int py);
int16_t w1_order_player_pixel(W1PlayerOrders *orders, int16_t pixel_x, int16_t pixel_y, int group);

/* Retail 3232:000e. The pointer includes the cursor hotspot. A vector
   destination can change the controls before the city button is read. */
typedef enum {
    W1_PIXEL_NONE, W1_PIXEL_REVIEW, W1_PIXEL_REJECT, W1_PIXEL_PICK,
    W1_PIXEL_MARCH, W1_PIXEL_ATTACK, W1_PIXEL_INSPECT, W1_PIXEL_DESELECT
} W1PixelAction;

typedef struct {
    int16_t px, py, left, top, mode, side;
    int selected, review;
    const W1ProductionCity *cities;
    int16_t x, y, city;
    W1PixelAction action;
} W1PixelClick;

typedef struct {
    int16_t (*button)(int16_t id);
    void (*send)(int16_t x, int16_t y);
    int16_t (*find_city)(int16_t x, int16_t y);
} W1PixelControls;

int16_t w1_pointer_mode(int cursor, int px);
void w1_prepare_player_pixel(W1PixelClick *click, const W1PlayerOrders *orders,
                             int px, int py, int shift, int city_order);
int16_t w1_dispatch_player_pixel(W1PixelClick *click, int16_t event, const W1PixelControls *controls);

#endif
