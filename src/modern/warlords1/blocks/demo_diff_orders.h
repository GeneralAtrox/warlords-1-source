#ifndef W1_DEMO_DIFF_ORDERS_H
#define W1_DEMO_DIFF_ORDERS_H

#include <stdint.h>

void w1_demo_order_status(void);
int16_t w1_demo_offer_razing(void);
uint16_t w1_demo_offer_surrender(const uint8_t *offered, uint8_t *counts, const uint8_t *alive,
                                 const uint8_t *human, const uint8_t *cities, const uint8_t *flag);

void w1_demo_turn_notices(uint8_t *flags, uint8_t *messages);

void w1_demo_unit_art(const uint16_t *rectangle);

#endif
