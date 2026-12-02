#ifndef EARLY_WARLORDS_WARLORDS1_H
#define EARLY_WARLORDS_WARLORDS1_H

#include <stdint.h>

int16_t w1_lords_direction(int16_t x1, int16_t y1, int16_t x2, int16_t y2);
int16_t w1_lords_distance(int16_t x1, int16_t y1, int16_t x2, int16_t y2);
int16_t w1_ms_abs(int16_t value);

/* The DOS runtime keeps this 32-bit state in its data segment. */
void w1_ms_srand(uint32_t *state, uint16_t seed);
uint16_t w1_ms_rand(uint32_t *state);

#endif
