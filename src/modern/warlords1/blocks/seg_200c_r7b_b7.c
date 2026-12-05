#include <stdint.h>

#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r5_g2.h"
#include "hooks_r6_g2.h"
#include "hooks_r7_g7.h"

/* Vector review and hero report windows (segment 200c), round 7. */

/* A framed rectangle: set_rectangle_bounds, then the beveled frame in two inks. */
static void frame(int16_t x, int16_t y, int16_t width, int16_t height, int16_t first, int16_t second)
{
    uint64_t rectangle = 0;

    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, (uint16_t)x, (uint16_t)y, (uint16_t)width, (uint16_t)height);
    W1C_CALL(w1c_draw_beveled_frame_g7)(&rectangle, first, second);
}

static void fill(int16_t x, int16_t y, int16_t width, int16_t height)
{
    uint64_t rectangle = 0;

    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, (uint16_t)x, (uint16_t)y, (uint16_t)width, (uint16_t)height);
    W1C_CALL(w1c_fill_context_rectangle_g2)(&rectangle);
}

/* 200c:0292. Open the vector review window: hide the pointer, erase the focus marker, frame the six city-name fields
   (x 29h, width 86h, height 0bh, at y 5, 4ah, 59h, 68h, 77h, 86h) with inks 8 and 0fh (5 and 2 on VGA, word ds:8716
   nonzero); on VGA fill each field's inside (x 2ah, width 84h, height 9) with ink 0ah; set button 5ch to 1, enable the
   pointer areas 10 to 14, collect the routes and draw the details, then restore the pointer. */
void w1_draw_vector_review_window(const uint8_t *vga)
{
    static const int16_t frames[6] = {5, 0x4a, 0x59, 0x68, 0x77, 0x86};
    const int on = w1b_word(vga, 0, 0) != 0;
    const int16_t first = on ? 5 : 8;
    const int16_t second = on ? 2 : 0x0f;
    int index;

    W1C_CALL(w1c_hide_pointer_g2)();
    W1C_CALL(w1c_erase_strategic_focus_marker_g7)();
    for (index = 0; index < 6; ++index) {
        frame(0x29, frames[index], 0x86, 0x0b, first, second);
    }
    if (on) {
        (void)W1C_CALL(w1c_set_active_drawing_ink_g2)(10);
        for (index = 0; index < 6; ++index) {
            fill(0x2a, (int16_t)(frames[index] + 1), 0x84, 9);
        }
    }
    W1C_CALL(w1c_button_state_g2)(0x5c, 1);
    for (index = 10; index <= 14; ++index) {
        W1C_CALL(w1c_enable_pointer_area_g7)((uint16_t)index);
    }
    W1C_CALL(w1c_collect_vector_review_routes_g7)();
    (void)W1C_CALL(w1c_draw_vector_review_details_g7)();
    W1C_CALL(w1c_restore_pointer_g2)();
}

/* 200c:1662. Open the Heroes panel: enable pointer area 0fh, hide the pointer; frame the labels with inks 8 and 0fh
   (5 and 2 on VGA; word ds:8716 nonzero): seven fields, then the large field (46h, 4bh, 0bdh by 27h) in the first ink
   twice and the small one (8, 75h, 2eh by 0bh) in the second twice; on VGA fill the inside of six fields with ink 10;
   draw two lines in ink 0ch (EGA) or 0dh at x 47h, y 58h and 64h (length 0bbh); with the font at ds:25e0 draw the
   headings ds:3c66 and ds:3c68 at x 57h, y 30h and 3dh, with the font at ds:25da the labels ds:3c6a, 3c71, 3c7a, 3c82
   and 3c87 and the number field of word ds:a0d0 (width 8) at (2ch, 77h); copy the 20h by 0eh blank at (230h, 8ch) of
   picture 528h to (0ch, 3), draw the report army icon 0fh for the active side (ds:7ea6) there, set the hero selection
   (ds:a0cc) to -1 and pick the roster entry for the board focus (words ds:af00, ds:af04). */
