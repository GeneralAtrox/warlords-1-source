#include <stdint.h>

#include "block_hooks.h"
#include "block_words.h"

/* Demo 1.02 faction set-up and display set-up routines. Their Retail 2.10 counterparts share the evidence
   labels but the Demo's DGROUP layout, callback segment and some branches differ, so this is Demo C. Callees
   run as the original code. */
W1C_CALLEE_HOOK(void, w1c_d3b_hide_pointer, (void))
W1C_CALLEE_HOOK(void, w1c_d3b_restore_pointer, (void))
W1C_CALLEE_HOOK(void, w1c_d3b_draw_setup_row, (int16_t row))
W1C_CALLEE_HOOK(int16_t, w1c_d3b_sprintf1, (uint16_t destination, uint16_t format, int16_t first))
W1C_CALLEE_HOOK(int16_t, w1c_d3b_draw_label_field, (int16_t x, int16_t y, uint16_t text, int16_t width))
W1C_CALLEE_HOOK(uint16_t, w1c_d3b_replicate_color, (uint16_t color))
W1C_CALLEE_HOOK(uint16_t, w1c_d3b_select_plane, (uint16_t plane))
W1C_CALLEE_HOOK(void, w1c_d3b_build_row_offsets, (int16_t stride, int16_t rows, int16_t group, int16_t step))
W1C_CALLEE_HOOK(void, w1c_d3b_init_pixel_packing, (uint16_t shift))
W1C_CALLEE_HOOK(void, w1c_d3b_set_video_mode, (uint16_t mode))
W1C_CALLEE_HOOK(uint16_t, w1c_d3b_set_rectangle_bounds,
                (uint16_t rectangle, uint16_t x, uint16_t y, uint16_t width, uint16_t height))
W1C_CALLEE_HOOK(void, w1c_d3b_build_font_expansion, (void))
W1C_CALLEE_HOOK(void, w1c_d3b_update_mismatch_mask, (uint16_t target))

static void put_word(uint8_t *at, uint16_t value)
{
    at[0] = (uint8_t)value;
    at[1] = (uint8_t)(value >> 8);
}

static uint16_t word_at(const uint8_t *at)
{
    return (uint16_t)(at[0] | at[1] << 8);
}

/* Demo 1fb6:18c4 (198 bytes). Row `row` of the faction set-up: a computer player (control word ds:7358 = 1)
   becomes human at level 0; a human at level 3 (ds:7368) becomes a computer at level 0; otherwise the level
   steps up. The row is redrawn (1fb6:198c) with the pointer hidden; the sum of the level weights (ds:3400) of
   the human rows, 100 when above 97, is formatted with ds:33e8 into ds:9512 and drawn at F0h, B2h, width 100h. */
void w1_demo_cycle_faction_setup_control(int16_t row, uint8_t *control, uint8_t *level, const uint8_t *weights)
{
    uint8_t *own_control = control + 2 * row;
    uint8_t *own_level = level + 2 * row;
    int16_t sum = 0;
    int i;

    if (word_at(own_control) == 1) {
        put_word(own_control, 0);
        put_word(own_level, 0);
    } else if (word_at(own_level) == 3) {
        put_word(own_level, 0);
        put_word(own_control, 1);
    } else {
        put_word(own_level, (uint16_t)(word_at(own_level) + 1));
    }
    W1C_CALL(w1c_d3b_hide_pointer)();
    W1C_CALL(w1c_d3b_draw_setup_row)(row);
    for (i = 0; i < 8; ++i) {
        if (word_at(control + 2 * i) == 0) {
            sum = (int16_t)(sum + (int16_t)word_at(weights + 2 * word_at(level + 2 * i)));
        }
    }
    if (sum >= 0x62) {
        sum = 100;
    }
    W1C_CALL(w1c_d3b_sprintf1)(0x9512u, 0x33e8u, sum);
    W1C_CALL(w1c_d3b_draw_label_field)(0xf0, 0xb2, 0x9512u, 0x100);
    W1C_CALL(w1c_d3b_restore_pointer)();
}

static void fill_words(uint8_t *segment, uint16_t count, uint16_t value)
{
    uint16_t offset = 0;

    while (count != 0) {
        put_word(segment + offset, value);
        offset = (uint16_t)(offset + 2u);
        --count;
    }
}

