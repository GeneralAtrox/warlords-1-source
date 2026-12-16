#include <stdint.h>
#include "block_edition.h"

#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_l2k.h"
#include "hooks_r10a.h"
#include "hooks_r5_g2.h"
#include "hooks_r5g1.h"
#include "hooks_r6_g2.h"
#include "pathfinding.h"

/* Legacy list 2k (retail 2.10): functions rebuilt in modern C before the checker existed. The modern drawing
   routines draw into a W1Picture and the modern game set-up works on W1SavedGame, so those are block form from the
   disassembly here, with the original's callees logged; the route neighbour lookup is a thin wrapper over the
   modern w1_route_neighbor_terrain. */

/* 34ef:023a draw_beveled_frame. Pointer hidden; the near rectangle is x, y, width, height words. The light ink
   draws the top and left edges, the dark ink the right and bottom ones; the higher ink goes last (when dark < light
   the dark edges are drawn first), so shared corners take it. Ink 34ef:0000, spans 3486:0108 (horizontal) and
   3486:013a (vertical). */
void w1b_draw_beveled_frame_l2k(const uint8_t *rect, int16_t light, int16_t dark)
{
    uint16_t x = w1b_word(rect, 0, 0), y = w1b_word(rect, 0, 2);
    uint16_t width = w1b_word(rect, 0, 4), height = w1b_word(rect, 0, 6);
    uint16_t right = (uint16_t)(width + x - 1), bottom = (uint16_t)(y + height - 1);

    W1C_CALL(w1c_hide_pointer_r10a)();
    if (dark < light) {
        W1C_CALL(w1c_set_active_drawing_ink_g2)(dark);
        W1C_CALL(w1c_context_vspan_g2)(right, y, height);
        W1C_CALL(w1c_context_hspan_g2)(x, bottom, width);
        W1C_CALL(w1c_set_active_drawing_ink_g2)(light);
        W1C_CALL(w1c_context_hspan_g2)(x, y, width);
        W1C_CALL(w1c_context_vspan_g2)(x, y, height);
    } else {
        W1C_CALL(w1c_set_active_drawing_ink_g2)(light);
        W1C_CALL(w1c_context_hspan_g2)(x, y, width);
        W1C_CALL(w1c_context_vspan_g2)(x, y, height);
        W1C_CALL(w1c_set_active_drawing_ink_g2)(dark);
        W1C_CALL(w1c_context_vspan_g2)(right, y, height);
        W1C_CALL(w1c_context_hspan_g2)(x, bottom, width);
    }
    W1C_CALL(w1c_restore_pointer_r10a)();
}

/* 1b90:001c initialize_world_state: the world set-up 16c7:000c, then 1. */
int16_t w1b_initialize_world_state_l2k(void)
{
    W1C_CALL(w1c_world_setup_l2k)();
    return 1;
}

/* 1b90:0006 start_new_game: the world state (1b90:001c), then the ruin contents (2de9:0004). The original returns
   an uninitialised local word, so no result is compared. */
void w1b_start_new_game_l2k(void)
{
    w1b_initialize_world_state_l2k();
    W1C_CALL(w1c_place_ruins_l2k)();
}

/* 200c:0d7c draw_report_army_icon(side row, unit column, x, y): the 32x14 cell (column * 32, row * 14) of the army
   picture 3fch, set by set_rectangle_bounds 3435:0020, drawn at (x, y) through mask picture 41ah at the cell's own
   corner (34ef:00ac). */
void w1b_draw_report_army_icon_l2k(int16_t row, int16_t column, int16_t x, int16_t y)
{
    uint64_t rect = 0;
    const uint8_t *r = (const uint8_t *)&rect;

    W1C_CALL(w1c_set_rectangle_bounds_g2)(&rect, (uint16_t)(column << 5), (uint16_t)(row * 14), 0x20, 0xe);
    W1C_CALL(w1c_draw_masked_sprite_g2)(W1C_ARMIES, &rect, x, y, W1C_ARMY_MASK, w1b_word(r, 0, 0), w1b_word(r, 0, 2));
}

/* 277d:06aa draw_vector_arrival_button(control, pressed): pointer hidden, the control's strip of the army picture
   3fch blitted (callback ds:a6b0) to the screen 880eh at row b7h. Word tables from ds:4366h, indexed by control:
   source x 4366h, source y 436ah (plus 13 when pressed), screen x 436eh, width 4372h; 13 rows high. */
