#ifndef WARLORDS1_ARMY_PICK_H
#define WARLORDS1_ARMY_PICK_H
#include "player_orders.h"

typedef struct W1PickTiming {
    uint32_t ticks, previous_ticks;
    int16_t previous_x, previous_y, speed_class, alt_down;
} W1PickTiming;

typedef uint32_t (*W1ReadTicks)(void);
int w1_measure_cpu_speed(W1ReadTicks read_ticks);
int w1_calculate_speed_class(uint16_t elapsed);
int16_t w1_pick_player_army(W1PlayerOrders *orders, W1PickTiming *timing, int16_t x, int16_t y,
                            unsigned keyboard_code, int whole_stack);
int16_t w1_order_player_mouse(W1PlayerOrders *orders, W1PickTiming *timing, int16_t px, int16_t py,
                              unsigned buttons);
int16_t w1_apply_pixel_order(W1PlayerOrders *orders, W1PickTiming *timing, const W1PixelClick *click,
                             int px, int py, int group);
#endif