/* Demo 2fac:1e88 (245 bytes). Fills a picture with a colour. The replicated colour word comes first
   (2fac:19c0). When the display type (the first word of the display descriptor ds:7ddc points at) is 0 or 1,
   each of the picture's planes (count byte +18h, segments +0Ah..) is selected (1fb6:f7ea) and filled with FFFFh
   or 0 by its colour bit; other types fill the first plane with the replicated word. Height +6 times stride +8
   words are written. Retail fills planes for types 0 to 2. */
void w1_demo_fill_planar_picture(const uint8_t *picture, uint16_t color, const uint8_t *display_type,
                                 const uint8_t *plane_count, uint8_t *plane0, uint8_t *plane1, uint8_t *plane2,
                                 uint8_t *plane3)
{
    uint8_t *planes[4] = {plane0, plane1, plane2, plane3};
    uint16_t packed = W1C_CALL(w1c_d3b_replicate_color)(color);
    uint16_t type = word_at(display_type);
    uint16_t count = (uint16_t)(word_at(picture + 6) * word_at(picture + 8));

    if (type == 0 || type == 1) {
        uint16_t bit = 1;
        uint16_t plane;

        for (plane = 0; plane < *plane_count; ++plane) {
            W1C_CALL(w1c_d3b_select_plane)(plane);
            fill_words(planes[plane], count, (color & bit) != 0 ? 0xffffu : 0);
            bit = (uint16_t)(bit << 1);
        }
    } else {
        fill_words(plane0, count, packed);
    }
}

static void put_far(uint8_t *at, uint16_t offset)
{
    put_word(at, offset);
    put_word(at + 2, 0x1fac);
}

/* Demo 2fac:16ae (205 bytes, cases to 2fac:1858). Display descriptor `index` (1Ah bytes each from ds:7cf2; its
   address to ds:7ddc): row offsets (2fac:1652 with words +2, +6, +0Ch, +0Ah), pixel packing (2fac:1872, +12h),
   video mode (2fac:39a0, +14h), the screen picture at ds:7cd4 (rectangle 0, 0, +4, +6 through 1fb6:d816; segment
   +2 to 7cdch, 7ceah/7cebh 0, plane count +0Eh to 7cech with +8 repeated from 7cdeh, 7ce6h 0, row table a5b4h).
   By type (+0) the blit, masked blit, pixel and glyph callbacks (ds:99c0, aa06, beb0, aa0c; segment 2fac stored
   as the image's 1fach): 0-2 the packed set, 3 and 5 the planar set, 4 and 8 the planar set (8 with its own pixel
   and glyph) and then the font expansion table (1000:05aa) and the mismatch mask (2fac:0110 with 0); 6, 7 and
   above 8 set none. Retail has no font table call and keeps two callback segments. */
void w1_demo_initialize_campaign_display(int16_t index, const uint8_t *descriptors, uint8_t *descriptor_ref,
                                         uint8_t *screen, uint8_t *blit, uint8_t *mask_blit, uint8_t *pixel,
                                         uint8_t *glyph)
{
    uint16_t address = (uint16_t)(0x1a * index + 0x7cf2);
    const uint8_t *d = descriptors + (uint16_t)(address - 0x7cf2);
    uint16_t type;
    unsigned count;
    unsigned i;

    put_word(descriptor_ref, address);
    W1C_CALL(w1c_d3b_build_row_offsets)((int16_t)word_at(d + 2), (int16_t)word_at(d + 6),
                                        (int16_t)word_at(d + 0xc), (int16_t)word_at(d + 0xa));
    W1C_CALL(w1c_d3b_init_pixel_packing)(word_at(d + 0x12));
    W1C_CALL(w1c_d3b_set_video_mode)(word_at(d + 0x14));
    (void)W1C_CALL(w1c_d3b_set_rectangle_bounds)(0x7cd4u, 0, 0, word_at(d + 4), word_at(d + 6));
    put_word(screen + 8, word_at(d + 2));
    screen[0x16] = 0;
    screen[0x17] = 0;
    count = d[0xe];
    screen[0x18] = (uint8_t)count;
    for (i = 0; i < count; ++i) {
        put_word(screen + 0xa + 2 * i, word_at(d + 8));
    }
    put_word(screen + 0x12, 0);
    put_word(screen + 0x14, 0xa5b4u);
    type = word_at(d);
    switch (type) {
    case 0:
    case 1:
    case 2:
        put_far(blit, 0x0f84);
        put_far(mask_blit, 0x14fc);
        put_far(pixel, 0x0dd4);
        put_far(glyph, 0x0eae);
        break;
    case 3:
    case 4:
    case 5:
    case 8:
        put_far(blit, 0x03e2);
        put_far(mask_blit, 0x0d70);
        put_far(pixel, type == 8 ? 0x02a8 : 0x016e);
        put_far(glyph, type == 8 ? 0x0350 : 0x0216);
        if (type == 4 || type == 8) {
            W1C_CALL(w1c_d3b_build_font_expansion)();
            W1C_CALL(w1c_d3b_update_mismatch_mask)(0);
        }
        break;
    default:
        break;
    }
}

