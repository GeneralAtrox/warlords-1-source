#include <stdint.h>
#include "block_edition.h"

#include "block_hooks.h"
#include "block_words.h"
#include "seg_hit.h"

/* Board control tables (segment 1312). DGROUP 9e74 holds a near pointer D to the current control descriptor:
   D+0 the button table (0x16-byte records: id, variant, state, visible, x, y, w, h, ...), D+2 the pointer-area
   table (0x0e-byte records: id, enabled, x, y, w, h, ...), D+4 and D+6 the addresses of the two count words.
   `board` is the block that starts at 9e74 and holds all of those. */

uint16_t w1_find_board_button_index(int16_t id, const uint8_t *board);

#define BOARD(address) w1b_word(board, 0x9e74u, (uint16_t)(address))
#define BOARD_PUT(address, value) w1b_put(board, 0x9e74u, (uint16_t)(address), (uint16_t)(value))
#define DESCRIPTOR BOARD(0x9e74u)
#define BUTTON_COUNT BOARD(BOARD(DESCRIPTOR + 4u))
#define AREA_COUNT BOARD(BOARD(DESCRIPTOR + 6u))

/* 1312:0a36. Ctrl+W arrives as the whole key word 0017h. */
uint8_t w1_is_reserved_control_w_key(int16_t key)
{
    return (uint8_t)(key == 0x17);
}

/* 1312:24ac. Called at the end of a human turn; does nothing. */
void w1_initialize_board_control_tables(void)
{
}

/* The first button record, in table order, whose id is `id`; 0 when the table is empty or has no such id. */
static uint16_t first_button(const uint8_t *board, int16_t id)
{
    if (BUTTON_COUNT == 0) {
        return 0;
    }
    uint16_t record = BOARD(DESCRIPTOR);
    for (uint16_t index = 0; index < BUTTON_COUNT; ++index, record = (uint16_t)(record + 0x16u)) {
        if (BOARD(record) == (uint16_t)id) {
            return record;
        }
    }
    return 0;
}

/* 1312:104e. Clears the state and visible words of every button and the enabled word of every pointer area. */
void w1_clear_board_controls(uint8_t *board)
{
    for (uint16_t count = BUTTON_COUNT; count != 0; --count) {
        uint16_t record = (uint16_t)(BOARD(DESCRIPTOR) + (uint16_t)(count - 1u) * 0x16u);
        BOARD_PUT(record + 6u, 0);
        BOARD_PUT(record + 4u, 0);
    }
    for (uint16_t count = AREA_COUNT; count != 0; --count) {
        uint16_t record = (uint16_t)(BOARD(DESCRIPTOR + 2u) + (uint16_t)(count - 1u) * W1C_ADDR(0x0eu, 0xcu));
        BOARD_PUT(record + 2u, 0);
    }
}

/* 1312:10c0. Hides (visible = 0) the first button with this id. */
void w1_hide_board_button(uint8_t *board, int16_t id)
{
    uint16_t record = first_button(board, id);
    if (record != 0) {
        BOARD_PUT(record + 6u, 0);
    }
}

/* 1312:19aa. Sets the variant word of the first button with this id; when it changes, visible is cleared. */
void w1_set_board_button_variant(uint8_t *board, int16_t id, int16_t variant)
{
    uint16_t record = first_button(board, id);
    if (record != 0 && BOARD(record + 2u) != (uint16_t)variant) {
        BOARD_PUT(record + 2u, variant);
        BOARD_PUT(record + 6u, 0);
    }
}

/* 1312:1a0c. The variant of the first button with this id. For an id that is absent from a non-empty table AX
   is left holding the table's count (the original's loop counter). */
int16_t w1_get_board_button_variant(const uint8_t *board, int16_t id)
{
    uint16_t record = first_button(board, id);
    return (int16_t)(record != 0 ? BOARD(record + 2u) : BUTTON_COUNT);
}

/* 1312:1a5c. Stores the state word of the first button with this id and marks it visible, without repainting. */
void w1_set_board_button_state_without_redraw(uint8_t *board, int16_t id, uint16_t state)
{
    uint16_t record = first_button(board, id);
    if (record != 0) {
        BOARD_PUT(record + 4u, state);
        BOARD_PUT(record + 6u, 1);
    }
}

