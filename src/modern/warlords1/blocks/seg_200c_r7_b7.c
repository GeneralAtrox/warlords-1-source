#include <stdint.h>

#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r5_g2.h"
#include "hooks_r6_g2.h"
#include "hooks_r7_g7.h"

/* Retail options window (segment 200c), round 7. A side's words are the original's tables indexed by the side. */

/* 200c:25ac. Switch the side (unless -1) between human (type word 1) and computer control: from human the type
   becomes 0 and the side's difficulty (ds:7e96) is restored from the saved one (ds:a05a); from anything else the type
   becomes 1. Then for sides 8 down to 1: button 4ah + side gets variant 0eh when the side is active (ds:2322) and
   human, else 10h, and the active state; an inactive side copies the 32 x 16 blank (picture 528h at 230h,78h) to
   x 0eeh, y 15 * (side - 1) + 11; a computer side copies the picture 3fch rectangle (ds:3c1a + 2 * difficulty,
   ds:3c22 + 2 * difficulty; 32 x 15) to 0efh, 15 * (side - 1) + 12; a human side the one at (168h, 70h) to 0eeh,
   y + 11. Finally the Observe column is refreshed (200c:2520). `tables` is the block from ds:3c1a. */
void w1_toggle_retail_side_player_control(int16_t selected_side, uint8_t *type, uint8_t *difficulty,
                                          const uint8_t *saved, const uint8_t *active, const uint8_t *tables)
{
    uint16_t side;

    if (selected_side != -1) {
        const uint16_t offset = (uint16_t)(2u * (uint16_t)selected_side);

        if (w1b_word(type, 0, offset) == 1u) {
            w1b_put(type, 0, offset, 0);
            w1b_put(difficulty, 0, offset, w1b_word(saved, 0, offset));
        } else {
            w1b_put(type, 0, offset, 1);
        }
    }
    for (side = 8; side != 0; --side) {
        const uint16_t offset = (uint16_t)(2u * (side - 1u));
        const int enabled = w1b_word(active, 0, offset) != 0;
        uint64_t rectangle = 0;
        uint16_t picture;
        uint16_t x;
        uint16_t y;

        W1C_CALL(w1c_button_variant_g2)((int16_t)(side + 0x4au), (enabled && w1b_word(type, 0, offset) == 1u) ? 0x0e : 0x10);
        W1C_CALL(w1c_button_state_g2)((int16_t)(side + 0x4au), (int16_t)enabled);
        if (!enabled) {
            (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0x230, 0x78, 0x20, 0x10);
            picture = 0x528;
            x = 0xee;
            y = (uint16_t)((side - 1u) * 15u + 11u);
        } else if (w1b_word(type, 0, offset) == 0) {
            const uint16_t index = (uint16_t)(2u * w1b_word(difficulty, 0, offset));

            (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, w1b_word(tables, 0, index),
                                                       w1b_word(tables, 0, (uint16_t)(index + 8u)), 0x20, 0x0f);
            picture = 0x3fc;
            x = 0xef;
            y = (uint16_t)((side - 1u) * 15u + 12u);
        } else {
            (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0x168, 0x70, 0x20, 0x0f);
            picture = 0x3fc;
            x = 0xee;
            y = (uint16_t)((side - 1u) * 15u + 11u);
        }
        W1C_CALL(w1c_copy_picture_to_window_g2)(picture, &rectangle, (int16_t)x, (int16_t)y);
    }
    W1C_CALL(w1c_toggle_side_observe_g7)(-1);
}

/* 200c:2414. Open the options controls: enable button 6ah; for sides 8 down to 1 select the font (word at ds:25da),
   draw the side's name (the near address in the word at ds:7eac + 2 * (side - 1)) at x 3bh, y 15 * (side - 1) + 15,
   and save into ds:a05a the difficulty to restore, 3 for a human side (type word 1 at ds:7e86) else the side's
   difficulty (ds:7e96); then draw the heading at ds:3cc4 at (32h, 87h), refresh the Intense Combat, Player and
   Enhance controls (-1 each), select the font again and draw the four column headings (ds:3cd3, 3cdb, 3ce2, 3ce8) at
   y 1 and x 4, 57h, b4h, 114h. */
