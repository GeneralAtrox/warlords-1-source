#include <stdint.h>

#include "block_io.h"
#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r5_g2.h"
#include "hooks_r5g1.h"
#include "hooks_r6_g2.h"
#include "hooks_r6g1.h"
#include "hooks_r7_g7.h"

/* Vector review details (segment 200c), round 7. */

#define CITY(cities, record, field) w1b_word((cities), 0x4632u, (uint16_t)(0x4632u + (record) + (field)))
#define CITY_BYTE(cities, record, field) ((const uint8_t *)(cities))[(uint16_t)(0x4632u + (record) - 0x4632u + (field))]
#define REVIEW(review, address) w1b_word((review), 0xa05au, (uint16_t)(address))
#define TABLE(table, address) w1b_word((table), 0x3becu, (uint16_t)(address))

static void label(int16_t x, int16_t y, uint16_t text, int16_t width)
{
    (void)W1C_CALL(w1c_draw_label_field_g2)(x, y, text, width);
}

/* 200c:0516. Refresh the vector review: the current city's name (the city table at ds:4632, 100 bytes per city, name at
   +4) and its destination's (or the empty text) in the two name fields, the destination button (69h) state, the
   header blank when the city changed, the three route icons; then for the four incoming routes (entries of ds:a09a,
   buttons 104 down to 101) the blank strip, the city name, its count and army icons; the review map, the blanks; the
   current city's production choices (ten flag bytes at +1ah, at most four, listed into ds:a06a, each formatted from
   the byte pairs at +24h and +42h into the text buffers the table at ds:3c02 points to, unused buffers filled with the
   empty production text from ds:3c49); the four production labels, the count text and footprint marker, the choice
   icons, the buttons, and the review blit; the pointer is hidden and restored around it all. `cities` is the block
   from ds:4632, `review` the block from ds:a05a, `table` the block from ds:3bec, `fonts` the block from ds:25da. */
