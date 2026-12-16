#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "block_io.h"
#include "block_words.h"
#include "computer/city_strategy.h"
#include "construction.h"
#include "hooks_group2.h"
#include "hooks_r10c.h"
#include "hooks_r5_g2.h"
#include "hooks_r6_g3.h"
#include "hooks_r6g1.h"
#include "hooks_r7_g4.h"
#include "hooks_r7_g5.h"
#include "hooks_r7_g7.h"
#include "hooks_r7_g8.h"
#include "hooks_r9e.h"

/* Block-form wrappers (lane 4B, retail 2.10) over the live razing functions. The 80 city records at ds:4632h are
   100 bytes each and match W1ProductionCity byte for byte; `income` is the eight words at ds:20ceh, `counts` the
   city counts at ds:20aeh, `players` the player records from ds:20deh (20 bytes each, W1SavedPlayer), `hostility`
   the 8 x 8 words at ds:b804h and `side` the word ds:7ea6h. `tiles` is the map from offset 42h (109 words a row);
   the original reads it through the segment word ds:9398h, the tower path through the literal segment 409dh. */

/* 1312:2016 notice and 2d3c:083a status line with the text compared: a pointer into the strings from ds:7532h or a
   local formatted by the run-time sprintf. */
W1C_CALLEE_HOOK(void, w1c_notice_p3c7, (uint8_t *text))
W1C_CALLEE_HOOK(uint16_t, w1c_status_p3c7, (uint8_t *text))

static W1SavedGame raze_game_p3c7;

static void load_raze_p3c7(uint8_t *tiles, const uint8_t *cities, const uint8_t *side, const uint8_t *income,
                           const uint8_t *counts, const uint8_t *players, const uint8_t *hostility)
{
    W1SavedGame *game = &raze_game_p3c7;

    memcpy(game->production.cities, cities, sizeof game->production.cities);
    game->production.tiles = (uint16_t *)(void *)tiles;
    game->production.player = (int16_t)w1b_word(side, 0, 0);
    memcpy(game->income, income, sizeof game->income);
    memcpy(game->city_counts, counts, sizeof game->city_counts);
    memcpy(game->player_records, players, sizeof game->player_records);
    memcpy(game->diplomacy.hostility, hostility, sizeof game->diplomacy.hostility);
}

static void store_raze_p3c7(uint8_t *cities, uint8_t *income, uint8_t *counts, uint8_t *players, uint8_t *hostility)
{
    W1SavedGame *game = &raze_game_p3c7;

    memcpy(cities, game->production.cities, sizeof game->production.cities);
    memcpy(income, game->income, sizeof game->income);
    memcpy(counts, game->city_counts, sizeof game->city_counts);
    memcpy(players, game->player_records, sizeof game->player_records);
    memcpy(hostility, game->diplomacy.hostility, sizeof game->diplomacy.hostility);
}

/* 3043:01d8. Razes the city whose corner is (x, y) (the highest-numbered record with x or x - 1 and y or y - 1):
   the live answer. Returns its number. */
int16_t w1b_raze_city(int16_t x, int16_t y, uint8_t *cities, uint8_t *tiles, const uint8_t *side, uint8_t *income,
                      uint8_t *counts, uint8_t *players, uint8_t *hostility)
{
    int16_t city;

    load_raze_p3c7(tiles, cities, side, income, counts, players, hostility);
    city = w1_raze_city(W1C_GAME_EDITION, &raze_game_p3c7, x, y);
    store_raze_p3c7(cities, income, counts, players, hostility);
    return city;
}

/* 3043:009a. The raze command with the retail board's picture and captions around the live change (action 9 is a
   tower, anything else a city): a tower becomes terrain 12, the view is redrawn and notice 7532h shows. A city
   is razed (the live answer, whose number names it), then the status line 754ah, the picture 0 from disk 2 on the
   two panels with the city's name (format 7559h) and sound 0, or just the redraw when the picture does not load;
   the pointer returns, the review is prepared (1, 1) and the name notice (format 7570h) shows. `strings` is the text from ds:7532h. The command panel
   is redrawn last. All callees original. */
void w1b_raze_fortification(int16_t x, int16_t y, int16_t action, uint8_t *cities, uint8_t *tiles,
                            const uint8_t *side, uint8_t *income, uint8_t *counts, uint8_t *players,
                            uint8_t *hostility, uint8_t *strings)
{
    W1ConstructionOrder order;
    uint8_t text[80];
    uint64_t rectangle = 0;
    int16_t city;
    int tower = action == 9;

    memset(text, 0, sizeof text);
    order.action = tower ? W1_RAZE_TOWER : W1_RAZE_CITY;
    order.x = x;
    order.y = y;
    order.city = 0;
    order.price = 0;
    load_raze_p3c7(tiles, cities, side, income, counts, players, hostility);
    city = w1_raze_fortification(&order, W1C_GAME_EDITION, &raze_game_p3c7);
    store_raze_p3c7(cities, income, counts, players, hostility);
    if (tower) {
        (void)W1C_CALL(w1c_redraw_tactical_view_g5)();
        W1C_CALL(w1c_notice_p3c7)(strings);
    } else {
        W1C_CALL(w1c_hide_pointer_g2)();
        (void)W1C_CALL(w1c_status_p3c7)(strings + (0x754a - 0x7532));
        W1C_CALL(w1c_wait_for_resource_disk_g1)(2);
        if (W1C_CALL(w1c_load_retail_dialog_picture_r9e)(0) != 0) {
            (void)W1C_CALL(w1c_sprintf_r10c)(text, 0x7559, (uint16_t)(100 * city + 0x4636));
            (void)W1C_CALL(w1c_status_p3c7)(text);
            (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0, 0, 0x168, 0xa0);
            W1C_CALL(w1c_copy_picture_to_window_g2)(0x2ee, &rectangle, 8, 5);
            (void)W1C_CALL(w1c_release_picture_planes_g1)((uint8_t *)w1_near_pointer(0x2ee));
            W1C_CALL(w1c_dispatch_sound_g7)(0);
        } else {
            (void)W1C_CALL(w1c_redraw_tactical_view_g5)();
        }
        W1C_CALL(w1c_restore_pointer_g2)();
        W1C_CALL(w1c_prepare_review_g8)(1, 1);
        (void)W1C_CALL(w1c_sprintf_r10c)(text, 0x7570, (uint16_t)(100 * city + 0x4636));
        W1C_CALL(w1c_notice_p3c7)(text);
        (void)W1C_CALL(w1c_redraw_tactical_view_g5)();
    }
    W1C_CALL(w1c_redraw_command_panel_g3)();
}