W1C_CALLEE_HOOK(int16_t, w1c_d3b_mouse_available, (void))
W1C_CALLEE_HOOK(int16_t, w1c_d3b_load_lbm_picture, (uint16_t picture, uint16_t name))
W1C_CALLEE_HOOK(void, w1c_d3b_fill_picture, (uint16_t picture, uint16_t color))
W1C_CALLEE_HOOK(void, w1c_d3b_copy_picture_to_window, (uint16_t picture, uint16_t rectangle, int16_t x, int16_t y))
W1C_CALLEE_HOOK(void, w1c_d3b_apply_palette, (uint16_t palette))
W1C_CALLEE_HOOK(void, w1c_d3b_blit, (uint16_t source, uint16_t sx, uint16_t sy, uint16_t width, uint16_t height,
                                     uint16_t destination, uint16_t dx, uint16_t dy))
W1C_CALLEE_HOOK(void, w1c_d3b_set_font, (uint16_t font))
W1C_CALLEE_HOOK(int16_t, w1c_d3b_draw_text, (int16_t x, int16_t y, uint16_t text))
W1C_CALLEE_HOOK(int16_t, w1c_d3b_dispatch_setup_input, (void))
W1C_CALLEE_HOOK(void, w1c_d3b_draw_new_game_panel, (void))
W1C_CALLEE_HOOK(void, w1c_d3b_toggle_observe, (uint16_t flag))
W1C_CALLEE_HOOK(void, w1c_d3b_release_picture, (uint16_t picture))
W1C_CALLEE_HOOK(void, w1c_d3b_play_effect, (int16_t effect))
W1C_CALLEE_HOOK(void, w1c_d3b_draw_status_line, (uint16_t text))

#define SETUP_PICTURE 0x3378u
#define SETUP_SCREEN 0x7cd4u
#define SETUP_RECTANGLE 0xdfe2u /* the 8-byte rectangle in the frame, on the checker's stack */

/* A pressed button: the pointer hidden, the button's image at `sy` blitted to the screen at 30h or D8h, 89h. */
static void press_button(uint16_t sy, uint16_t dx)
{
    W1C_CALL(w1c_d3b_hide_pointer)();
    W1C_CALL(w1c_d3b_blit)(SETUP_PICTURE, 0x160, sy, 0x6c, 0x12, SETUP_SCREEN, dx, 0x89);
    W1C_CALL(w1c_d3b_restore_pointer)();
}

/* Demo 1fb6:160e (692 bytes). The faction set-up menu. The pointer is hidden (twice without a mouse), SETUP LBM
   ds:3378 loaded by the EGA flag ds:7bdc (3352h/335ch), the board picture ds:04ca filled with 0 and shown in two
   rectangles of the frame (168h by A0h at 8, 5; E0h by A0h at 198h, 5), palette 0, the menu art blitted through
   ds:99c0. ds:33ce becomes 1 when a slot is occupied (ds:99ca), which adds the Continue button. In the font
   ds:1ce0 every faction becomes a computer (ds:7358 1) at level 0 (ds:7368) and its row is drawn with its name
   (y ds:3398, text ds:33d8, x 144h). Input (1fb6:1a22) repeats until Start (0Fh: pressed image, new game panel
   1fb6:1c48) or Continue (10h). Then observe ds:17a6 is cleared and toggled, the picture released, Start plays
   effect 1, the status line ds:3367 is drawn and the pointer shown again without a mouse. Answers Start. */
