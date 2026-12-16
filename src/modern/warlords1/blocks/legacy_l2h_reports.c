#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "block_words.h"
#include "economy.h"
#include "endgame.h"
#include "hooks_l2h.h"
#include "hooks_r10a.h"
#include "hooks_r5g1.h"
#include "hooks_r7_g7.h"
#include "hooks_r7_g8.h"
#include "savegame.h"

/* Legacy list 2h (retail 2.10): finances and the strategic reports of segment 2e41. The 80 city records at
   ds:4632h (100 bytes) match W1ProductionCity; army records (24 bytes, W1Army) are in segment 38f4h as emulated. */

static W1SavedGame report_game;

/* 2e41:01de. Wrapper over modern w1_recalculate_side_finances: the upkeep (ds:20beh) and income (ds:20ceh) words of
   `side` become the sums over its first `count` (ds:acc8h) armies' upkeep bytes and its cities' income words. */
void w1b_recalculate_side_finances_l2h(int16_t side, uint8_t *upkeep, uint8_t *income, const uint8_t *count,
                                       uint8_t *armies, const uint8_t *cities)
{
    W1Production *world = &report_game.production;

    memcpy(world->cities, cities, sizeof world->cities);
    world->armies = (W1Army *)(void *)armies;
    world->high_water = (int16_t)w1b_word(count, 0, 0);
    w1_recalculate_side_finances(&report_game, side);
    w1b_put(upkeep, 0, (uint16_t)(2 * side), (uint16_t)world->upkeep[side]);
    w1b_put(income, 0, (uint16_t)(2 * side), (uint16_t)report_game.income[side]);
}

/* 2e41:0296. Every city in order: a neutral one (owner 15) gets the neutral marker blit (far pointer ds:a6b0h,
   sources ds:247ch and ds:248eh) only when its tile's low seven bits (map segment ds:938ch) are 12; the others go
   to the owner marker 2e41:032c(city record, owner). */
int16_t w1_draw_strategic_cities_l2h(const uint8_t *cities, const uint8_t *tiles, const uint8_t *source,
                                     const uint8_t *sheet)
{
    for (int16_t i = 0; i < 80; ++i) {
        const uint8_t *city = cities + 100 * i;
        int16_t x = (int16_t)w1b_word(city, 0, 0);
        int16_t y = (int16_t)w1b_word(city, 0, 2);

        if (city[0x19] == 15) {
            if ((tiles[(uint16_t)(0xda * y + 2 * x) + 0x42u] & 0x7f) == 12) {
                W1C_CALL(w1c_pin_blit8_g1)(W1C_ARMIES, (int16_t)w1b_word(source, 0, 0), (int16_t)w1b_word(sheet, 0, 0), 6, 3,
                                           W1C_TACTICAL, (int16_t)(2 * x + 2), (int16_t)(y + 2));
            }
        } else {
            W1C_CALL(w1c_draw_strategic_map_g8)((uint16_t)(W1C_ADDR(0x4632, 0x3a90) + 100 * i), (uint16_t)(int8_t)city[0x19]);
        }
    }
    return 1;
}

/* 2e41:0372. Cities report: each side's city count (ds:20aeh) times 500 over 80 (32-bit, signed) is its bar. */
int16_t w1_draw_cities_report_l2h(const uint8_t *counts)
{
    int16_t bars[8];

    W1C_CALL(w1c_prepare_review_r10a)(1, 0);
    W1C_CALL(w1c_clear_caption_r10a)();
    W1C_CALL(w1c_report_title_l2h)(W1C_ADDR(0x6c6b, 0x60d5));
    for (int i = 0; i < 8; ++i) {
        bars[i] = (int16_t)((int32_t)(int16_t)w1b_word(counts, 0, (uint16_t)(2 * i)) * 500 / 80);
    }
    W1C_CALL(w1c_hide_pointer_r10a)();
    for (int16_t i = 0; i < 8; ++i) {
        W1C_CALL(w1c_report_bar_l2h)(i, bars[i]);
    }
    W1C_CALL(w1c_restore_pointer_r10a)();
    W1C_CALL(w1c_war_notice_r10a)(0);
    W1C_CALL(w1c_redraw_panel_r10a)();
    return 1;
}

/* 2e41:0418. Armies report: each side's strength (2e41:069c(side, 1)) capped at 500 is its bar. */
int16_t w1_draw_armies_report_l2h(void)
{
    int16_t bars[8];

    W1C_CALL(w1c_prepare_review_r10a)(0, 0);
    W1C_CALL(w1c_clear_caption_r10a)();
    W1C_CALL(w1c_erase_strategic_focus_marker_g7)();
    W1C_CALL(w1c_report_title_l2h)(W1C_ADDR(0x6c72, 0x60dc));
    W1C_CALL(w1c_hide_pointer_r10a)();
    for (int16_t i = 0; i < 8; ++i) {
        bars[i] = W1C_CALL(w1c_side_strength_l2h)(i, 1);
        if (bars[i] > 500) {
            bars[i] = 500;
        }
    }
    for (int16_t i = 0; i < 8; ++i) {
        W1C_CALL(w1c_report_bar_l2h)(i, bars[i]);
    }
    W1C_CALL(w1c_restore_pointer_r10a)();
    W1C_CALL(w1c_war_notice_r10a)(0);
    W1C_CALL(w1c_redraw_panel_r10a)();
    W1C_CALL(w1c_prepare_review_r10a)(1, 1);
    return 1;
}

/* 2e41:0002. Winning report over modern w1_winning_scores: living sides (ds:2322h) score gold (ds:20e0h + 20 *
   side) plus upkeep (ds:20beh), five times income (ds:20ceh) and each owned city's defense times income, over 30,
   clamped to 1..500; the dead score 0. Each score goes to the bar 2e41:0bf6. */
int16_t w1b_winning_scores_l2h(const uint8_t *alive, const uint8_t *players, const uint8_t *upkeep,
                               const uint8_t *income, const uint8_t *cities)
{
    int16_t scores[8];

    memcpy(report_game.production.cities, cities, sizeof report_game.production.cities);
    for (int i = 0; i < 8; ++i) {
        report_game.alive[i] = (int16_t)w1b_word(alive, 0, (uint16_t)(2 * i));
        report_game.player_records[i].gold = (int16_t)w1b_word(players, 0, (uint16_t)(20 * i));
        report_game.production.upkeep[i] = (int16_t)w1b_word(upkeep, 0, (uint16_t)(2 * i));
        report_game.income[i] = (int16_t)w1b_word(income, 0, (uint16_t)(2 * i));
    }
    W1C_CALL(w1c_prepare_review_r10a)(1, 1);
    W1C_CALL(w1c_clear_caption_r10a)();
    W1C_CALL(w1c_report_title_l2h)(W1C_ADDR(0x6c24, 0x608e));
    w1_winning_scores(&report_game, scores);
    for (int16_t i = 0; i < 8; ++i) {
        W1C_CALL(w1c_report_bar_l2h)(i, scores[i]);
    }
    W1C_CALL(w1c_war_notice_r10a)(0);
    W1C_CALL(w1c_redraw_panel_r10a)();
    return 1;
}
