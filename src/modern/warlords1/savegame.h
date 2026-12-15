#ifndef WARLORDS1_SAVEGAME_H
#define WARLORDS1_SAVEGAME_H

#include "inventory.h"
#include "production.h"
#include <stdio.h>

typedef struct {
    int16_t side, gold, aggressor, capital_x, capital_y, reserved10[5];
} W1SavedPlayer;

typedef struct {
    char name[16];
    W1Production production;
    W1Inventory inventory;
    W1Diplomacy diplomacy;
    W1Viewport view;
    int16_t income[8], city_counts[8], alive[8];
    W1SavedPlayer player_records[8];
    uint16_t selected_army_offset;
    int16_t saved_word_aa60, turn, group_moves, group_costs[12], group_count;
    uint8_t hero_name_bytes[800]; /* The demo writes 720 bytes. */
    int16_t saved_word_7ea8, seer_used, oracle_used, surrender_offered;
    int16_t difficulty[8], war_over, observe[8], enhance[8];
    uint8_t used_names[100];
    int16_t name_suffix, intense_combat;
} W1SavedGame;

enum { W1_SAVE_SLOT_COUNT = 8 };
typedef struct {
    char label[17];
    int occupied, compatible;
} W1SaveSlot;

typedef struct {
    int16_t selected, enabled_rows, action_button, action_enabled, button32_enabled;
} W1SaveControls;

void w1_refresh_save_controls(W1SaveControls *controls, W1Edition edition, int mode,
                              const W1SaveSlot slots[W1_SAVE_SLOT_COUNT]);

/* Initially zero the slots. The retail game retains compatibility across rescans. */
void w1_scan_saved_game_slots(W1Edition edition, W1SaveSlot slots[W1_SAVE_SLOT_COUNT]);
const char *w1_save_slot_filename(unsigned index);

enum { W1_SAVE_ERROR, W1_SAVE_OK, W1_SAVE_WRONG_VERSION };

/* Provide the 2,000 army slots, the 109 x 156 tile map and the scenario city records
 * in production. Loading preserves scenario fields and applies the saved changes. */
/* One record of the save stream at a time (the retail game's fread/fwrite of one item each):
 * nonzero when all size bytes moved. */
typedef struct {
    int (*read)(void *context, void *item, size_t size);
    void *context;
} W1SaveReader;
typedef struct {
    int (*write)(void *context, const void *item, size_t size);
    void *context;
} W1SaveWriter;

int16_t w1_load_saved_game(const char *path, W1Edition edition, W1SavedGame *state);
int16_t w1_read_saved_game(FILE *file, W1Edition edition, W1SavedGame *state);
int16_t w1_read_saved_game_from(const W1SaveReader *reader, W1Edition edition, W1SavedGame *state);
int16_t w1_load_campaign_slot(unsigned slot, W1Edition edition, W1SavedGame *state);
int16_t w1_write_saved_game(FILE *file, W1Edition edition, const W1SavedGame *state);
int16_t w1_write_saved_game_to(const W1SaveWriter *writer, W1Edition edition, const W1SavedGame *state);
int w1_write_save_slot(unsigned index, W1Edition edition, const W1SavedGame *state);
int w1_write_new_save(const char *path, W1Edition edition, const W1SavedGame *state);

#endif
