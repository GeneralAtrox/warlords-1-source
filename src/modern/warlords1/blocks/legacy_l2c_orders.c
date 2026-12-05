#include <stdint.h>
#include <string.h>

#include "army_commands.h"
#include "army_cycle.h"
#include "block_io.h"
#include "computer/ai_movement.h"
#include "hooks_r7_g5.h"
#include "player_orders.h"
#include "warlords1.h"

/* Block-form wrappers (legacy list 2, part 3, retail 2.10) that put already-rebuilt modern board-order functions
   through the shared checker. Pool records are the 24-byte army records at 48f4:0 (far pointers are offset, segment). */

static uint16_t word_of(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static void put_word_of(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

static W1Army *far_of(const uint8_t *cell)
{
    uint16_t offset = word_of(cell), segment = word_of(cell + 2);

    if (offset == 0 && segment == 0) {
        return NULL;
    }
    return (W1Army *)w1_dos_pointer(segment, offset);
}

/* 1a12:0b1c. Direction 0 up (focus y, ds:af04, down by 8, floor 0), 1 down (up by 8, cap 93h), 2 left (focus x,
   ds:af00, by 9, floor 0), 3 right (cap 99); then the tactical view is redrawn (1a12:0214, original). */
uint16_t w1b_page_map(int16_t direction, uint8_t *focus_x, uint8_t *focus_y)
{
    W1Viewport view;

    memset(&view, 0, sizeof view);
    view.x = (int16_t)word_of(focus_x);
    view.y = (int16_t)word_of(focus_y);
    if ((unsigned)direction < 4) {
        w1_page_map(&view, (W1MapPage)direction);
    }
    put_word_of(focus_x, (uint16_t)view.x);
    put_word_of(focus_y, (uint16_t)view.y);
    (void)W1C_CALL(w1c_redraw_tactical_view_g5)();
    return 1;
}

/* 1cdf:07b2. The eight far pointers at ds:b2ba are the selected stack; the cost table is ds:37b4 (16 rows of 12
   words); results: the count ds:ad5e, the group's moves ds:b716 and its 12 costs at ds:cfa8. */
uint16_t w1b_calculate_group_travel(const uint8_t *slots, const uint8_t *costs, uint8_t *count, uint8_t *moves,
                                    uint8_t *group_costs)
{
    static W1SavedGame game;
    static W1PlayerRules rules;
    W1Selection selection;
    int i;

    memset(&selection, 0, sizeof selection);
    for (i = 0; i < 8; ++i) {
        selection.slot[i] = far_of(slots + 4 * i);
    }
    memcpy(rules.costs, costs, sizeof rules.costs);
    w1_calculate_group_travel(&game, &rules, &selection);
    put_word_of(count, (uint16_t)game.group_count);
    put_word_of(moves, (uint16_t)game.group_moves);
    for (i = 0; i < 12; ++i) {
        put_word_of(group_costs + 2 * i, (uint16_t)game.group_costs[i]);
    }
    return 1;
}

/* 1cdf:06c2. The nine tiles around (x, y) (offsets from the tables at ds:3a30 and ds:3a42) that are not another
   side's and whose terrain class (ds:3934) is 9 become the side's (ds:7ea6) plus two; the map is the segment
   ds:92ca (tile word at 42h + 0DAh * y + 2 * x). */
uint16_t w1b_claim_nearby_towers(int16_t x, int16_t y, const uint8_t *side, uint8_t *map, const uint8_t *terrain)
{
    int16_t classes[128];
    int i;

    for (i = 0; i < 128; ++i) {
        classes[i] = (int16_t)word_of(terrain + 2 * i);
    }
    return (uint16_t)w1_claim_nearby_towers((uint16_t *)(void *)(map + 0x42), classes, (int16_t)word_of(side), x, y);
}

/* 1c8b:049c. Flags the selection (leader ds:b2e2, the eight stack pointers ds:b2ba) and finds its hero: the group
   word ds:377c, and the hero's far pointer ds:b2b6. */
uint16_t w1b_mark_player_selection(int16_t group, const uint8_t *leader, const uint8_t *slots, uint8_t *mode,
                                   uint8_t *hero)
{
    W1PlayerOrders orders;
    int i;

    memset(&orders, 0, sizeof orders);
    orders.selection.leader = far_of(leader);
    for (i = 0; i < 8; ++i) {
        orders.selection.slot[i] = far_of(slots + 4 * i);
    }
    w1_mark_player_selection(&orders, group);
    put_word_of(mode, (uint16_t)orders.selection.group_active);
    put_word_of(hero, 0);
    put_word_of(hero + 2, 0);
    if (orders.hero) {
        if (!group) {
            memcpy(hero, leader, 4);
        } else {
            for (i = 7; i >= 0; --i) {
                if (orders.selection.slot[i] == orders.hero) {
                    memcpy(hero, slots + 4 * i, 4);
                }
            }
        }
    }
    return 1;
}

/* 1c8b:013e. The side's (ds:7ea6) nearest ready army record (pool at 48f4:0, count ds:acc8), searching from the
   cycle point (ds:37ae, ds:37b0); returns its near offset, 0 when none. */
uint16_t w1b_find_next_group(uint8_t *pool, const uint8_t *count, const uint8_t *side, uint8_t *cycle)
{
    static W1Production world;
    W1ArmyCycle point;
    W1Army *found;

    memset(&world, 0, sizeof world);
    world.armies = (W1Army *)(void *)pool;
    world.high_water = (int16_t)word_of(count);
    world.player = (int16_t)(int8_t)side[0];
    point.x = (int16_t)word_of(cycle);
    point.y = (int16_t)word_of(cycle + 2);
    found = find_next_group(&world, &point);
    put_word_of(cycle, (uint16_t)point.x);
    put_word_of(cycle + 2, (uint16_t)point.y);
    return found ? (uint16_t)((uint8_t *)found - pool) : 0;
}
