#ifndef W1_DEMO_DIFF_ORDERS_H
#define W1_DEMO_DIFF_ORDERS_H

#include <stdint.h>

void w1_demo_order_status(void);
int16_t w1_demo_offer_razing(void);
void w1_demo_turn_notices(uint8_t *flags, uint8_t *messages);

void w1_demo_unit_art(const uint16_t *rectangle);

#endif
