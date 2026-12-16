#include <stdint.h>
#include "block_edition.h"

#include "block_words.h"
#include "hooks_r10a.h"
#include "hooks_r6_g3.h"
#include "hooks_r7_g8.h"

/* Legacy list 2h (retail 2.10): the map inspector's tile panels (segment 2d3c). Block form from the disassembly:
   modern tile_info.c fills a W1TileInfo, the original formats each field with the run-time sprintf (39e5:24c2,
   run as original code) into fixed DGROUP strings and draws the caption frame. Blocks: the city records at
   ds:4632h (100 bytes), the site records at ds:7ec6h (28 bytes), the text table at ds:68a4h (region names,
   then far pointers to the explored and site-kind labels), the focus at ds:af00h/af04h, the context ds:ad76h. */

typedef struct {
    const uint8_t *cities, *sites, *text, *terrain, *terrain_names, *focus_x, *focus_y, *context;
    const uint8_t *tiles;
    uint8_t *site_kind;
} L2hTileBlocks;

static uint16_t tile_word(const uint8_t *tiles, int16_t x, int16_t y)
{
    return w1b_word(tiles, 0, (uint16_t)((uint16_t)(0xda * y + 2 * x) + 0x42));
}

/* Region 0..7 of the focus: two rows of four columns. */
static uint16_t focus_region(const L2hTileBlocks *b)
{
    uint16_t across = (uint16_t)(4 * w1b_word(b->focus_x, 0, 0)) / 0x6d;
    uint16_t down = (uint16_t)(2 * w1b_word(b->focus_y, 0, 0)) / 0x9c;

    return (uint16_t)(4 * down + across);
}

static void caption_frame(const L2hTileBlocks *b, uint16_t captions)
{
    uint16_t context = w1b_word(b->context, 0, 0);

    W1C_CALL(w1c_set_board_ink_g8)(context, 3);
    W1C_CALL(w1c_fill_board_bounds_env)(context, 0xd, 0xb2, 0x271, 0xc6);
    W1C_CALL(w1c_draw_linked_board_captions_env)(context, captions, 0xd, 0xb2);
}

/* 2d3c:0512: city record `city` (near) clicked at (x, y): coordinates, name, owner name (table ds:7each) or
   Neutral, signed defense byte and income word with the gold suffix. */
static int16_t describe_city(const L2hTileBlocks *b, uint16_t city, int16_t x, int16_t y, const uint8_t *names)
{
    const uint8_t *record = b->cities + (uint16_t)(city - W1C_ADDR(0x4632, 0x3a90));

    W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xa86c, 0x9b5c), W1C_ADDR(0x6b68, 0x5fd2), (uint16_t)x);
    W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xa876, 0x9b68), W1C_ADDR(0x6b6c, 0x5fd6), (uint16_t)y);
    W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xad62, 0xa000), W1C_ADDR(0x6b70, 0x5fda), (uint16_t)(city + 4));
    if (record[0x19] == 15) {
        W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xacb4, 0x9f56), W1C_ADDR(0x6b7b, 0x5fe5), W1C_ADDR(0x6b73, 0x5fdd));
    } else {
        W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xacb4, 0x9f56), W1C_ADDR(0x6b7e, 0x5fe8), w1b_word(names, 0, (uint16_t)(2 * (int8_t)record[0x19])));
    }
    W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xa894, 0x9b86), W1C_ADDR(0x6b81, 0x5feb), (uint16_t)(int8_t)record[0x18]);
    W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xa920, 0x9c12), W1C_ADDR(0x6b84, 0x5fee), w1b_word(record, 0, 0x50));
    caption_frame(b, W1C_ADDR(0x6a04, 0x5e6e));
    return 1;
}

/* 2d3c:05f8: site record `site` (near) at (x, y). A tile of graphic 11 labels the site kind (1..3 Library, Sage,
   Healers; others blank), other site graphics the explored bit (tile bit 15); then coordinates, name, region. */
static int16_t describe_site(const L2hTileBlocks *b, uint16_t site, int16_t x, int16_t y)
{
    uint16_t region = focus_region(b);
    uint16_t tile = tile_word(b->tiles, x, y);

    if ((tile & 0x7f) == 11) {
        int8_t kind = (int8_t)b->sites[(uint16_t)(site - W1C_ADDR(0x7ec6, 0x7398)) + 0x18];

        if (kind >= 1 && kind <= 3) {
            uint16_t at = (uint16_t)(0x2c - 4 * kind);

            W1C_CALL(w1c_sprintf2_g3)(W1C_ADDR(0xb6fa, 0xa92c), (uint16_t)(W1C_ADDR(0x6b87, 0x5ff1) + 3 * kind), w1b_word(b->text, 0, at),
                                      w1b_word(b->text, 0, (uint16_t)(at + 2)));
        } else {
            b->site_kind[0] = 0;
        }
    } else {
        uint16_t at = (uint16_t)(0x18 + 4 * ((tile & 0x8000) != 0));

        W1C_CALL(w1c_sprintf2_g3)(W1C_ADDR(0xb6fa, 0xa92c), W1C_ADDR(0x6b93, 0x5ffd), w1b_word(b->text, 0, at), w1b_word(b->text, 0, (uint16_t)(at + 2)));
    }
    W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xa86c, 0x9b5c), W1C_ADDR(0x6b96, 0x6000), (uint16_t)x);
    W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xa876, 0x9b68), W1C_ADDR(0x6b9a, 0x6004), (uint16_t)y);
    W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xad62, 0xa000), W1C_ADDR(0x6b9e, 0x6008), (uint16_t)(site + 4));
    W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xb8d0, 0xaafc), W1C_ADDR(0x6ba1, 0x600b), w1b_word(b->text, 0, (uint16_t)(2 * region)));
    caption_frame(b, W1C_ADDR(0x6a74, 0x5ede));
    return 1;
}

