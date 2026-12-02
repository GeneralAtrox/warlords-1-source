#include "scenario.h"
#include "terrain_view.h"
#include "board_overlays.h"
#include "palette.h"
#include <stdlib.h>
#include <string.h>

static uint16_t tiles[W1_MAP_WIDTH * W1_MAP_HEIGHT];

static void record_color(void *context, unsigned index, W1VgaColor color)
{
    W1VgaColor *registers = context;
    registers[index] = color;
}

static int palette_test(void)
{
    W1PaletteTables original = {0}, loaded;
    W1VgaColor registers[24] = {{0}};
    FILE *file = tmpfile();
    int good;
    if (!file)
        return 0;
    original.colors[2][8].red = 33;
    original.colors[2][7].blue = 61;
    fwrite("W1VIDEO1", 1, 8, file);
    fwrite(&original, sizeof(original), 1, file);
    rewind(file);
    good = w1_read_palette_tables(file, &loaded);
    fclose(file);
    if (!good)
        return 0;
    w1_apply_game_palette(&loaded, 2, 0, record_color, registers);
    if (registers[16].red || registers[7].blue)
        return 0;
    w1_apply_game_palette(&loaded, 2, 1, record_color, registers);
    return registers[16].red == 33 && registers[7].blue == 61 && registers[8].red == 0;
}

static int overlay_test(W1Picture *sheet, W1Picture *view)
{
    static W1SavedGame game;
    W1Army units[2] = {{0}};
    W1BoardSprites sprites;
    int plane;
    unsigned y;
    sprites.army_sheet = sheet;
    sprites.viewport = view;
    sprites.transparent_color = 0;
    game.production.tiles = tiles;
    game.production.armies = units;
    game.production.high_water = 2;
    units[0].type = 3;
    units[1].type = 5;
    game.view.right = 8;
    game.view.bottom = 7;
    for (plane = 0; plane < 4; ++plane) {
        memset(sheet->planes[plane], 0, 16000);
        memset(view->planes[plane], 0, 7360);
    }
    /* Draw different colors for the two overlapping unit types and one
     * ground-item sprite. The other sprite regions stay transparent. */
    for (y = 0; y < 14; ++y) {
        sheet->planes[1][y * sheet->stride + 3 * 4] = 0xff;
        sheet->planes[2][y * sheet->stride + 5 * 4] = 0xff;
    }
    sheet->planes[3][166 * sheet->stride + 24] = 0xff;
    game.inventory.items[0].location = W1_ITEM_ON_GROUND;
    game.inventory.items[0].x = 8;
    game.inventory.items[0].y = 7;
    w1_draw_ground_items(&game, &sprites, 0, 0);
    if (view->planes[3][140 * view->stride + 40] != 0)
        return 0;
    w1_draw_ground_items(&game, &sprites, -1, -1);
    w1_draw_visible_armies(&game, &sprites, units, 0, -1, -1);
    if (view->planes[3][140 * view->stride + 40] != 0xff ||
        view->planes[2][6 * view->stride + 1] != 0xff)
        return 0;
    w1_draw_visible_armies(&game, &sprites, units, 1, 0, 0);
    return view->planes[1][6 * view->stride + 1] == 0xff && view->planes[2][6 * view->stride + 1] == 0;
}

static int dump_picture(const W1Picture *picture, const char *name)
{
    unsigned plane;
    size_t size = (size_t)picture->stride * picture->height;
    FILE *file = fopen(name, "wb");
    int good = file != NULL;
    for (plane = 0; good && plane < 4; ++plane)
        good = fwrite(picture->planes[plane], 1, size, file) == size;
    if (file && fclose(file))
        good = 0;
    return good;
}

static int compare_original(int argc, char **argv)
{
    W1Picture source = {0}, view = {0};
    int good = strcmp(argv[1], "PCK") == 0 ? w1_load_packed_picture(&source, "", argv[2])
                                            : w1_load_ilbm_pixels(&source, argv[2]);
    if (good && argc == 7) {
        FILE *file = fopen(argv[4], "rb");
        good = w1_load_illuria_map(file, tiles);
        if (file)
            fclose(file);
        good = good && w1_create_picture(&view, 360, 160) &&
               w1_draw_viewport_terrain(tiles, atoi(argv[5]), atoi(argv[6]), &source, &view);
    }
    good = good && dump_picture(argc == 7 ? &view : &source, argv[3]);
    w1_release_picture(&view);
    w1_release_picture(&source);
    return good;
}

static int synthetic_test(void)
{
    W1Picture source = {0}, view = {0}, packed = {0};
    int plane, good;
    FILE *file;
    const uint8_t runs[] = {0, 0x36, 0xff, 0xff, 6};
    const uint8_t invalid[] = {0xff, 0xff, 7};
    good = w1_create_picture(&source, 640, 200) && w1_create_picture(&view, 360, 160) &&
           w1_create_picture(&packed, 64, 1);
    if (!good)
        goto finished;
    for (plane = 0; plane < 4; ++plane) {
        memset(source.planes[plane], plane + 30, 16000);
        memset(view.planes[plane], 0x5a, 7360);
    }
    good = w1_draw_viewport_terrain(tiles, 100, 148, &source, &view) &&
           !w1_draw_viewport_terrain(tiles, 101, 148, &source, &view) &&
           !w1_draw_viewport_terrain(tiles, 100, 149, &source, &view);
    for (plane = 0; good && plane < 4; ++plane) {
        unsigned row;
        for (row = 0; row < view.height; ++row) {
            uint8_t *pixels = view.planes[plane] + row * view.stride;
            if (pixels[0] != plane + 30 || pixels[44] != plane + 30 || pixels[45] != 0x5a)
                good = 0;
        }
    }
    good = good && overlay_test(&source, &view);
    file = tmpfile();
    if (file) {
        for (plane = 0; plane < 4; ++plane)
            fwrite(runs, 1, sizeof(runs), file);
        rewind(file);
        good = good && w1_decode_picture_planes(file, &packed);
        for (plane = 0; good && plane < 4; ++plane)
            good = memcmp(packed.planes[plane], "66666666", 8) == 0;
        rewind(file);
        fwrite(invalid, 1, sizeof(invalid), file);
        rewind(file);
        good = good && !w1_decode_picture_planes(file, &packed);
        fclose(file);
    } else {
        good = 0;
    }
finished:
    w1_release_picture(&packed);
    w1_release_picture(&view);
    w1_release_picture(&source);
    return good;
}

int main(int argc, char **argv)
{
    if (argc == 4 || argc == 7)
        return compare_original(argc, argv) ? 0 : 1;
    return argc == 1 && synthetic_test() && palette_test() ? 0 : 1;
}
