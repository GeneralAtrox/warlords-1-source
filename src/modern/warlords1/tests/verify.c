#include "warlords1.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "Usage: warlords1_verify <DOS case table>\n");
        return 2;
    }
    FILE *file = fopen(argv[1], "r");
    if (!file) {
        perror(argv[1]);
        return 2;
    }
    char line[256];
    size_t cases = 0;
    if (!fgets(line, sizeof(line), file) || strncmp(line, "x1\ty1\tx2\ty2\t", 12) != 0) {
        fprintf(stderr, "Missing case-table header\n");
        fclose(file);
        return 2;
    }
    while (fgets(line, sizeof(line), file)) {
        int x1, y1, x2, y2, direction, distance, absolute, random;
        uint32_t state, next_state, seeded_state;
        if (sscanf(line, "%d%d%d%d%" SCNu32 "%d%d%d%d%" SCNu32 "%" SCNu32,
                   &x1, &y1, &x2, &y2, &state, &direction, &distance,
                   &absolute, &random, &next_state, &seeded_state) != 11) {
            fprintf(stderr, "Malformed case on line %zu\n", cases + 2);
            fclose(file);
            return 2;
        }
        int16_t ax = (int16_t)x1, ay = (int16_t)y1, bx = (int16_t)x2, by = (int16_t)y2;
        uint32_t rng = state;
        if (w1_lords_direction(ax, ay, bx, by) != direction ||
            w1_lords_distance(ax, ay, bx, by) != distance ||
            w1_ms_abs(ax) != absolute ||
            w1_ms_rand(&rng) != random || rng != next_state) {
            fprintf(stderr, "Movement, absolute value or RNG differs from DOS on line %zu\n", cases + 2);
            fclose(file);
            return 1;
        }
        w1_ms_srand(&rng, (uint16_t)state);
        if (rng != seeded_state) {
            fprintf(stderr, "Seed setter differs from DOS on line %zu\n", cases + 2);
            fclose(file);
            return 1;
        }
        ++cases;
    }
    if (ferror(file) || !cases) {
        fprintf(stderr, "Incomplete case table\n");
        fclose(file);
        return 2;
    }
    fclose(file);
    printf("%zu DOS cases matched all five compiled Warlords I routines.\n", cases);
    return 0;
}