void w1_initialize_retail_options_controls(const uint8_t *type, const uint8_t *difficulty, uint8_t *saved,
                                           const uint8_t *names, const uint8_t *font_word)
{
    uint16_t side;

    W1C_CALL(w1c_button_state_g2)(0x6a, 1);
    for (side = 8; side != 0; --side) {
        const uint16_t offset = (uint16_t)(2u * (side - 1u));

        W1C_CALL(w1c_set_font_g2)(w1b_word(font_word, 0, 0));
        (void)W1C_CALL(w1c_draw_text_word_g7)(0x3b, (int16_t)((side - 1u) * 15u + 15u), w1b_word(names, 0, offset));
        w1b_put(saved, 0, offset, w1b_word(type, 0, offset) == 1u ? 3u : w1b_word(difficulty, 0, offset));
    }
    (void)W1C_CALL(w1c_draw_text_word_g7)(0x32, 0x87, 0x3cc4);
    W1C_CALL(w1c_toggle_intense_combat_g7)(-1);
    W1C_CALL(w1c_toggle_side_player_control_g7)(-1);
    W1C_CALL(w1c_toggle_side_enhancement_g7)(-1);
    W1C_CALL(w1c_set_font_g2)(w1b_word(font_word, 0, 0));
    (void)W1C_CALL(w1c_draw_text_word_g7)(4, 1, 0x3cd3);
    (void)W1C_CALL(w1c_draw_text_word_g7)(0x57, 1, 0x3cdb);
    (void)W1C_CALL(w1c_draw_text_word_g7)(0xb4, 1, 0x3ce2);
    (void)W1C_CALL(w1c_draw_text_word_g7)(0x114, 1, 0x3ce8);
}

/* 200c:121c. Vector destination dialog buttons: 5fh cycles to the next candidate city (200c:1280 with 0), 60h to the
   previous (with 1) and each then sets that button's state to 1; 61h picks the city of the selected index (word at
   ds:a076, 100 bytes per city from ds:4632) by its x (+0) and y (+2). Other buttons do nothing. `cities` is the block
   from ds:4632. */
void w1_dispatch_vector_destination_button(int16_t button, const uint8_t *cities, const uint8_t *selected)
{
    if (button == 0x5f) {
        W1C_CALL(w1c_cycle_vector_dialog_city_g7)(0);
        W1C_CALL(w1c_button_state_g2)(0x5f, 1);
    } else if (button == 0x60) {
        W1C_CALL(w1c_cycle_vector_dialog_city_g7)(1);
        W1C_CALL(w1c_button_state_g2)(0x60, 1);
    } else if (button == 0x61) {
        const uint16_t record = (uint16_t)(w1b_word(selected, 0, 0) * 100u);

        W1C_CALL(w1c_pick_vector_dialog_city_g7)(w1b_word(cities, 0x4632u, (uint16_t)(0x4632u + record)),
                                                 w1b_word(cities, 0x4632u, (uint16_t)(0x4634u + record)));
    }
}

/* 200c:130e. Vector dialog orders. The destination-selection word (ds:3c00) is cleared first. Order 5dh clears the
   current city's production order (200c:13f4 with -1). 5eh turns selection on: the selected index (ds:a076) becomes
   the current city (ds:a07c), the city's vector targets are drawn for the destination city (ds:a08e) or, when that
   is -1, the current city; without a mouse buttons 5dh, 5eh and 62h are hidden and 5fh, 60h, 61h enabled. 62h clears
   the current city's route flag byte (+4eh) and word (+54h) in the table from ds:4632. Unless selection is on, the
   routes are collected again and the details redrawn. `cities` is the block from ds:4632. */
void w1_dispatch_vector_dialog_order(int16_t order, uint8_t *selecting, uint8_t *selected, const uint8_t *current,
                                     const uint8_t *destination, uint8_t *cities)
{
    w1b_put(selecting, 0, 0, 0);
    if (order == 0x5d) {
        W1C_CALL(w1c_set_production_order_g7)(0xffffu);
    } else if (order == 0x5e) {
        w1b_put(selecting, 0, 0, 1);
        w1b_put(selected, 0, 0, w1b_word(current, 0, 0));
        W1C_CALL(w1c_draw_city_vector_targets_g7)(w1b_word(destination, 0, 0) == 0xffffu ? w1b_word(current, 0, 0)
                                                                                      : w1b_word(destination, 0, 0), 1);
        if (W1C_CALL(w1c_board_mouse_available_g7)() == 0) {
            W1C_CALL(w1c_hide_board_button_g7)(0x5d);
            W1C_CALL(w1c_hide_board_button_g7)(0x5e);
            W1C_CALL(w1c_hide_board_button_g7)(0x62);
            W1C_CALL(w1c_button_state_g2)(0x5f, 1);
            W1C_CALL(w1c_button_state_g2)(0x60, 1);
            W1C_CALL(w1c_button_state_g2)(0x61, 1);
        }
    } else if (order == 0x62) {
        const uint16_t record = (uint16_t)(w1b_word(current, 0, 0) * 100u);

        cities[(uint16_t)(0x4680u + record - 0x4632u)] = 0;
        w1b_put(cities, 0x4632u, (uint16_t)(0x4686u + record), 0);
    }
    if (w1b_word(selecting, 0, 0) != 0) {
        return;
    }
    W1C_CALL(w1c_collect_vector_review_routes_g7)();
    (void)W1C_CALL(w1c_draw_vector_review_details_g7)();
}
