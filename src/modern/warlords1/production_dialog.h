#ifndef WARLORDS1_PRODUCTION_DIALOG_H
#define WARLORDS1_PRODUCTION_DIALOG_H

#include "savegame.h"

typedef struct {
    char units[16][24], messages[6][64];
} W1ProductionText;

enum W1ProductionChoice {
    W1_REPEAT_UNIT = 0x17, W1_STOP_PRODUCTION = 0x18, W1_REPEAT_REMAINING = 0x19,
    W1_ACKNOWLEDGE_NOTICE
};

typedef struct {
    W1ProductionReport report;
    const char *insufficient_gold;
    char message[100];
    int16_t next_city;
    int notice, awaiting_order, repeat_remaining, resume_after_order;
    int16_t map_cities[2];
    uint8_t map_markers[2], map_mark_count;
} W1HumanProduction;

/* The local text table must remain available for the lifetime of the dialog. */
int w1_open_production_dialog(W1HumanProduction *dialog, const W1ProductionText *text);
/* Both calls return one while the human player has an outstanding choice or notice. */
int w1_begin_production_reports(W1HumanProduction *dialog, W1Edition edition, W1SavedGame *game);
int w1_answer_production_report(W1HumanProduction *dialog, W1Edition edition, W1SavedGame *game,
                                enum W1ProductionChoice choice);
#endif
