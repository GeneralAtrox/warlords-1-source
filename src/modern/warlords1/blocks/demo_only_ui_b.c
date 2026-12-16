#include <stdint.h>

#include "block_hooks.h"
#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r5_g2.h"
#include "hooks_r5g1.h"
#include "hooks_r6_g2.h"
#include "hooks_r7_g6.h"
#include "hooks_r7_g7.h"

/* Warlords I Demo 1.02 board dialogs, captions and map overlays whose evidence label matches a compiled Retail
   2.10 routine but whose bodies differ: the Retail C hard-codes Retail DGROUP addresses and picture numbers, and
   the Demo drops or reorders calls. Checked against WARDEMO.EXE by research/check-specs-demo.tsv. */

void w1_center_board_panel_in_tactical_area(int16_t width, int16_t height, uint8_t *bounds);

/* Demo originals with no Retail counterpart hook: 1000:33fa clears the board controls of the descriptor at
   ds:9330, 1000:9122 redraws one tactical tile, 1000:d19c plays a sampled effect. */
W1C_CALLEE_HOOK(void, w1c_demo_clear_board_controls, (void))
W1C_CALLEE_HOOK(void, w1c_demo_redraw_visible_tile, (int16_t x, int16_t y))
W1C_CALLEE_HOOK(void, w1c_demo_play_sampled_effect, (int16_t effect))

/* Hide the pointer, centre the panel whose width and height words are at `width_at` and `height_at` (panel
   block anchored at `base`), create the window titled `base` in the style word at ds:7bba and keep its handle at
   ds:a922, then clear the board controls (1000:33fa). */
static void open_demo_dialog(const uint8_t *panel, uint16_t base, uint16_t width_at, uint16_t height_at,
                             const uint8_t *style, uint8_t *bounds, uint8_t *handle)
{
    uint16_t window;

    W1C_CALL(w1c_hide_pointer_g2)();
    w1_center_board_panel_in_tactical_area((int16_t)w1b_word(panel, base, width_at),
                                           (int16_t)w1b_word(panel, base, height_at), bounds);
    window = W1C_CALL(w1c_create_board_window_g2)(0, bounds, base, w1b_word(style, 0, 0), 1);
    w1b_put(handle, 0, 0, window);
    W1C_CALL(w1c_demo_clear_board_controls)();
}

/* 1000:8350 (306 bytes). The About dialog: panel 2422h (size words 2548h, 254ah), button 52 on, the board font
   (word ds:1ce0), the heading at (28, 2) and ten lines from 243dh to 2532h, then the pointer back. The Retail
   1888:0c8c has the same layout at 2d74h. `panel` is the block from 2422h, `font` the word at ds:1ce0. */
void w1_demo_open_about_board_dialog(const uint8_t *panel, const uint8_t *style, uint8_t *bounds, uint8_t *handle,
                                     const uint8_t *font)
{
    static const uint16_t texts[10][3] = {{8, 0x10, 0x243d}, {0x40, 0x1b, 0x245c}, {8, 0x28, 0x246d},
                                          {8, 0x34, 0x2481}, {8, 0x40, 0x249d}, {8, 0x4c, 0x24ba},
                                          {8, 0x5a, 0x24d5}, {8, 0x66, 0x24f3}, {8, 0x72, 0x2514},
                                          {8, 0x7e, 0x2532}};
    const uint16_t base = 0x2422u;

    open_demo_dialog(panel, base, 0x2548u, 0x254au, style, bounds, handle);
    W1C_CALL(w1c_button_state_g2)(0x34, 1);
    W1C_CALL(w1c_set_font_g2)(w1b_word(font, 0, 0));
    (void)W1C_CALL(w1c_draw_text_word_g7)(0x1c, 2, 0x2423u);
    for (int index = 0; index < 10; ++index) {
        (void)W1C_CALL(w1c_draw_text_word_g7)((int16_t)texts[index][0], (int16_t)texts[index][1], texts[index][2]);
    }
    W1C_CALL(w1c_restore_pointer_g2)();
}

/* 1000:8574 (79 bytes). The city unit description window: panel 262ch (size words 262eh, 2630h), OK (57) on
   before 1fb6:9050 draws the unit details (Retail 1888:0eb0 draws first), then the pointer back. */
void w1_demo_open_city_unit_description(const uint8_t *panel, const uint8_t *style, uint8_t *bounds,
                                        uint8_t *handle)
{
    open_demo_dialog(panel, 0x262cu, 0x262eu, 0x2630u, style, bounds, handle);
    W1C_CALL(w1c_button_state_g2)(0x39, 1);
    W1C_CALL(w1c_draw_city_unit_details_g6)();
    W1C_CALL(w1c_restore_pointer_g2)();
}

/* 1000:ab58 (104 bytes). Draw a linked list of captions: the board font (word ds:1ce0), hide the pointer, then for
   each node from `first` draw its text (+10, a near address) at x and y (+4, +6) moved by the offsets; the next
   node is at +12 until it is 0; restore the pointer. Unlike Retail 1c65:0022 no window events are collected per
   node. `nodes` is the DGROUP block anchored at `base`; the first argument is unused. */
void w1_demo_draw_linked_board_captions(uint16_t unused, uint16_t first, int16_t dx, int16_t dy,
                                        const uint8_t *nodes, uint16_t base, const uint8_t *font_word)
{
    uint16_t node = first;

    (void)unused;
    W1C_CALL(w1c_set_font_g2)(w1b_word(font_word, 0, 0));
    W1C_CALL(w1c_hide_pointer_g2)();
    do {
        (void)W1C_CALL(w1c_draw_text_word_g7)(
            (int16_t)(w1b_word(nodes, base, (uint16_t)(node + 4u)) + (uint16_t)dx),
            (int16_t)(w1b_word(nodes, base, (uint16_t)(node + 6u)) + (uint16_t)dy),
            w1b_word(nodes, base, (uint16_t)(node + 10u)));
        node = w1b_word(nodes, base, (uint16_t)(node + 12u));
    } while (node != 0);
    W1C_CALL(w1c_restore_pointer_g2)();
}

