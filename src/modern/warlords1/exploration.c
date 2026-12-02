#include "exploration.h"
#include "gameplay.h"
#include "warlords1.h"

int16_t w1_select_ai_ruin(const W1Ruin ruins[W1_RUIN_COUNT],
                          const W1RuinPreferences *preferences, int seer_used, int oracle_used,
                          int16_t x, int16_t y, int preferred_only, uint32_t *rng,
                          int16_t *distance, int16_t *site)
{
    static const int16_t rank_bonus[W1_RUIN_RANKS] = {140, 120, 100, 80, 40, 20};
    const uint8_t *ranked = preferences->ranked_sites[preferences->use_alternate != 0];
    int16_t best_score = 10000;
    *distance = 10000;
    for (int index = W1_RUIN_COUNT - 1; index >= 0; --index) {
        const W1Ruin *ruin = &ruins[index];
        if (ruin->explored || ruin->type == 1 || ruin->type == 3 ||
            (index == 1 && seer_used) || (index == 7 && oracle_used))
            continue;
        int16_t travel = w1_lords_distance(x, y, ruin->x, ruin->y);
        int score = travel + 300 - w1_dice(rng, 1, 10, 0);
        int eligible = !preferred_only;
        for (int rank = 0; rank < W1_RUIN_RANKS; ++rank) {
            if (ranked[rank] == index) {
                score -= rank_bonus[rank];
                eligible = 1;
                break;
            }
        }
        if (eligible && score < best_score) {
            best_score = (int16_t)score;
            *distance = travel;
            *site = (int16_t)index;
        }
    }
    return best_score != 10000;
}

int16_t w1_select_ai_item(const W1MagicItem items[W1_MAGIC_ITEMS], int16_t x, int16_t y,
                          int allow_difficult_terrain, int16_t *distance, int16_t *item_index)
{
    int best_score = 10000;
    for (int index = W1_MAGIC_ITEMS - 1; index >= 0; --index) {
        const W1MagicItem *item = &items[index];
        if (item->state != 1)
            continue;
        if (!allow_difficult_terrain &&
            (item->terrain_class == 2 || item->terrain_class == 3 || item->terrain_class == 6))
            continue;
        int16_t travel = w1_lords_distance(x, y, item->x, item->y);
        int score = travel + 50 - 8 * item->value;
        if (score < best_score) {
            best_score = score;
            *distance = travel;
            *item_index = (int16_t)index;
        }
    }
    return best_score != 10000;
}
