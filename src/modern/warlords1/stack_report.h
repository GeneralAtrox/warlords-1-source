#ifndef WARLORDS1_STACK_REPORT_H
#define WARLORDS1_STACK_REPORT_H
#include "player_orders.h"

typedef enum { W1_STACK_PLAIN, W1_STACK_FLYING, W1_STACK_SPECIAL, W1_STACK_DRAGON, W1_STACK_HERO } W1StackBonus;
typedef struct {
    int16_t slots[8], strength[8], bonus[8];
    uint8_t kind[8], checked, count;
} W1StackReport;

void sort_stack_rows(const W1Army *pool, int16_t *slots, int count);
int w1_open_stack_report(W1PlayerOrders *orders, W1StackReport *report);
int w1_toggle_stack_member(W1StackReport *report, int row);
void w1_apply_stack_report(W1PlayerOrders *orders, const W1StackReport *report);
#endif
