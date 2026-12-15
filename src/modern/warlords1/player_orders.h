#ifndef WARLORDS1_PLAYER_ORDERS_H
#define WARLORDS1_PLAYER_ORDERS_H

#include "battlefield.h"

typedef struct {
    int8_t priorities[16];
    int16_t terrain[128], costs[16][12], movement[16], hero_bonus[10], defense_bonus[11];
    int16_t unit_terrain[16][12], side_terrain[8][12], city_links[80][W1_CITY_LINKS];
    int16_t cursor_hotspots[14][2];
} W1PlayerRules;

/* The presentation the original's movement orders make between their state changes, for a caller that shows
   it. The board leaves it unset: a step then recentres the view, the state part of the redraw 1a12:0214. */
typedef struct {
    void (*refresh_cursor)(void *display); /* 352b:003a as a step starts */
    void (*spend)(void *display);          /* 2b32:0918(0, 1, 1) after a spent selection is marked done */
    void (*redraw)(void *display);         /* 1a12:0214: recentre on the view's x and y, and draw */
    void (*army_status)(void *display);    /* 2d3c:0348 after a step's redraw */
    void (*route_step)(void *display, int done); /* a routed move's pacing: before a step (0), after it (1) */
    /* 2289:0004's attack: the marker cleared (1b90:0970) as its target is chosen, its battle presented in the
       places 2491:000a presents the neutral one, the panel redrawn (2d3c:00b8) unless a city was taken, and
       2289:09c0's pillage notice. */
    void (*clear_marker)(void *display);
    const W1AssaultPresenter *attack, *neutral_assault;
    void (*panel)(void *display);
    void (*loot)(void *display, int gold);
} W1OrderPresenter;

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
    const W1OrderPresenter *presenter;
    W1Battlefield *battle; /* where an attack keeps its battle, or NULL for its own */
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
/* The tile under a pointer whose cursor hotspot is already added. */
void w1_board_pointer_tile(const W1Viewport *view, int px, int py, int16_t *x, int16_t *y);
/* An attack's target: x, y when it is next to the leader, else the leader's neighbour in the attack cursor's
 * direction. Returns 0 when that neighbour is off the map. */
int w1_attack_target(const W1PlayerOrders *orders, int16_t direction, int16_t *x, int16_t *y);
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
