#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "alert_sound.h"
#include "army_cycle.h"
#include "block_io.h"
#include "player_orders.h"
#include "seer_advice.h"
#include "warlords1.h"

/* Block-form wrappers that let the checker prove already-rebuilt modern functions against the retail 2.10
   original (tools/check_function.py). Each takes the original's arguments and DGROUP blocks, converts them to
   the modern structs, calls the modern function and writes the result back in the original byte layout. */

int selection_cursor_in_view(int column, int row);

static uint16_t word_of(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static void put_word_of(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

/* A far pointer cell (offset, segment): zero in both words is a null pointer. */
static void *far_of(const uint8_t *cell)
{
    uint16_t offset = word_of(cell), segment = word_of(cell + 2);

    if (offset == 0 && segment == 0) {
        return NULL;
    }
    return w1_dos_pointer(segment, offset);
}

/* 39e5:2c80. The seed goes to the low word of the generator state (ds:8fa2) and the high word is cleared. */
void w1b_ms_srand(uint8_t *state, uint16_t seed)
{
    uint32_t rng = UINT32_C(0xdeadbeef);

    w1_ms_srand(&rng, seed);
    put_word_of(state, (uint16_t)rng);
    put_word_of(state + 2, (uint16_t)(rng >> 16));
}

/* 1698:0026. The word at `enabled` flips; the menu text pointer at ds:1cc6 becomes the offset of the string the
   modern function returns, found among the original's two strings at ds:1f5a (" Sound Off", " Sound On "). */
void w1b_toggle_sound(uint8_t *enabled, uint8_t *menu_pointer, const uint8_t *strings)
{
    int16_t flag = (int16_t)word_of(enabled);
    const char *text = w1_toggle_sound(&flag);
    uint16_t offset = 0xffffu;

    if (strcmp(text, (const char *)strings) == 0) {
        offset = W1C_ADDR(0x1f5a, 0x1692);
    } else if (strcmp(text, (const char *)strings + 11) == 0) {
        offset = W1C_ADDR(0x1f65, 0x169d);
    }
    put_word_of(enabled, (uint16_t)flag);
    put_word_of(menu_pointer, offset);
}

/* 19d8:0372. The cursor cell is the tile relative to the viewport's left (ds:b712) and top (ds:ad60). */
uint16_t w1b_selection_cursor_in_view(int16_t x, int16_t y, const uint8_t *left, const uint8_t *top)
{
    return (uint16_t)selection_cursor_in_view(x - (int16_t)word_of(left), y - (int16_t)word_of(top));
}

/* 1c8b:0004. Clears "done" (flags bit 6) and "visited" (secondary bit 1) on the current player's armies (pool at
   segment ds:92f2, count ds:acc8, side ds:7ea6) and loads the cycle origin from the side's table entries
   (x ds:377e, y ds:378e); the third table word (ds:379e into ds:37b2) has no modern field, the wrapper copies it. */
uint16_t w1b_begin_group_cycle(uint8_t *pool, const uint8_t *count, const uint8_t *side, uint8_t *cycle,
                               const uint8_t *third_table)
{
    static W1Production world;
    W1ArmyCycle origin = {0, 0};

    world.armies = (W1Army *)pool;
    world.high_water = (int16_t)word_of(count);
    world.player = (int16_t)word_of(side);
    w1_begin_group_cycle(&world);
    w1_set_cycle_origin(&origin, world.player);
    put_word_of(cycle, (uint16_t)origin.x);
    put_word_of(cycle + 2, (uint16_t)origin.y);
    put_word_of(cycle + 4, word_of(third_table + 2 * (unsigned)world.player));
    return 1;
}

/* 1c8b:043a. leader far pointer ds:b2e2, the eight stack pointers at ds:b2ba, group mode word ds:377c. */
uint16_t w1b_mark_group_done(const uint8_t *leader, const uint8_t *slots, const uint8_t *group)
{
    W1PlayerOrders orders;
    int i;

    memset(&orders, 0, sizeof orders);
    orders.selection.leader = (W1Army *)far_of(leader);
    for (i = 0; i < 8; ++i) {
        orders.selection.slot[i] = (W1Army *)far_of(slots + 4 * i);
    }
    orders.selection.group_active = (int16_t)word_of(group);
    return (uint16_t)w1_mark_group_done(&orders);
}

/* 307e:0f6b. Items 14 x 30 bytes at ds:217e; the list's count ds:a86a, ids ds:a97a (words) and name pointers
   ds:ae34 (near offsets of the item records); the advice mode word ds:b32c becomes 1. The modern function
   answers only a question-mode advice (3), so the specs seed 3. */
uint16_t w1b_list_advice_items(const uint8_t *items, uint8_t *count, uint8_t *ids, uint8_t *pointers,
                               uint8_t *mode)
{
    static W1SavedGame game;
    W1PlayerOrders orders;
    W1SeerAdvice advice;
    int16_t result, i;

    memset(&orders, 0, sizeof orders);
    memset(&advice, 0, sizeof advice);
    memcpy(game.inventory.items, items, sizeof game.inventory.items);
    orders.game = &game;
    advice.mode = (W1AdviceMode)word_of(mode);
    result = (int16_t)w1_list_advice_items(&orders, &advice);
    put_word_of(mode, (uint16_t)advice.mode);
    if (result) {
        put_word_of(count, (uint16_t)game.inventory.list.count);
        for (i = 0; i < game.inventory.list.count; ++i) {
            put_word_of(ids + 2 * i, (uint16_t)game.inventory.list.ids[i]);
            put_word_of(pointers + 2 * i,
                        (uint16_t)(W1C_ADDR(0x217e, 0x187a) + (game.inventory.list.names[i] - (const char *)game.inventory.items)));
        }
    }
    return (uint16_t)result;
}
