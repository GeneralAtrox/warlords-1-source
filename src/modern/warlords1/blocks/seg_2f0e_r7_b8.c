#include <stdint.h>
#include "block_edition.h"

#include "hooks_r7_g8.h"

/* 2f0e:0f0c. Keep the reporting city's index (word at ds:a352) and open a production notice with the message
   (a string address, 1312:2224, original). Returns 1. */
int16_t w1_show_production_notice_for_city(uint16_t message, uint16_t city, uint8_t *reporting_city)
{
    w1b_put(reporting_city, 0, 0, city);
    W1C_CALL(w1c_open_notice_g8)(message);
    return 1;
}

/* 2f0e:041e. Draw the production review of a city (`city_offset` is the record's near address, `city` its 100
   bytes): the ten unit slots (flag bytes from +1ah) that can be built are collected into the list at b6b2h (the
   far data segment's words 7ch and 7eh get the count and -1, ds:b8b8 is cleared, the review's selection word 737eh
   the city), each is described by sprintf into its text field (the pointer table at 7300h; two bytes of the record,
   +24h and +42h, format 739dh); the unused fields of the six get the empty string (byte at 73a6h). The production
   line (b88eh) says "None" (73a7h) or, for a record with a count byte at +4eh, that count (73ach) and, with a route
   (+54h), " - Loc" (73b0h) appended and the strategic map shown with the city and the route's city (1b90:00b6 at
   +56h, +58h). The listed units are drawn with their icons (2f0e:1196) and texts (3587:0138) at the positions
   from the far table at 3073:0034 (x) and 3073:0040 (y), the captions at 730ch drawn, and a route count also gets
   the icon of the type at +4ch. Returns 1. `texts` is the block from b7eah (the text fields and b88eh), `positions`
   the block from 3073:0034 (x words, then y words from +0ch). */
int16_t w1_draw_city_production_review(uint16_t city_offset, const uint8_t *city, uint8_t *marks, uint8_t *list,
                                       uint8_t *far_words, uint8_t *selected, const uint8_t *fields, uint8_t *texts,
                                       const uint8_t *empty, const uint8_t *route, const uint8_t *captions,
                                       const uint8_t *turn, const uint8_t *positions, const uint8_t *context)
{
    int16_t count = 0, slot, i;
    int routed = 0;
    uint16_t side = w1b_word(turn, 0, 0);

    w1b_put(marks, 0, 0, 0);
    W1C_CALL(w1c_prepare_review_g8)(0, 0);
    W1C_CALL(w1c_draw_strategic_map_g8)(city_offset, 0);
    w1b_put(far_words, 0, 2, 0xffffu);
    w1b_put(selected, 0, 0, city_offset);
    for (slot = 0; slot < 10; slot++) {
        if (city[0x1a + slot] != 0) {
            w1b_put(list, 0, (uint16_t)(2 * count), (uint16_t)slot);
            count++;
        }
    }
    w1b_put(far_words, 0, 0, (uint16_t)count);
    for (i = 0; i < count; i++) {
        uint16_t unit = w1b_word(list, 0, (uint16_t)(2 * i));

        W1C_CALL(w1c_sprintf2_g3)(w1b_word(fields, 0x7300u, (uint16_t)(0x7300u + 2 * i)), W1C_ADDR(0x739du, 0x6807u),
                                  (uint16_t)(int16_t)(int8_t)city[unit + 0x24], (uint16_t)(int16_t)(int8_t)city[unit + 0x42]);
    }
    for (i = count; i < 6; i++) {
        texts[w1b_word(fields, 0x7300u, (uint16_t)(0x7300u + 2 * i)) - W1C_ADDR(0xb7eau, 0xaa14u)] = empty[0];
    }
    if (city[0x4e] == 0) {
        W1C_CALL(w1c_sprintf0_g3)(W1C_ADDR(0xb88eu, 0xaab8u), W1C_ADDR(0x73a7u, 0x6811u));
    } else {
        routed = 1;
        W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xb88eu, 0xaab8u), W1C_ADDR(0x73acu, 0x6816u), (uint16_t)(int16_t)(int8_t)city[0x4e]);
        if (w1b_word(city, 0, 0x54) != 0) {
            uint8_t *line = texts + (W1C_ADDR(0xb88eu, 0xaab8u) - W1C_ADDR(0xb7eau, 0xaa14u));
            int16_t end = 0, k = 0;

            while (line[end] != 0) {
                end++;
            }
            do {
                line[end + k] = route[k];
            } while (route[k++] != 0);
            W1C_CALL(w1c_draw_strategic_map_g8)(city_offset, 1);
            W1C_CALL(w1c_draw_strategic_map_g8)(W1C_CALL(w1c_city_at_tile_g8)(w1b_word(city, 0, 0x56), w1b_word(city, 0, 0x58)), 0);
        }
    }
    W1C_CALL(w1c_finish_review_g8)();
    for (i = 0; i < count; i++) {
        uint16_t x = w1b_word(positions, 0, (uint16_t)(2 * i));
        uint16_t y = w1b_word(positions, 0, (uint16_t)(0xc + 2 * i));

        W1C_CALL(w1c_draw_unit_icon_g8)(W1C_SCREEN, side, w1b_word(list, 0, (uint16_t)(2 * i)), x, y);
        (void)W1C_CALL(w1c_draw_text_word_g4)((int16_t)(x - 0x2c), (int16_t)(y + 2), w1b_word(captions, 0x73b8u, (uint16_t)(0x73b8u + 2 * i)));
    }
    W1C_CALL(w1c_draw_linked_board_captions_env)(w1b_word(context, 0, 0), W1C_ADDR(0x730cu, 0x6776u), 0x48, 2);
    if (routed) {
        W1C_CALL(w1c_draw_unit_icon_g8)(W1C_SCREEN, side, (uint16_t)(int16_t)(int8_t)city[0x4c], 0x1f7, 0xb8);
    }
    return 1;
}
