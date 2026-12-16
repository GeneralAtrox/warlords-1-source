#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "army_commands.h"
#include "block_io.h"
#include "block_words.h"
#include "city_reinforcements.h"
#include "hooks_r10a.h"
#include "production.h"
#include "savegame.h"
#include "warlords1.h"

/* Block-form wrappers (legacy list 2g, retail 2.10), second file: the disband request, the army name and the AI's
   quick defender, with the original dialog and queue callees called (pinned in the specs) as the original does. */

/* 29b2:0278: queue a unit in an AI city (city, vector flag, destination city, unit type). */
W1C_CALLEE_HOOK(int16_t, w1c_queue_ai_order_l2g, (int16_t city, int16_t vector, int16_t destination, int16_t type))

/* A far pointer cell (offset, segment): zero in both words is a null pointer. */
static void *far_cell(const uint8_t *cell)
{
    uint16_t offset = w1b_word(cell, 0, 0), segment = w1b_word(cell, 0, 2);

    return (offset == 0 && segment == 0) ? NULL : w1_dos_pointer(segment, offset);
}

/* 2b32:0812. The selected army (far pointer ds:b2e2h) or, in group mode (word ds:377ch), the eight stack pointers
   at ds:b2bah: anything but a hero is worth a disband question (dialog 10, returns 1); only heroes gets the war
   notice 4552h and a command panel redraw (returns 0); nothing selected returns 0 at once. */
uint16_t w1b_request_disband(const uint8_t *leader, const uint8_t *slots, const uint8_t *group)
{
    static W1SavedGame game;
    W1PlayerOrders orders;
    int i;

    memset(&orders, 0, sizeof orders);
    orders.game = &game;
    orders.selection.leader = (W1Army *)far_cell(leader);
    for (i = 0; i < 8; ++i) {
        orders.selection.slot[i] = (W1Army *)far_cell(slots + 4 * i);
    }
    orders.selection.group_active = (int16_t)w1b_word(group, 0, 0);
    switch (w1_request_disband(&orders)) {
    case W1_DISBAND_CONFIRM:
        W1C_CALL(w1c_open_dialog_r10a)(10);
        return 1;
    case W1_DISBAND_HERO_ONLY:
        W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0x4552, 0x39d4));
        W1C_CALL(w1c_redraw_panel_r10a)();
        return 0;
    default:
        return 0;
    }
}

/* 2b32:0632. The name of army `serial` of the city whose record is `city` (ds:4632h, 100 bytes; name at +4) and
   unit `type` (names are the near strings of the word table at ds:44f2h): "<city> 3rd <unit>" with the ordinal of
   the serial, or just the unit name for the special types from 10 on. Writes into `out` (80 bytes), returns 1. */
uint16_t w1b_format_army_name(int16_t serial, int16_t city, int16_t type, uint8_t *out, const uint8_t *cities,
                              const uint8_t *unit_table)
{
    const char *units[16];
    int i;

    for (i = 0; i < 16; ++i) {
        units[i] = (const char *)w1_near_pointer(w1b_word(unit_table, 0, (uint16_t)(2 * i)));
    }
    return (uint16_t)w1_format_army_name(serial, (const char *)(cities + 100 * city + 4), type, units,
                                         (char *)out, 80);
}

/* 29b2:0ac4. The quickest unit (fewest build days, then the strongest) among a city's available units, not of
   movement class 3 and, when the city's first preferred-unit word is set, only class 5; it is queued through the
   original 29b2:0278 (city, 0, 0, unit). The modern queue is run on a rich scratch game, and the unit it chose is
   read back from the city record. */
void w1b_queue_quick_defender(int16_t city, const uint8_t *cities, const uint8_t *movement)
{
    static W1SavedGame game;
    static W1ComputerContext ai;

    memset(&game, 0, sizeof game);
    memset(&ai, 0, sizeof ai);
    memcpy(&game.production.cities[city], cities + 100 * city, sizeof(W1ProductionCity));
    game.production.cities[city].unit_type = -77;
    game.production.player = 0;
    game.player_records[0].gold = 30000;
    memcpy(ai.movement, movement, sizeof ai.movement);
    w1_queue_quick_defender(&game, &ai, city);
    if (game.production.cities[city].unit_type != -77) {
        (void)W1C_CALL(w1c_queue_ai_order_l2g)(city, 0, 0, game.production.cities[city].unit_type);
    }
}

/* 29b2:0b8e. The strongest quick unit for the city: score 10 - strength + build days (class 5 units take a dice
   roll 1d2 off, original 1b90:0026 against the dice state at ds:8fa2h), best score, then strength, then cost; the
   choice is queued through original 29b2:0278 (city, vector flag, destination or 0, unit). */
void w1b_queue_strong_unit(int16_t city, int16_t destination, const uint8_t *cities, const uint8_t *movement,
                           uint8_t *dice)
{
    static W1SavedGame game;
    static W1ComputerContext ai;
    uint32_t rng = (uint32_t)w1b_word(dice, 0, 0) | ((uint32_t)w1b_word(dice, 0, 2) << 16);

    memset(&game, 0, sizeof game);
    memset(&ai, 0, sizeof ai);
    memcpy(&game.production.cities[city], cities + 100 * city, sizeof(W1ProductionCity));
    game.production.cities[city].unit_type = -77;
    game.player_records[0].gold = 30000;
    memcpy(ai.movement, movement, sizeof ai.movement);
    queue_strong_unit(&game, &ai, city, destination, 0, &rng);
    w1b_put(dice, 0, 0, (uint16_t)rng);
    w1b_put(dice, 0, 2, (uint16_t)(rng >> 16));
    if (game.production.cities[city].unit_type != -77) {
        (void)W1C_CALL(w1c_queue_ai_order_l2g)(city, destination != -1, destination != -1 ? destination : 0,
                                              game.production.cities[city].unit_type);
    }
}
