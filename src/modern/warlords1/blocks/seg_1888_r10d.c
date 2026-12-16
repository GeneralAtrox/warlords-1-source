#include <stdint.h>
#include "block_edition.h"

#include "hooks_r10d.h"

/* Hatreds report (segment 1888), round 10 batch d. Block form from the disassembly. */

static uint16_t word_at(const uint8_t *at)
{
    return (uint16_t)(at[0] | at[1] << 8);
}

static void set_word(uint8_t *at, uint16_t value)
{
    at[0] = (uint8_t)value;
    at[1] = (uint8_t)(value >> 8);
}

/* The two status blits at x 528h of the report (source x 230h for "none", 258h with a source y). */
static void status_blit(int16_t source_x, int16_t source_y, int16_t y)
{
    W1C_CALL(w1c_pin_blit8_g1)(W1C_TERRAIN, source_x, source_y, 0x20, 0x10, W1C_SCREEN, 0x138, y);
}

/* 1888:0a5e draw_hatreds_report. Hides the pointer, opens the report window (3552:000c(0, 1888:14da(ds:2d3e,
   ds:2d40), 2d24h, ds:86ec, 1) to ds:b6f8), 1312:104e, the font ds:25e6, and asks 24ef:032e for the side
   whose turn it is (written to a local) and a bonus. For each of the 8 sides: the enemy word at ds:cc74 + 2 i
   goes to ds:9f7a (-1 becomes 8), the name (ds:7eac) is drawn at (8, y - 10) with y from ds:2d52; a dead
   side (ds:7e86 nonzero) shows the grave picture and "dead"/state text 2d2eh or 2d37h; a live one its
   shield (ds:2a9a/2aa2 by ds:7e96), then, when it is at war (ds:2322), its hatred level towards the turn's
   side (ds:b804 + 16 i + 2 side, plus the bonus when the local side is the turn's, clamped 0..5, 6 when it
   is that side's enemy) as text ds:2d42 and the enemy's shield (ds:2d62), else text 2d25h. Pointer back. */
void w1_draw_hatreds_report_r10d(const uint8_t *table, const uint8_t *style, uint8_t *window,
                                 const uint8_t *font, const uint8_t *sides, const uint8_t *war,
                                 const uint8_t *levels, const uint8_t *enemies, uint8_t *enemy,
                                 const uint8_t *shields)
{
#ifndef W1C_DEMO_102
    int16_t side = 0;
    int16_t bonus;
#endif
    int16_t i;
    uint16_t turn = word_at(sides + 0x20);

    W1C_CALL(w1c_hide_pointer_r10a)();
    set_word(window, (uint16_t)W1C_CALL(w1c_open_window_r10d)(
                         0, W1C_CALL(w1c_hatred_level_r10d)((int16_t)word_at(table), (int16_t)word_at(table + 2)),
                         W1C_ADDR(0x2d24, 0x23c2), (int16_t)word_at(style), 1));
    W1C_CALL(w1c_prepare_report_r10d)();
    W1C_CALL(w1c_set_font_r10a)(word_at(font));
#ifndef W1C_DEMO_102
    bonus = W1C_CALL(w1c_turn_side_r10d)(&side);
#endif
    for (i = 0; i < 8; ++i) {
        int16_t y = (int16_t)word_at(table + 0x14 + 2 * i);
        int16_t level;

        set_word(enemy, word_at(enemies + 2 * i));
        if (word_at(enemy) == 0xffff) {
            set_word(enemy, 8);
        }
        W1C_CALL(w1c_draw_text_r10a)(8, (int16_t)(y - 10), word_at(sides + 0x26 + 2 * i));
        if (word_at(sides + 2 * i) != 0) {
            W1C_CALL(w1c_pin_blit8_g1)(W1C_ARMIES, 0x168, 0x70, 0x20, 0xf, W1C_SCREEN, (int16_t)word_at(table + 0x12), y);
            if (word_at(war + 2 * i) == 0) {
                W1C_CALL(w1c_draw_text_r10a)(0xc0, (int16_t)(y - 10), W1C_ADDR(0x2d2e, 0x23cc));
                status_blit(0x230, 0x78, y);
            } else {
                W1C_CALL(w1c_draw_text_r10a)(0xc0, (int16_t)(y - 10), W1C_ADDR(0x2d37, 0x23d5));
                status_blit(0x258, (int16_t)word_at(table + W1C_ADDR(0x34, 0x44)), y);
            }
            continue;
        }
        {
            uint16_t k = (uint16_t)(word_at(sides + 0x10 + 2 * i) * 2);
            W1C_CALL(w1c_pin_blit8_g1)(W1C_ARMIES, (int16_t)word_at(shields + k), (int16_t)word_at(shields + 8 + k),
                                       0x20, 0xf, W1C_SCREEN, (int16_t)word_at(table + 0x12), y);
        }
        if (word_at(war + 2 * i) == 0) {
            W1C_CALL(w1c_draw_text_r10a)(0xc0, (int16_t)(y - 10), W1C_ADDR(0x2d25, 0x23c3));
            status_blit(0x230, 0x78, y);
            continue;
        }
        level = (int16_t)word_at(levels + (uint16_t)(16 * i + 2 * turn));
#ifndef W1C_DEMO_102
        if ((uint16_t)side == turn) {
            level = (int16_t)(level + bonus);
        }
#endif
        if (level > 5) {
            level = 5;
        }
        if (level < 0) {
            level = 0;
        }
        if (word_at(enemies + 2 * i) == turn) {
            level = 6;
        }
        W1C_CALL(w1c_draw_text_r10a)(0xc0, (int16_t)(y - 10), word_at(table + 4 + 2 * level));
        status_blit(0x258, (int16_t)word_at(table + W1C_ADDR(0x24, 0x34) + 2 * word_at(enemy)), y);
    }
    W1C_CALL(w1c_restore_pointer_r10a)();
}