uint16_t w1_draw_vector_review_details(const uint8_t *cities, uint8_t *review, const uint8_t *table,
                                       const uint8_t *fonts, const uint8_t *turn)
{
    uint64_t rectangle = 0;
    const uint16_t side = w1b_word(turn, 0, 0);
    const uint16_t current = REVIEW(review, 0xa07cu);
    const uint16_t destination = REVIEW(review, 0xa08eu);
    int has_route = 0;
    int entry;
    int index;
    uint16_t count;

    W1C_CALL(w1c_hide_pointer_g2)();
    W1C_CALL(w1c_set_font_g2)(w1b_word(fonts, 0x25dau, 0x25e0u));
    label(0x2c, 7, (uint16_t)(current * 100u + 0x4636u), 0x82);
    label(0x2c, 0x88, destination == 0xffffu ? 0x3c36u : (uint16_t)(destination * 100u + 0x4636u), 0x82);
    W1C_CALL(w1c_button_state_g2)(0x69, destination == 0xffffu ? 2 : 1);
    if (REVIEW(review, 0xa078u) != current) {
        (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 600, 0, 0x22, 0x10);
        W1C_CALL(w1c_copy_picture_to_window_g2)(0x528, &rectangle, 5, 2);
        w1b_put(review, 0xa05au, 0xa078u, current);
    }
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0x230, 0x3c, 0x20, 0x0e);
    W1C_CALL(w1c_copy_picture_to_window_g2)(0x528, &rectangle, 0xb7, 5);
    W1C_CALL(w1c_copy_picture_to_window_g2)(0x528, &rectangle, 0x106, 5);
    W1C_CALL(w1c_copy_picture_to_window_g2)(0x528, &rectangle, 0x12a, 5);
    if (REVIEW(review, 0xa072u) != 0xffffu) {
        W1C_CALL(w1c_draw_report_army_icon_g7)(side, REVIEW(review, 0xa072u), 0x106, 5);
    }
    if (REVIEW(review, 0xa074u) != 0xffffu) {
        W1C_CALL(w1c_draw_report_army_icon_g7)(side, REVIEW(review, 0xa074u), 0x12a, 5);
    }
    for (index = 3; index >= 0; --index) {
        const uint16_t route = REVIEW(review, 0xa09au + 2u * (uint16_t)index);
        const int16_t y = (int16_t)(index * 15 + 0x48);
        const uint16_t route_record = (uint16_t)(route * 100u);

        W1C_CALL(w1c_button_state_g2)((int16_t)(index + 101), route == 0xffffu ? 2 : 1);
        W1C_CALL(w1c_set_font_g2)(w1b_word(fonts, 0x25dau, 0x25dau));
        W1C_CALL(w1c_copy_picture_to_window_g2)(0x528, &rectangle, 0xb7, y);
        W1C_CALL(w1c_copy_picture_to_window_g2)(0x528, &rectangle, 0x106, y);
        W1C_CALL(w1c_copy_picture_to_window_g2)(0x528, &rectangle, 0x12a, y);
        if (route == 0xffffu) {
            W1C_CALL(w1c_set_font_g2)(w1b_word(fonts, 0x25dau, 0x25e0u));
            w1b_put(review, 0xa05au, 0xa090u, TABLE(table, 0x3c3cu));
            label(0x2c, (int16_t)(index * 15 + 0x4c), 0x3c3eu, 0x82);
        } else {
            W1C_CALL(w1c_set_font_g2)(w1b_word(fonts, 0x25dau, 0x25e0u));
            (void)W1C_CALL(w1c_sprintf_g7)(0xa090u, 0x3c38u, (int16_t)(int8_t)CITY_BYTE(cities, route_record, 0x4680u - 0x4632u));
            label(0x2c, (int16_t)(index * 15 + 0x4c), (uint16_t)(route_record + 0x4636u), 0x82);
            W1C_CALL(w1c_draw_report_army_icon_g7)(side, (uint16_t)(int16_t)(int8_t)CITY_BYTE(cities, route_record, 0x467eu - 0x4632u),
                                                   0xb7, y);
            if (REVIEW(review, 0xa07eu + 4u * (uint16_t)index) != 0xffffu) {
                W1C_CALL(w1c_draw_report_army_icon_g7)(side, REVIEW(review, 0xa07eu + 4u * (uint16_t)index), 0x106, y);
            }
            if (REVIEW(review, 0xa080u + 4u * (uint16_t)index) != 0xffffu) {
                W1C_CALL(w1c_draw_report_army_icon_g7)(side, REVIEW(review, 0xa080u + 4u * (uint16_t)index), 0x12a, y);
            }
        }
        W1C_CALL(w1c_set_font_g2)(w1b_word(fonts, 0x25dau, 0x25e6u));
        label(0xe6, (int16_t)(index * 15 + 0x4a), 0xa090u, 0x1e);
    }
    W1C_CALL(w1c_draw_vector_review_map_g7)();
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 600, 0, 0x20, 0x0e);
    W1C_CALL(w1c_copy_picture_to_window_g2)(0x528, &rectangle, 0x29, 0x18);
    W1C_CALL(w1c_copy_picture_to_window_g2)(0x528, &rectangle, 0x29, 0x28);
    W1C_CALL(w1c_copy_picture_to_window_g2)(0x528, &rectangle, 0xd2, 0x18);
    W1C_CALL(w1c_copy_picture_to_window_g2)(0x528, &rectangle, 0xd2, 0x28);
    w1b_put(review, 0xa05au, 0xa0cau, 0);
    W1C_CALL(w1c_select_vector_production_slot_g1)(-1);
    count = REVIEW(review, 0xa0cau);
    for (entry = 0; entry < 10; ++entry) {
        if (count < 4u && CITY_BYTE(cities, current * 100u, 0x464cu - 0x4632u + (uint16_t)entry) != 0) {
            w1b_put(review, 0xa05au, (uint16_t)(0xa06au + 2u * count), (uint16_t)entry);
            ++count;
        }
    }
    w1b_put(review, 0xa05au, 0xa0cau, count);
    for (index = 0; index < (int16_t)count; ++index) {
        const uint16_t record = (uint16_t)(REVIEW(review, 0xa06au + 2u * (uint16_t)index) + current * 100u);

        (void)W1C_CALL(w1c_sprintf_g7)(TABLE(table, 0x3c02u + 2u * (uint16_t)index), 0x3c40u,
                                       (int16_t)(int8_t)CITY_BYTE(cities, record, 0x4656u - 0x4632u),
                                       (int16_t)(int8_t)CITY_BYTE(cities, record, 0x4674u - 0x4632u));
    }
    for (index = (int16_t)count; index < 4; ++index) {
        uint8_t *destination_text = (uint8_t *)w1_near_pointer(TABLE(table, 0x3c02u + 2u * (uint16_t)index));
        const uint8_t *empty = (const uint8_t *)table + (0x3c49u - 0x3becu);
        int copied;

        for (copied = 0; copied < 9; ++copied) {
            destination_text[copied] = empty[copied];
        }
    }
    for (index = 0; index < 4; ++index) {
        label((int16_t)TABLE(table, 0x3c0au + 2u * (uint16_t)index), (int16_t)TABLE(table, 0x3c12u + 2u * (uint16_t)index),
              TABLE(table, 0x3c02u + 2u * (uint16_t)index), 0x4a);
    }
    if (CITY_BYTE(cities, current * 100u, 0x4680u - 0x4632u) == 0) {
        (void)W1C_CALL(w1c_sprintf_g7)(0xa090u, 0x3c52u);
    } else {
        const uint16_t record = (uint16_t)(current * 100u);

        has_route = 1;
        (void)W1C_CALL(w1c_sprintf_g7)(0xa090u, 0x3c54u, (int16_t)(int8_t)CITY_BYTE(cities, record, 0x4680u - 0x4632u));
        if (CITY(cities, record, 0x4686u - 0x4632u) != 0) {
            W1C_CALL(w1c_draw_strategic_marker_g7)(W1C_CALL(w1c_find_city_footprint_g7)(
                CITY(cities, record, 0x4688u - 0x4632u), CITY(cities, record, 0x468au - 0x4632u), 1));
        }
    }
    label(0xe6, 8, 0xa090u, 0x1e);
    W1C_CALL(w1c_set_font_g2)(w1b_word(fonts, 0x25dau, 0x25e6u));
    for (index = 0; index < 4; ++index) {
        const int16_t x = (int16_t)TABLE(table, 0x3becu + 2u * (uint16_t)index);
        const int16_t y = (int16_t)TABLE(table, 0x3bf4u + 2u * (uint16_t)index);
        uint16_t text;

        if (index < (int16_t)REVIEW(review, 0xa0cau)) {
            W1C_CALL(w1c_draw_report_army_icon_g7)(side, REVIEW(review, 0xa06au + 2u * (uint16_t)index), (uint16_t)x, y);
            text = TABLE(table, 0x3c5cu + 2u * (uint16_t)index);
        } else {
            text = 0x3c59u;
        }
        label((int16_t)(x - 0x22), (int16_t)(y + 2), text, 0x19);
    }
    if (has_route) {
        W1C_CALL(w1c_draw_report_army_icon_g7)(side,
            (uint16_t)(int16_t)(int8_t)CITY_BYTE(cities, current * 100u, 0x467eu - 0x4632u), TABLE(table, 0x3bfcu),
            (int16_t)TABLE(table, 0x3bfeu));
    }
    W1C_CALL(w1c_button_state_g2)(100, 1);
    W1C_CALL(w1c_button_state_g2)(99, 1);
    W1C_CALL(w1c_hide_board_button_g7)(0x5f);
    W1C_CALL(w1c_hide_board_button_g7)(0x60);
    W1C_CALL(w1c_hide_board_button_g7)(0x61);
    W1C_CALL(w1c_pin_blit8_g1)(0x50a, 0, 0, 0xe0, 0xa0, 0x880e, 0x198, 5);
    W1C_CALL(w1c_restore_pointer_g2)();
    return 1;
}