void w1b_draw_vector_arrival_button_l2k(int16_t control, int16_t pressed, const uint8_t *table)
{
    uint16_t at = (uint16_t)(0x4366 + control * 2);

    W1C_CALL(w1c_hide_pointer_r10a)();
    W1C_CALL(w1c_blit_g2)(W1C_ARMIES, w1b_word(table, 0x4366, at),
                          (uint16_t)(pressed * 13 + w1b_word(table, 0x4366, (uint16_t)(at + 4))),
                          w1b_word(table, 0x4366, (uint16_t)(at + 0xc)), 0xd, W1C_SCREEN,
                          w1b_word(table, 0x4366, (uint16_t)(at + 8)), 0xb7);
    W1C_CALL(w1c_restore_pointer_r10a)();
}

/* 27ed:1438: city `city`'s word 5ah (records of 100 bytes at ds:4632h) becomes -1. */
void w1b_launch_ready_assaults_l2k(int16_t city, uint8_t *cities)
{
    w1b_put(cities, 0x4632, (uint16_t)(0x468c + city * 100), 0xffff);
}

/* 2e41:032c draw_strategic_marker(near tile point, kind): the 6x3 marker of picture ds:247ch at source x word
   ds:247eh + 2 kind, row 0, blitted (callback ds:a6b0) to the strategic map picture 50ah at (2 x + 2, y + 2). */
void w1b_draw_strategic_marker_l2k(const uint8_t *point, int16_t kind, const uint8_t *pictures)
{
    W1C_CALL(w1c_blit_g2)(W1C_ARMIES, w1b_word(pictures, 0x247c, 0x247c),
                          w1b_word(pictures, 0x247c, (uint16_t)(0x247e + kind * 2)), 6, 3, W1C_TACTICAL,
                          (uint16_t)(w1b_word(point, 0, 0) * 2 + 2), (uint16_t)(w1b_word(point, 0, 2) + 2));
}

/* 2f0e:1196 draw_city_production_unit_icon(destination, row, column, x, y): the 32x14 cell (column * 32,
   row * 14) of the army picture 3fch drawn at (x, y) of the destination through the same cell of mask 41ah
   (callback ds:b7d8, 11 words). */
void w1b_draw_city_production_unit_icon_l2k(uint16_t destination, int16_t row, int16_t column, int16_t x, int16_t y)
{
    int16_t sx = (int16_t)(column << 5), sy = (int16_t)(row * 14);

    W1C_CALL(w1c_pin_blit11_g1)(W1C_ARMIES, sx, sy, 0x20, 0xe, destination, x, y, W1C_ARMY_MASK, sx, sy);
}

/* 31e1:0004 player_pointer_tile(near x, near y): the pointer position (words ds:24a8h, 24aah, copied by
   17f0:0632) plus the cursor hotspot of the cursor ds:8326h (12-byte records, x at ds:8330h, y at 8332h). */
int16_t w1b_player_pointer_tile_l2k(uint8_t *x, uint8_t *y, const uint8_t *pointer, const uint8_t *cursor,
                                    const uint8_t *hotspots)
{
    uint16_t at = (uint16_t)(0x8330 + (int16_t)w1b_word(cursor, 0, 0) * 12);

    w1b_put(x, 0, 0, (uint16_t)(w1b_word(pointer, 0, 0) + w1b_word(hotspots, 0x8330, at)));
    w1b_put(y, 0, 0, (uint16_t)(w1b_word(pointer, 0, 2) + w1b_word(hotspots, 0x8330, (uint16_t)(at + 2))));
    return 1;
}

/* 3257:1d43 route_neighbor_terrain(x, y): the terrain class (word table ds:3934h by tile & 7fh; map words in the
   segment of ds:93aah from offset 42h, rows of 109) of the nine tiles around and on (x, y) into the words at
   ds:b6c2h, 0ffh off the map. Returns 1. Thin wrapper over the modern w1_route_neighbor_terrain. */
int16_t w1b_route_neighbor_terrain_l2k(int16_t x, int16_t y, const uint8_t *tiles, const uint8_t *classes,
                                       uint8_t *terrain)
{
    W1PathMap map = {0};
    int16_t words[9];
    int16_t result;
    int i;

    map.edition = W1_RETAIL_210;
    map.tiles = (const uint16_t *)(const void *)tiles;
    map.terrain_classes = (const int16_t *)(const void *)classes;
    result = w1_route_neighbor_terrain(&map, x, y, words);
    for (i = 0; i < 9; ++i) {
        w1b_put(terrain, 0, (uint16_t)(2 * i), (uint16_t)words[i]);
    }
    return result;
}