/* 1312:1ab4. The state word of the first button with this id, 255 when there is none. */
int16_t w1_get_board_button_state(const uint8_t *board, int16_t id)
{
    uint16_t record = first_button(board, id);
    return (int16_t)(record != 0 ? BOARD(record + 4u) : 0xffu);
}

/* 1312:1bf8. With the mouse available (DGROUP 24b4 nonzero), finds the last visible button, in reverse table
   order, whose rectangle (words +8..+0e, moved by the window origin at [ae2e]+2/+4) holds the pointer. A hit
   stores its id at 0ba6 and the highlight colour 0f at 0ba8; no hit leaves 0ba6 and stores colour 3. Returns
   the table index of that id (0 for no hit). `pointer` starts at 24a8, `window` at ae2e, `selection` at 0ba6. */
uint16_t w1_find_board_button_under_pointer(const uint8_t *board, const uint8_t *pointer, const uint8_t *window,
                                            uint8_t *selection)
{
    if (w1b_word(pointer, 0x24a8u, 0x24b4u) == 0) {
        return 0;
    }
    uint16_t id = 0, colour = 3;
    uint16_t origin = w1b_word(window, 0xae2eu, 0xae2eu);
    for (uint16_t count = BUTTON_COUNT; count != 0;) {
        --count;
        uint16_t record = (uint16_t)(BOARD(DESCRIPTOR) + count * 0x16u);
        if (BOARD(record + 6u) == 0) {
            continue;
        }
        int16_t x = (int16_t)(uint16_t)(BOARD(record + 8u) + w1b_word(window, 0xae2eu, (uint16_t)(origin + 2u)));
        int16_t y = (int16_t)(uint16_t)(BOARD(record + 10u) + w1b_word(window, 0xae2eu, (uint16_t)(origin + 4u)));
        if (w1b_pointer_in_rectangle(pointer, x, y, (int16_t)BOARD(record + 12u), (int16_t)BOARD(record + 14u))) {
            colour = 0x0fu;
            id = BOARD(record);
            w1b_put(selection, 0x0ba6u, 0x0ba6u, id);
            break;
        }
    }
    w1b_put(selection, 0x0ba6u, 0x0ba8u, colour);
    return w1_find_board_button_index((int16_t)id, board);
}

/* 1312:1ca0. The id of the last enabled pointer area (reverse table order) whose rectangle (words +4..+0a,
   moved by the window origin) holds the pointer; 0 when none or the mouse is unavailable. */
uint16_t w1_find_board_area_under_pointer(const uint8_t *board, const uint8_t *pointer, const uint8_t *window)
{
    if (w1b_word(pointer, 0x24a8u, 0x24b4u) == 0) {
        return 0;
    }
    uint16_t origin = w1b_word(window, 0xae2eu, 0xae2eu);
    for (uint16_t count = AREA_COUNT; count != 0;) {
        --count;
        uint16_t record = (uint16_t)(BOARD(DESCRIPTOR + 2u) + count * W1C_ADDR(0x0eu, 0xcu));
        if (BOARD(record + 2u) == 0) {
            continue;
        }
        int16_t x = (int16_t)(uint16_t)(BOARD(record + 4u) + w1b_word(window, 0xae2eu, (uint16_t)(origin + 2u)));
        int16_t y = (int16_t)(uint16_t)(BOARD(record + 6u) + w1b_word(window, 0xae2eu, (uint16_t)(origin + 4u)));
        if (w1b_pointer_in_rectangle(pointer, x, y, (int16_t)BOARD(record + 8u), (int16_t)BOARD(record + 10u))) {
            return BOARD(record);
        }
    }
    return 0;
}

/* 1312:1d36 and 1d80. Set or clear the enabled word of the last pointer area, in reverse table order, with id. */
static void set_board_area_enabled(uint8_t *board, int16_t id, uint16_t enabled)
{
    for (uint16_t count = AREA_COUNT; count != 0;) {
        --count;
        uint16_t record = (uint16_t)(BOARD(DESCRIPTOR + 2u) + count * W1C_ADDR(0x0eu, 0xcu));
        if (BOARD(record) == (uint16_t)id) {
            BOARD_PUT(record + 2u, enabled);
            return;
        }
    }
}

void w1_enable_board_pointer_area(uint8_t *board, int16_t id)
{
    set_board_area_enabled(board, id, 1);
}

void w1_disable_board_pointer_area(uint8_t *board, int16_t id)
{
    set_board_area_enabled(board, id, 0);
}
