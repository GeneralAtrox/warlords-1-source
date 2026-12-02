#ifndef WARLORDS1_EXPLORATION_H
#define WARLORDS1_EXPLORATION_H

#include <stdint.h>

enum { W1_RUIN_COUNT = 40, W1_RUIN_RANKS = 6 };

typedef struct {
    int16_t x, y;
    uint8_t type;
    uint8_t explored;  /* Bit 15 of the map tile at (x,y). */
} W1Ruin;

typedef struct {
    uint8_t use_alternate;
    uint8_t ranked_sites[2][W1_RUIN_RANKS];
} W1RuinPreferences;

/* On a failed search the DOS game sets distance to 10000 and preserves site. */
int16_t w1_select_ai_ruin(const W1Ruin ruins[W1_RUIN_COUNT],
                          const W1RuinPreferences *preferences, int seer_used, int oracle_used,
                          int16_t x, int16_t y, int preferred_only, uint32_t *rng,
                          int16_t *distance, int16_t *site);

enum { W1_MAGIC_ITEMS = 14 };

typedef struct {
    int16_t x, y;
    int16_t terrain_class;  /* Terrain classification of the item's current tile. */
    int8_t value;
    uint8_t state;
} W1MagicItem;

/* Both outputs retain their old values when no eligible item beats the limit. */
int16_t w1_select_ai_item(const W1MagicItem items[W1_MAGIC_ITEMS], int16_t x, int16_t y,
                          int allow_difficult_terrain, int16_t *distance, int16_t *item_index);

#endif
