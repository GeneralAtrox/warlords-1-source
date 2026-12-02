#include "scenario.h"

int w1_test_read_tables(const char *path, W1Edition *edition, W1SavedGame *game, W1ScenarioSetup *setup)
{
    FILE *file = fopen(path, "rb");
    if (!file)
        return 0;
    int result = w1_read_scenario_tables(file, edition, game, setup);
    fclose(file);
    return result;
}

int w1_test_read_map(const char *path, uint16_t *tiles)
{
    FILE *file = fopen(path, "rb");
    if (!file)
        return 0;
    int result = w1_load_illuria_map(file, tiles);
    fclose(file);
    return result;
}
