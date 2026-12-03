#include "army_pick.h"

static W1SavedGame game;
static W1Army armies[2];
static W1PlayerRules rules;
static uint32_t clock_samples[] = {42,42,43,51};
static unsigned sample;
static uint32_t test_clock(void) { return clock_samples[sample++]; }

int main(void)
{
    W1PlayerOrders orders;
    W1PickTiming timing = {32768,0,21,79,5,0};
    uint32_t seed = 1;
    game.production.armies = armies;
    game.production.high_water = 2;
    for (int i = 0; i < 2; ++i) {
        armies[i].x = 21;
        armies[i].y = 79;
        armies[i].type = 2;
        armies[i].moves = 12;
    }
    w1_open_player_orders(&orders, W1_RETAIL_210, &game, &rules, &seed);
    if (w1_measure_cpu_speed(test_clock) != 4 || sample != 4) return 1;
    if (!w1_pick_player_army(&orders,&timing,21,79,'+',0) || !orders.selection.group_active)
        return 2; /* The signed absolute value of -32768 remains negative on DOS. */
    timing.ticks += 6;
    if (!w1_pick_player_army(&orders,&timing,21,79,'+',0) || orders.selection.group_active)
        return 3;
    if (w1_pick_player_army(&orders,&timing,22,79,'+',0) || timing.previous_x != 22)
        return 4;
    timing.alt_down = 1;
    if (!w1_pick_player_army(&orders,&timing,21,79,'+',0) || !orders.selection.group_active)
        return 5;
    if (!w1_pick_player_army(&orders,&timing,21,79,0x144,1) ||
        timing.previous_ticks != 0x144) return 6;
    w1_open_player_orders(&orders, W1_DEMO_102, &game, &rules, &seed);
    if (!w1_pick_player_army(&orders,&timing,21,79,'+',0) || orders.selection.group_active ||
        timing.previous_ticks != 0x144) return 7;
    if (!w1_pick_player_army(&orders,&timing,21,79,'*',1) || !orders.selection.group_active ||
        timing.previous_ticks != 0x144) return 8;
    return 0;
}
