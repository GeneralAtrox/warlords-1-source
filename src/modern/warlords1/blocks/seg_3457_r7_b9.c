#include <stdint.h>
#include "block_edition.h"

#include "block_io.h"
#include "block_words.h"
#include "hooks_r6_g3.h"
#include "hooks_r7_g9.h"

/* Window events (segment 3457). The queue is a near-pointer list at ds:a4ce (count, head, tail); a node is
   (payload, next, previous) and a payload a 16-byte event: word 0 kind, 1 and 2 the arguments, 3 the elapsed
   milliseconds, 4 the second argument again, 5 and 6 the pointer position, 7 the mouse and key state. */

static void put16(uint8_t *p, uint16_t at, uint16_t value)
{
    p[at] = (uint8_t)value;
    p[at + 1u] = (uint8_t)(value >> 8);
}

static uint16_t get16(const uint8_t *p, uint16_t at)
{
    return (uint16_t)((uint16_t)p[at] | ((uint16_t)p[at + 1u] << 8));
}

/* 3457:0202. Fill the 16-byte record `event` (near offset `event_offset`, which is returned): the kind and the two
   arguments, the elapsed milliseconds (39e5:2ade), the second argument again, the pointer position (17f0:0648) and
   the state word: the mouse buttons (17f0:0554) set 80h (left) and 40h (right); the keyboard flags (39e5:2ede with
   operation 2) set 200h (bits 0 or 1), 100h (bit 2), 800h, 1000h and 2000h (bits 3 to 5) and 400h (bit 6). */
uint16_t w1_build_window_event(uint8_t *event, uint16_t kind, uint16_t arg1, uint16_t arg2, uint16_t event_offset)
{
    uint16_t mouse;
    uint16_t key;
    uint16_t state;
    uint32_t elapsed;

    put16(event, 0, kind);
    put16(event, 2, arg1);
    put16(event, 4, arg2);
    elapsed = W1C_CALL(w1c_elapsed_long_g9)();
    put16(event, 6, (uint16_t)elapsed);
    put16(event, 8, (uint16_t)(elapsed >> 16));
    W1C_CALL(w1c_pointer_position_g3)(event + 10);
    mouse = W1C_CALL(w1c_mouse_buttons_g3)();
    key = W1C_CALL(w1c_bios_key_g3)(2);
    state = (uint16_t)(((mouse & 1u) != 0 ? 0x80u : 0u) | ((mouse & 2u) != 0 ? 0x40u : 0u) |
                       ((key & 3u) != 0 ? 0x200u : 0u) | ((key & 4u) != 0 ? 0x100u : 0u) |
                       ((key & 8u) != 0 ? 0x800u : 0u) | ((key & 0x10u) != 0 ? 0x1000u : 0u) |
                       ((key & 0x20u) != 0 ? 0x2000u : 0u) | ((key & 0x40u) != 0 ? 0x400u : 0u));
    put16(event, 14, state);
    return event_offset;
}

/* 3457:01b4. Post an event: refused (0) when the queue (count word at its start, a signed compare) already holds
   more than 30 and the kind meets mask 039eh; otherwise the record is built (3457:0202) in a local and appended
   to the queue (349e:000e); 1 when the append gave a node. */
uint8_t w1_post_window_event(uint16_t kind, uint16_t low, uint16_t high, const uint8_t *queue)
{
    uint8_t payload[16];

    if (0x1e < (int16_t)get16(queue, 0) && (kind & 0x39eu) != 0) {
        return 0;
    }
    (void)W1C_CALL(w1c_build_event_g3)(payload, kind, low, high);
    return (uint8_t)(W1C_CALL(w1c_append_payload_g3)(W1C_ADDR(0xa4ceu, 0x96e4u), payload, 0x10) != 0);
}

/* 3457:0100. Poll the pointer and keyboard and post what changed: the buttons (17f0:0554) against the two latch
   words at ds:85e8 (left) and 85ea (right): a change, or a latch word with a non-boolean value, posts kind 1 or 2
   (left down or up) and 3 or 4 (right); the latches are stored; then one pending key (39e5:23a2, 39e5:23b6) posts
   kind 7 with the key (an extended key, read twice, gets bit 8) and its sign word. */
void w1_collect_window_events(uint8_t *latch_left, uint8_t *latch_right)
{
    const uint16_t buttons = W1C_CALL(w1c_mouse_buttons_g3)();
    const uint16_t left = (uint16_t)((buttons & 1u) != 0);
    const uint16_t right = (uint16_t)((buttons & 2u) != 0);

    if (left != get16(latch_left, 0)) {
        (void)W1C_CALL(w1c_post_event_g3)(left == 0 ? 2u : 1u, 0, 0);
    }
    if (right != get16(latch_right, 0)) {
        (void)W1C_CALL(w1c_post_event_g3)(right == 0 ? 4u : 3u, 0, 0);
    }
    put16(latch_left, 0, left);
    put16(latch_right, 0, right);
    if (W1C_CALL(w1c_key_ready_g3)() != 0) {
        uint16_t key = W1C_CALL(w1c_key_read_g3)();

        if (key == 0) {
            key = (uint16_t)(W1C_CALL(w1c_key_read_g3)() | 0x100u);
        }
        (void)W1C_CALL(w1c_post_event_g3)(7, key, (int16_t)key < 0 ? 0xffffu : 0u);
    }
}

/* 3457:006c. Collect events (3457:0100), then walk the queue (ds:a4ce, head word at a4d0) from its head: a node
   whose record's kind (the first byte, low five bits) is set in `low_filter`, or is kind 15 with `high_filter`
   non-zero (the shifted bit is sign-extended through a 16-bit word), hands its 16 record bytes to `event` and the
   function returns 1; with `consume` set every skipped node and the match is removed (349e:00f8) first. An empty
   walk fills `event` through the event builder (kind 0, arguments 0) and returns 0. */
uint16_t w1_find_window_event(uint16_t low_filter, uint16_t high_filter, uint8_t *event, int16_t consume,
                              const uint8_t *queue)
{
    uint16_t node_offset;

    W1C_CALL(w1c_collect_events_g3)();
    node_offset = get16(queue, 2);
    while (node_offset != 0) {
        const uint8_t *node = (const uint8_t *)w1_near_pointer(node_offset);
        const uint8_t *record = (const uint8_t *)w1_near_pointer(get16(node, 0));
        const uint16_t bit = (uint16_t)(1u << (record[0] & 0x1fu));
        uint16_t i;

        if ((((int16_t)bit >> 15) & (int16_t)high_filter) != 0 || (bit & low_filter) != 0) {
            for (i = 0; i < 16u; ++i) {
                event[i] = record[i];
            }
            if (consume != 0) {
                W1C_CALL(w1c_remove_list_node_g3)(W1C_ADDR(0xa4ceu, 0x96e4u), node_offset);
            }
            return 1;
        }
        if (consume != 0) {
            W1C_CALL(w1c_remove_list_node_g3)(W1C_ADDR(0xa4ceu, 0x96e4u), node_offset);
        }
        node_offset = get16(node, 2);
    }
    (void)W1C_CALL(w1c_build_event_g3)(event, 0, 0, 0);
    return 0;
}
