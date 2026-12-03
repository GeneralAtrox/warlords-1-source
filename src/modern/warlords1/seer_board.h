#ifndef WARLORDS1_SEER_BOARD_H
#define WARLORDS1_SEER_BOARD_H
#include "seer_advice.h"

typedef struct {
    char guardians[12][16], factions[9][20];
} W1AdviceNames;

void w1_show_advice_choices(const W1Inventory *inventory, const W1SeerAdvice *advice,
                            char message[79], const char **first, const char **second, const char **third);
int w1_handle_advice_key(W1PlayerOrders *orders, W1SeerAdvice *advice, unsigned key,
                         const W1AdviceNames *names, char message[79]);
unsigned w1_advice_click(W1AdviceMode mode, int pixel_x, int pixel_y);
#endif
