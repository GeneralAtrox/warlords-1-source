#ifndef WARLORDS1_SCENARIO_H
#define WARLORDS1_SCENARIO_H

#include "savegame.h"

typedef struct {
    uint8_t ai_memory[8][624];
    char initial_symbols[9], symbols[9];
    /* A maximum DOS die roll can select one byte past the 40-site table.
     * Preserve the adjacent data word and the extra flag without overrunning C arrays. */
    uint8_t used_sites[W1_RUIN_COUNT + 1];
    uint8_t following_site_word[2];
    W1Army *army_cursor, *selected_army;
} W1ScenarioSetup;

int16_t w1_load_illuria_map(FILE *file, uint16_t *tiles);
/* Supply a fresh game and setup for each new game. The DOS initialization
 * consumes the unused-ruin flags in the starting scenario tables. */
int w1_read_scenario_tables(FILE *file, W1Edition *edition, W1SavedGame *game, W1ScenarioSetup *setup);
int16_t w1_initialize_world_state(W1Edition edition, W1SavedGame *game, W1ScenarioSetup *setup,
                                  uint32_t *rng);
int16_t w1_place_ruin_contents(W1SavedGame *game, W1ScenarioSetup *setup, uint32_t *rng);
void w1_start_new_game(W1Edition edition, W1SavedGame *game, W1ScenarioSetup *setup, uint32_t *rng);

#endif