int16_t w1_demo_open_faction_setup_menu(const uint8_t *ega, const uint8_t *occupied, uint8_t *any_saved,
                                        const uint8_t *font, uint8_t *control, uint8_t *level, const uint8_t *rows_y,
                                        const uint8_t *rows_text, uint8_t *observe)
{
    int16_t started = 0;
    int16_t key;
    uint16_t any;
    int i;

    if (W1C_CALL(w1c_d3b_mouse_available)() == 0) {
        W1C_CALL(w1c_d3b_hide_pointer)();
    }
    W1C_CALL(w1c_d3b_hide_pointer)();
    (void)W1C_CALL(w1c_d3b_load_lbm_picture)(SETUP_PICTURE, word_at(ega) != 0 ? 0x3352 : 0x335c);
    W1C_CALL(w1c_d3b_fill_picture)(0x04ca, 0);
    (void)W1C_CALL(w1c_d3b_set_rectangle_bounds)(SETUP_RECTANGLE, 0, 0, 0x168, 0xa0);
    W1C_CALL(w1c_d3b_copy_picture_to_window)(0x04ca, SETUP_RECTANGLE, 8, 5);
    (void)W1C_CALL(w1c_d3b_set_rectangle_bounds)(SETUP_RECTANGLE, 0, 0, 0xe0, 0xa0);
    W1C_CALL(w1c_d3b_copy_picture_to_window)(0x04ca, SETUP_RECTANGLE, 0x198, 5);
    W1C_CALL(w1c_d3b_apply_palette)(0);
    W1C_CALL(w1c_d3b_blit)(SETUP_PICTURE, 0, 0, 0x168, 0xa0, SETUP_SCREEN, 8, 5);
    W1C_CALL(w1c_d3b_blit)(SETUP_PICTURE, 0x168, 0, 0xd8, 0x9d, SETUP_SCREEN, 0x19c, 7);
    any = word_at(any_saved);
    for (i = 7; i >= 0; --i) {
        if (word_at(occupied + 2 * i) != 0) {
            any = 1;
        }
    }
    put_word(any_saved, any);
    if (any != 0) {
        W1C_CALL(w1c_d3b_blit)(SETUP_PICTURE, 0x210, 0xb2, 0x6d, 0x12, SETUP_SCREEN, 0x30, 0x89);
    }
    W1C_CALL(w1c_d3b_set_font)(word_at(font));
    for (i = 0; i < 8; ++i) {
        put_word(level + 2 * i, 0);
        put_word(control + 2 * i, 1);
        W1C_CALL(w1c_d3b_draw_setup_row)((int16_t)i);
        W1C_CALL(w1c_d3b_draw_text)(0x144, (int16_t)word_at(rows_y + 2 * i), word_at(rows_text + 2 * i));
    }
    W1C_CALL(w1c_d3b_restore_pointer)();
    for (;;) {
        key = W1C_CALL(w1c_d3b_dispatch_setup_input)();
        if (key == 0x0f) {
            press_button(0xa0, 0xd8);
            W1C_CALL(w1c_d3b_draw_new_game_panel)();
            started = 1;
            break;
        }
        if (key == 0x10) {
            press_button(0xb2, 0x30);
            break;
        }
    }
    put_word(observe, 0);
    W1C_CALL(w1c_d3b_toggle_observe)(0x17a6);
    W1C_CALL(w1c_d3b_release_picture)(SETUP_PICTURE);
    if (started != 0) {
        W1C_CALL(w1c_d3b_hide_pointer)();
        W1C_CALL(w1c_d3b_play_effect)(1);
        W1C_CALL(w1c_d3b_restore_pointer)();
    }
    W1C_CALL(w1c_d3b_draw_status_line)(0x3367);
    if (W1C_CALL(w1c_d3b_mouse_available)() == 0) {
        W1C_CALL(w1c_d3b_restore_pointer)();
    }
    return key == 0x0f;
}
