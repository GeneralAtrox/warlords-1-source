#ifndef WARLORDS1_SCENARIO_EXTENSIONS_H
#define WARLORDS1_SCENARIO_EXTENSIONS_H
#include <stdint.h>
#include <stdio.h>

/* Start immediately after W1MOVE1. Each record has an eight-byte tag and a
 * little-endian length. The stream returns to its starting position on all paths.
 * Return 1 for an exact match, 0 for an absent record, or -1 on a malformed file. */
int w1_read_scenario_extension(FILE *file, const char tag[8], void *out, uint16_t size);
#endif