/* 2d3c:0762: plain terrain: coordinates, the terrain class name (classes ds:3934h, names ds:2456h) and region. */
static int16_t describe_terrain(const L2hTileBlocks *b, uint16_t tile, int16_t x, int16_t y)
{
    uint16_t region = focus_region(b);
    uint16_t kind = w1b_word(b->terrain, 0, (uint16_t)(2 * (tile & 0x7f)));

    W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xa86c, 0x9b5c), W1C_ADDR(0x6ba4, 0x600e), (uint16_t)x);
    W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xa876, 0x9b68), W1C_ADDR(0x6ba8, 0x6012), (uint16_t)y);
    W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xad62, 0xa000), W1C_ADDR(0x6bac, 0x6016), w1b_word(b->terrain_names, 0, (uint16_t)(2 + 2 * kind)));
    W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xb8d0, 0xaafc), W1C_ADDR(0x6baf, 0x6019), w1b_word(b->text, 0, (uint16_t)(2 * region)));
    caption_frame(b, W1C_ADDR(0x6ac8, 0x5f32));
    return 1;
}

int16_t w1_describe_city_l2h(uint16_t city, int16_t x, int16_t y, const uint8_t *cities, const uint8_t *names,
                             const uint8_t *context)
{
    L2hTileBlocks b = {0};

    b.cities = cities;
    b.context = context;
    return describe_city(&b, city, x, y, names);
}

int16_t w1_describe_site_l2h(uint16_t site, int16_t x, int16_t y, const uint8_t *sites, const uint8_t *tiles,
                             const uint8_t *text, const uint8_t *focus_x, const uint8_t *focus_y,
                             const uint8_t *context, uint8_t *site_kind)
{
    L2hTileBlocks b = {0};

    b.sites = sites;
    b.tiles = tiles;
    b.text = text;
    b.focus_x = focus_x;
    b.focus_y = focus_y;
    b.context = context;
    b.site_kind = site_kind;
    return describe_site(&b, site, x, y);
}

int16_t w1_describe_terrain_l2h(uint16_t tile, int16_t x, int16_t y, const uint8_t *terrain,
                                const uint8_t *terrain_names, const uint8_t *text, const uint8_t *focus_x,
                                const uint8_t *focus_y, const uint8_t *context)
{
    L2hTileBlocks b = {0};

    b.terrain = terrain;
    b.terrain_names = terrain_names;
    b.text = text;
    b.focus_x = focus_x;
    b.focus_y = focus_y;
    b.context = context;
    return describe_terrain(&b, tile, x, y);
}

/* 2d3c:088e: the inspector at (x, y): Info heading, then by the tile's terrain class the first city whose 2x2
   footprint covers it (class 10; none leaves the heading alone), the site exactly there (class 11, else plain
   terrain) or plain terrain. */
int16_t w1_inspect_tile_l2h(int16_t x, int16_t y, const uint8_t *cities, const uint8_t *sites, const uint8_t *tiles,
                            const uint8_t *terrain, const uint8_t *terrain_names, const uint8_t *text,
                            const uint8_t *names, const uint8_t *focus_x, const uint8_t *focus_y,
                            const uint8_t *context, uint8_t *site_kind)
{
    L2hTileBlocks b = {cities, sites, text, terrain, terrain_names, focus_x, focus_y, context, tiles, site_kind};
    uint16_t ctx = w1b_word(context, 0, 0);
    uint16_t tile = tile_word(tiles, x, y);
    uint16_t kind = w1b_word(terrain, 0, (uint16_t)(2 * (tile & 0x7f)));
    int found = 0;

#ifndef W1C_DEMO_102
    W1C_CALL(w1c_hide_pointer_r10a)();
#endif
    W1C_CALL(w1c_active_faction_caption_g3)();
    W1C_CALL(w1c_sprintf0_g3)(W1C_ADDR(0xb7f4, 0xaa1e), W1C_ADDR(0x6bb2, 0x601c));
    W1C_CALL(w1c_set_board_ink_g8)(ctx, 3);
    W1C_CALL(w1c_fill_board_bounds_env)(ctx, 0x19a, 0xa8, 0x26c, 0xb2);
    W1C_CALL(w1c_draw_linked_board_captions_env)(ctx, W1C_ADDR(0x68ec, 0x5d56), 0x19a, 0xa8);
    if (kind == 10) {
        for (int16_t i = 0; i < 80 && !found; ++i) {
            int16_t cx = (int16_t)w1b_word(cities, 0, (uint16_t)(100 * i));
            int16_t cy = (int16_t)w1b_word(cities, 0, (uint16_t)(100 * i + 2));

            if ((cx == x || cx == (int16_t)(x - 1)) && (cy == y || cy == (int16_t)(y - 1))) {
                describe_city(&b, (uint16_t)(W1C_ADDR(0x4632, 0x3a90) + 100 * i), x, y, names);
                found = 1;
            }
        }
    } else {
        if (kind == 11) {
            for (int16_t i = 0; i < 40 && !found; ++i) {
                if ((int16_t)w1b_word(sites, 0, (uint16_t)(28 * i)) == x &&
                    (int16_t)w1b_word(sites, 0, (uint16_t)(28 * i + 2)) == y) {
                    describe_site(&b, (uint16_t)(W1C_ADDR(0x7ec6, 0x7398) + 28 * i), x, y);
                    found = 1;
                }
            }
        }
        if (!found) {
            describe_terrain(&b, tile, x, y);
        }
    }
#ifndef W1C_DEMO_102
    W1C_CALL(w1c_restore_pointer_r10a)();
#endif
    return 1;
}