/* 1000:df39 (186 bytes). Redraw the hero's tile (1000:9122 with x, y), then put the 64 by 20 ruin encounter picture
   over it: tile (x - a940h, y - 9ffeh) in the viewport, its pixel position the words of the tables at 2700h (by
   column) and 2712h (by row); the source in picture 3bch at (c0h, 7eh) for an arrival (flag zero) or (c0h, 92h)
   otherwise, masked by picture 3dah at the same place, drawn onto 4cah through the blit callback at ds:aa06
   (11 words). The 360 by 160 window rectangle is then copied to (8, 5). Returns 1. `tables` is the block from
   26f8h. */
int16_t w1_demo_show_ruin_encounter_overlay(int16_t x, int16_t y, int16_t flag, const uint8_t *origin_x,
                                            const uint8_t *origin_y, const uint8_t *tables)
{
    uint64_t rectangle = 0;
    uint16_t source_y = flag == 0 ? 0x7eu : 0x92u;
    uint16_t column = (uint16_t)(x - (int16_t)w1b_word(origin_x, 0, 0));
    uint16_t row = (uint16_t)(y - (int16_t)w1b_word(origin_y, 0, 0));

    W1C_CALL(w1c_demo_redraw_visible_tile)(x, y);
    W1C_CALL(w1c_pin_blit11_g1)(0x3bc, 0xc0, (int16_t)source_y, 0x40, 0x14, 0x4ca,
                                (int16_t)w1b_word(tables, 0x26f8u, (uint16_t)(0x2700u + column * 2u)),
                                (int16_t)w1b_word(tables, 0x26f8u, (uint16_t)(0x2712u + row * 2u)), 0x3da, 0xc0,
                                (int16_t)source_y);
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0, 0, 0x168, 0xa0);
    W1C_CALL(w1c_copy_picture_to_window_g2)(0x4ca, &rectangle, 8, 5);
    return 1;
}

/* The magnitude of a signed 16-bit value (CWD, XOR, SUB: -8000h stays -8000h). */
static int16_t magnitude(int16_t value)
{
    return (int16_t)(value < 0 ? (uint16_t)-(uint16_t)value : (uint16_t)value);
}

/* The BIOS tick count (2fac:7f2e mode 0) as a 32-bit value. */
static int32_t read_ticks(void)
{
    uint8_t ticks[4];

    (void)W1C_CALL(w1c_bios_ticks_g1)(0, ticks);
    return (int32_t)((uint32_t)w1b_word(ticks, 0, 0) | ((uint32_t)w1b_word(ticks, 0, 2) << 16));
}

/* 1000:98d0 (243 bytes). Hide the pointer; when the tile (x, y) is strictly inside the viewport's eight by seven
   border (origin words ds:a940 and ds:9ffe), draw the 120 by 60 effect from picture 3bch (208h, 0) masked by 3dah
   onto 7cd4h through the blit callback at ds:aa06, at the screen position the tables ds:26fe (by column) and
   ds:2710 (by row) give plus (8, 5). With sound off (word ds:17a8 zero) wait until the BIOS clock reaches 20 ticks
   past the start or the low words' signed distance to that deadline exceeds 20; else play sampled effect 0
   (1000:d19c). Restore the pointer. `tables` is the block from ds:26fe. */
void w1_demo_show_battle_map_effect(int16_t x, int16_t y, const uint8_t *view_x, const uint8_t *view_y,
                                    const uint8_t *tables, const uint8_t *sound)
{
    const int16_t left = (int16_t)w1b_word(view_x, 0, 0);
    const int16_t top = (int16_t)w1b_word(view_y, 0, 0);

    W1C_CALL(w1c_hide_pointer_g2)();
    if (left < x && x < (int16_t)(left + 8) && top < y && y < (int16_t)(top + 7)) {
        const int16_t screen_x = (int16_t)w1b_word(tables, 0x26feu, (uint16_t)(0x26feu + 2u * (uint16_t)(x - left)));
        const int16_t screen_y = (int16_t)w1b_word(tables, 0x26feu, (uint16_t)(0x2710u + 2u * (uint16_t)(y - top)));

        W1C_CALL(w1c_pin_blit11_g1)(0x3bc, 0x208, 0, 0x78, 0x3c, 0x7cd4, (int16_t)(screen_x + 8),
                                    (int16_t)(screen_y + 5), 0x3da, 0x208, 0);
    }
    if (w1b_word(sound, 0, 0) != 0) {
        W1C_CALL(w1c_demo_play_sampled_effect)(0);
    } else {
        const uint32_t deadline = (uint32_t)read_ticks() + 0x14u;
        const uint16_t deadline_low = (uint16_t)deadline;
        const int16_t deadline_high = (int16_t)(uint16_t)(deadline >> 16);

        for (;;) {
            const int32_t now = read_ticks();
            const int16_t now_high = (int16_t)(uint16_t)((uint32_t)now >> 16);
            const uint16_t now_low = (uint16_t)now;

            if (now_high > deadline_high || (now_high == deadline_high && now_low >= deadline_low)) {
                break;
            }
            if (magnitude((int16_t)(uint16_t)(deadline_low - now_low)) > 0x14) {
                break;
            }
        }
    }
    W1C_CALL(w1c_restore_pointer_g2)();
}
