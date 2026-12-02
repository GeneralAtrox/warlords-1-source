#include "exploration.h"
#include "gameplay.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    W1Ruin ruins[W1_RUIN_COUNT];
    W1RuinPreferences preferences;
    uint32_t rng = 123, expected_state = 123;
    int16_t distance = -1, site = -31;
    memset(&ruins, 0, sizeof(ruins));
    memset(&preferences, 0xff, sizeof(preferences));
    for (int i = 0; i < W1_RUIN_COUNT; ++i)
        ruins[i].explored = 1;
    if (w1_select_ai_ruin(ruins, &preferences, 0, 0, 0, 0, 1, &rng, &distance, &site) ||
        distance != 10000 || site != -31 || rng != expected_state)
        return 1;
    ruins[4].explored = ruins[23].explored = 0;
    ruins[4].x = 12;
    ruins[4].y = 5;
    preferences.ranked_sites[1][0] = 4;
    w1_dice(&expected_state, 1, 10, 0);
    w1_dice(&expected_state, 1, 10, 0);  /* Nonpreferred sites also consume a roll. */
    if (!w1_select_ai_ruin(ruins, &preferences, 0, 0, 0, 0, 1, &rng, &distance, &site) ||
        distance != 13 || site != 4 || rng != expected_state)
        return 2;
    W1MagicItem items[W1_MAGIC_ITEMS];
    memset(items, 0, sizeof(items));
    distance = -1;
    site = -2;
    if (w1_select_ai_item(items, 0, 0, 0, &distance, &site) || distance != -1 || site != -2)
        return 3;
    items[3].state = items[9].state = 1;
    items[3].terrain_class = 2;
    items[3].value = 9;
    items[9].x = 7;
    if (!w1_select_ai_item(items, 0, 0, 0, &distance, &site) || distance != 7 || site != 9)
        return 4;
    if (!w1_select_ai_item(items, 0, 0, 1, &distance, &site) || distance != 0 || site != 3)
        return 5;
    puts("AI ruin and item targeting passed.");
    return 0;
}
