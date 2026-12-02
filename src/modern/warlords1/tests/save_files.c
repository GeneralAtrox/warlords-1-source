#include "savegame.h"

/* Keep the Python comparison independent of the native C library's FILE layout. */
int16_t w1_test_load(const char *path, W1Edition edition, W1SavedGame *state)
{
    FILE *file = fopen(path, "rb");
    if (!file)
        return W1_SAVE_ERROR;
    int16_t result = w1_read_saved_game(file, edition, state);
    fclose(file);
    return result;
}

int16_t w1_test_save(const char *path, W1Edition edition, const W1SavedGame *state)
{
    FILE *file = fopen(path, "wb");
    if (!file)
        return W1_SAVE_ERROR;
    int16_t result = w1_write_saved_game(file, edition, state);
    return fclose(file) == 0 ? result : W1_SAVE_ERROR;
}

size_t w1_test_saved_game_size(void)
{
    return sizeof(W1SavedGame);
}
