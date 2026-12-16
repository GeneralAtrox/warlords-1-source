#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "battle_animation.h"
#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r10a.h"
#include "hooks_r6_g2.h"
#include "hooks_r6_g3.h"
#include "hooks_r6g1.h"
#include "hooks_r7_g5.h"
#include "war_report.h"

/* Block-form wrappers (retail 2.10) over the live battle presentation and the timed wait. */

W1C_CALLEE_HOOK(uint16_t, w1c_clock_p3a, (int16_t mode, uint8_t *unused_out))
W1C_CALLEE_HOOK(void, w1c_flash_casualty_p3a, (uint16_t x, uint16_t y))
W1C_CALLEE_HOOK(void, w1c_open_battle_window_p3a, (void))

static uint32_t wait_ticks_p3a(void)
{
    uint8_t ticks[4] = {0};
    (void)W1C_CALL(w1c_clock_p3a)(0, ticks);
    return (uint32_t)w1b_word(ticks, 0, 0) | (uint32_t)w1b_word(ticks, 0, 2) << 16;
}

static void wait_refresh_p3a(void *context)
{
    (void)context;
    W1C_CALL(w1c_refresh_input_cursor_g3)();
}

static int wait_poll_p3a(void *context)
{
    uint8_t event[16] = {0};
    (void)context;
    W1C_CALL(w1c_dequeue_window_event_g5)(0xffff, 0xffff, event);
    return w1b_word(event, 0, 0) != 0;
}

/* 1c65:01bf. */
void w1b_wait_for_input_or_timeout(int16_t ticks)
{
    w1_wait_for_input_or_timeout(ticks, wait_ticks_p3a, wait_poll_p3a, wait_refresh_p3a, 0);
}

typedef struct {
    const uint8_t *x, *y;
    int16_t sound;
} W1CasualtyBlocks;

static void casualty_sound(void *context)
{
    (void)context;
    W1C_CALL(w1c_play_feedback_tone_g1)();
}

static void casualty_wait(void *context, int16_t ticks)
{
    (void)context;
    W1C_CALL(w1c_wait_message_r10a)(ticks);
}

static void casualty_flash(void *context, W1BattlePoint point)
{
    const W1CasualtyBlocks *blocks = context;
    uint16_t at = (uint16_t)(2 * ((point.attacking ? 32 : 0) + point.index));
    W1C_CALL(w1c_flash_casualty_p3a)(w1b_word(blocks->x, 0, at), w1b_word(blocks->y, 0, at));
}

/* 1ae7:0084. neutral non-zero flashes one side whole: the defenders when defenders_lost is 1, else the
   attackers. x and y are the forty formation coordinates at ds:ad7ch and ds:adceh. */
uint16_t w1b_animate_battle_casualties(int16_t neutral, int16_t defenders_lost, const uint8_t *order,
                                       const uint8_t *order_count, const uint8_t *attack_count,
                                       const uint8_t *record, const uint8_t *sound, const uint8_t *x,
                                       const uint8_t *y)
{
    static const W1BattleAnimation animation = {casualty_sound, casualty_wait, casualty_flash};
    W1CasualtyBlocks blocks = {x, y, (int16_t)w1b_word(sound, 0, 0)};
    W1BattleReport report;

    memset(&report, 0, sizeof report);
    if (!neutral) {
        report.casualty_count = (int16_t)w1b_word(order_count, 0, 0);
        for (int i = 0; i < report.casualty_count && i < 40; ++i)
            report.casualty_order[i] = w1b_word(order, 0, (uint16_t)(2 * i)) == 1;
    }
    w1_animate_battle_casualties(&report, (int16_t)w1b_word(attack_count, 0, 0), (int8_t)record[0x18],
                                 neutral ? defenders_lost == 1 : -1, blocks.sound != 0, &animation, &blocks);
    return 1;
}

typedef struct {
    uint8_t *x, *y;
    const uint8_t *types, *sides, *attack_types, *attack_sides;
} W1FormationBlocks;

/* The original records each position, then copies the 32 by 14 icon cell (type column, side row). */
static void formation_icon(void *context, W1BattlePoint point, int generic)
{
    const W1FormationBlocks *blocks = context;
    uint16_t at = (uint16_t)(2 * point.index), slot = (uint16_t)(at + (point.attacking ? 64 : 0));
    const uint8_t *types = point.attacking ? blocks->attack_types : blocks->types;
    const uint8_t *sides = point.attacking ? blocks->attack_sides : blocks->sides;
    uint16_t source_x = generic ? 0x40 : (uint16_t)(w1b_word(types, 0, at) << 5);
    uint16_t source_y = generic ? 0x70 : (uint16_t)(w1b_word(sides, 0, at) * 14);
    uint64_t rectangle = 0;

    w1b_put(blocks->x, 0, slot, (uint16_t)point.x);
    w1b_put(blocks->y, 0, slot, (uint16_t)point.y);
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, source_x, source_y, 0x20, 0xe);
    W1C_CALL(w1c_draw_masked_sprite_g2)(W1C_ARMIES, &rectangle, point.x, point.y, W1C_ARMY_MASK, (uint16_t)rectangle,
                                        (uint16_t)(rectangle >> 16));
}

/* 1ae7:021c. neutral non-zero takes the defender count from the city record and draws stand-in icons. */
uint16_t w1b_draw_battle_formations(int16_t neutral, const uint8_t *record, const uint8_t *defend_count,
                                    const uint8_t *attack_count, uint8_t *neutral_side, uint8_t *total,
                                    uint8_t *x, uint8_t *y, const uint8_t *types, const uint8_t *sides,
                                    const uint8_t *attack_types, const uint8_t *attack_sides)
{
    W1FormationBlocks blocks = {x, y, types, sides, attack_types, attack_sides};
    int defenders, attackers;

    W1C_CALL(w1c_open_battle_window_p3a)();
    defenders = neutral ? (int8_t)record[0x18] : (int16_t)w1b_word(defend_count, 0, 0);
    attackers = (int16_t)w1b_word(attack_count, 0, 0);
    if (neutral) w1b_put(neutral_side, 0, 0, 8);
    w1b_put(total, 0, 0, (uint16_t)(attackers + defenders));
    memset(x, 0xff, 80);
    memset(y, 0xff, 80);
    w1_draw_battle_formations(attackers, defenders, neutral != 0, formation_icon, &blocks);
    return 1;
}