void w1_draw_hero_report_panel(const uint8_t *vga, const uint8_t *fonts, const uint8_t *turn, const uint8_t *count,
                               const uint8_t *focus, uint8_t *selection)
{
    static const int16_t fields[7][4] = {{0x55, 4, 0x9d, 0x0b},  {0x55, 0x11, 0x9d, 0x0b}, {0x51, 0x2e, 0x25, 0x0b},
                                         {0x51, 0x3b, 0x25, 0x0b}, {0xd8, 0x2e, 0x25, 0x0b}, {0xd8, 0x3b, 0x25, 0x0b},
                                         {8, 0x58, 0x3b, 0x0b}};
    static const int16_t insides[6][4] = {{0x56, 5, 0x9b, 9},    {0x56, 0x12, 0x9b, 9}, {0x52, 0x2f, 0x23, 9},
                                          {0x52, 0x3c, 0x23, 9}, {0xd9, 0x2f, 0x23, 9}, {0xd9, 0x3c, 0x23, 9}};
    const int on = w1b_word(vga, 0, 0) != 0;
    const int16_t first = on ? 5 : 8;
    const int16_t second = on ? 2 : 0x0f;
    uint64_t rectangle = 0;
    int index;

    W1C_CALL(w1c_enable_pointer_area_g7)(0x0f);
    W1C_CALL(w1c_hide_pointer_g2)();
    for (index = 0; index < 7; ++index) {
        frame(fields[index][0], fields[index][1], fields[index][2], fields[index][3], first, second);
    }
    frame(0x46, 0x4b, 0xbd, 0x27, first, first);
    frame(8, 0x75, 0x2e, 0x0b, second, second);
    if (on) {
        (void)W1C_CALL(w1c_set_active_drawing_ink_g2)(10);
        for (index = 0; index < 6; ++index) {
            fill(insides[index][0], insides[index][1], insides[index][2], insides[index][3]);
        }
    }
    (void)W1C_CALL(w1c_set_active_drawing_ink_g2)(on ? 0x0d : 0x0c);
    W1C_CALL(w1c_context_hspan_g2)(0x47, 0x58, 0xbb);
    W1C_CALL(w1c_context_hspan_g2)(0x47, 100, 0xbb);
    W1C_CALL(w1c_set_font_g2)(w1b_word(fonts, 0x25da, 0x25e0));
    (void)W1C_CALL(w1c_draw_text_word_g7)(0x57, 0x30, 0x3c66);
    (void)W1C_CALL(w1c_draw_text_word_g7)(0x57, 0x3d, 0x3c68);
    W1C_CALL(w1c_set_font_g2)(w1b_word(fonts, 0x25da, 0x25da));
    (void)W1C_CALL(w1c_draw_text_word_g7)(0x1d, 0x30, 0x3c6a);
    (void)W1C_CALL(w1c_draw_text_word_g7)(0x94, 0x30, 0x3c71);
    (void)W1C_CALL(w1c_draw_text_word_g7)(0x15, 0x3d, 0x3c7a);
    (void)W1C_CALL(w1c_draw_text_word_g7)(0xb4, 0x3d, 0x3c82);
    (void)W1C_CALL(w1c_draw_text_word_g7)(0x18, 0x77, 0x3c87);
    W1C_CALL(w1c_draw_number_field_g7)(0x2c, 0x77, w1b_word(count, 0, 0), 8);
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0x230, 0x8c, 0x20, 0x0e);
    W1C_CALL(w1c_copy_picture_to_window_g2)(0x528, &rectangle, 0x0c, 3);
    W1C_CALL(w1c_draw_report_army_icon_g7)(w1b_word(turn, 0, 0), 0x0f, 0x0c, 3);
    w1b_put(selection, 0, 0, 0xffffu);
    W1C_CALL(w1c_pick_report_hero_g7)(w1b_word(focus, 0, 0), w1b_word(focus, 0, 4));
    W1C_CALL(w1c_restore_pointer_g2)();
}
