#ifndef WARLORDS1_FACTION_OPTIONS_H
#define WARLORDS1_FACTION_OPTIONS_H

#include "savegame.h"
#include "picture.h"

enum {
    W1_OPTIONS_OBSERVE = 0x43, W1_OPTIONS_HUMAN = 0x4b,
    W1_OPTIONS_INTENSE = 0x53, W1_OPTIONS_ENHANCE = 0x54, W1_OPTIONS_OK = 0x6a
};

typedef struct {
    int active;
    unsigned focus;
    int16_t computer_level[8];
} W1FactionOptions;

void w1_open_faction_options(W1FactionOptions *panel, const W1SavedGame *game);
int w1_apply_faction_option(W1FactionOptions *panel, W1SavedGame *game, unsigned control);

void w1_move_option_focus(W1FactionOptions *panel, unsigned key);
unsigned w1_faction_option_at(int x, int y);
void w1_draw_faction_options(const W1FactionOptions *panel, const W1SavedGame *game, W1Picture *screen,
                             const W1Picture *font, const char factions[8][20]);

#endif
