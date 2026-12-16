#include <stdint.h>
#include "block_edition.h"

#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_l2h.h"
#include "hooks_r10a.h"
#include "hooks_r7_g7.h"

/* Legacy list 2h (retail 2.10): the strategic army reports of segment 2c6f. Block form from the disassembly (the
   modern versions draw into a W1Picture): army records (24 bytes) in segment 38f4h as emulated (word ds:937eh),
   count ds:acc8h, side ds:7ea6h, VGA flag ds:8716h; pixels go through 34ef:0000 (ink) and 34ef:001e (plot). */

typedef struct {
    const uint8_t *count, *armies, *side, *vga;
} L2hArmyMap;

static int own_army(const L2hArmyMap *m, const uint8_t *army)
{
    return (int8_t)army[5] == (int8_t)m->side[0] && w1b_word(army, 0, 0) != 0xffff;
}

static int own_hero(const L2hArmyMap *m, const uint8_t *army)
{
    return army[4] == 15 && (int8_t)army[5] == (int8_t)m->side[0];
}

static void open_map(const L2hArmyMap *m)
{
    uint16_t vga = w1b_word(m->vga, 0, 0);

    W1C_CALL(w1c_hide_pointer_r10a)();
    W1C_CALL(w1c_prepare_review_r10a)(0, 0);
    W1C_CALL(w1c_erase_strategic_focus_marker_g7)();
    W1C_CALL(w1c_set_active_drawing_ink_g2)(w1b_word(m->side, 0, 0) == 7 ? (vga != 0 ? 0xd : 0xc) : 0);
}

/* The shadow under an army's marker: one pixel at (x + 3, y + 7) and four along y + 8. */
static void plot_shadow(const uint8_t *army)
{
    int16_t x = (int16_t)(2 * w1b_word(army, 0, 0) + 0x19b);
    int16_t y = (int16_t)(w1b_word(army, 0, 2) + 7);

    W1C_CALL(w1c_plot_l2h)((int16_t)(x + 3), y);
    for (int16_t i = 0; i < 4; ++i) {
        W1C_CALL(w1c_plot_l2h)((int16_t)(x + i), (int16_t)(y + 1));
    }
}

static void plot_marker(const uint8_t *army)
{
    int16_t x = (int16_t)(2 * w1b_word(army, 0, 0) + 0x19b);
    int16_t y = (int16_t)(w1b_word(army, 0, 2) + 7);

    for (int16_t i = 0; i < 3; ++i) {
        W1C_CALL(w1c_plot_l2h)((int16_t)(x + i), y);
    }
}

static void close_map(uint16_t caption)
{
    W1C_CALL(w1c_restore_pointer_r10a)();
    W1C_CALL(w1c_war_notice_r10a)(caption);
    W1C_CALL(w1c_prepare_review_r10a)(1, 1);
    W1C_CALL(w1c_board_refresh_l2h)();
    W1C_CALL(w1c_redraw_panel_r10a)();
}

/* 2c6f:0008. Info: shadows under each of the side's armies (x not -1), then markers, red (0ch, VGA 0dh) for armies
   with moves left whose flags masked by 41h equal 1, white (0fh, VGA 1) otherwise. */
int16_t w1_draw_army_info_l2h(const uint8_t *count, const uint8_t *armies, const uint8_t *side, const uint8_t *vga)
{
    L2hArmyMap m = {count, armies, side, vga};
    uint16_t on = w1b_word(vga, 0, 0);

    open_map(&m);
    for (uint16_t n = w1b_word(count, 0, 0); n-- != 0;) {
        const uint8_t *army = armies + (uint16_t)(24 * n);

        if (own_army(&m, army)) {
            plot_shadow(army);
        }
    }
    for (uint16_t n = w1b_word(count, 0, 0); n-- != 0;) {
        const uint8_t *army = armies + (uint16_t)(24 * n);

        if (own_army(&m, army)) {
            int red = army[7] != 0 && (army[0x12] & 0x40) == 0 && (army[0x12] & 1) != 0;

            W1C_CALL(w1c_set_active_drawing_ink_g2)(red ? (on != 0 ? 0xd : 0xc) : (on != 0 ? 1 : 0xf));
            plot_marker(army);
        }
    }
    close_map(W1C_ADDR(0x6572, 0x59d0));
    return 1;
}

/* 2c6f:0210. Find heroes: the side's heroes (type 15) get shadows, then white markers; the caption says whether
   any was found (6582h) or not (6591h). */
int16_t w1_draw_find_heroes_l2h(const uint8_t *count, const uint8_t *armies, const uint8_t *side, const uint8_t *vga)
{
    L2hArmyMap m = {count, armies, side, vga};
    int found = 0;

    open_map(&m);
    for (uint16_t n = w1b_word(count, 0, 0); n-- != 0;) {
        const uint8_t *army = armies + (uint16_t)(24 * n);

        if (own_hero(&m, army)) {
            found = 1;
            plot_shadow(army);
        }
    }
    W1C_CALL(w1c_set_active_drawing_ink_g2)(w1b_word(vga, 0, 0) != 0 ? 1 : 0xf);
    for (uint16_t n = w1b_word(count, 0, 0); n-- != 0;) {
        const uint8_t *army = armies + (uint16_t)(24 * n);

        if (own_hero(&m, army)) {
            plot_marker(army);
        }
    }
    close_map(found ? W1C_ADDR(0x6582, 0x59e0) : W1C_ADDR(0x6591, 0x59ef));
    return 1;
}
