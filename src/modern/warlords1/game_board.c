#include "game_board.h"
#include "board_overlays.h"
#include "hero_recruitment.h"
#include "scenario.h"
#include "terrain_view.h"

#include <stdlib.h>
#include <string.h>

static W1SavedGame game;
static W1Army armies[W1_ARMY_SLOTS];
static uint16_t tiles[W1_MAP_WIDTH * W1_MAP_HEIGHT];
static W1Picture scenery, army_sheet, terrain;

static int load_sheet(W1Picture *picture, W1Edition edition, const char *folder, const char *name)
{
    size_t length = strlen(folder);
    char *path;
    int loaded = 0;
    if (length > (size_t)-1 - 14)
        return 0;
    path = malloc(length + 14);
    if (!path)
        return 0;
    sprintf(path, "%s/%s.%s", folder, name, edition == W1_DEMO_102 ? "LBM" : "PCK");
    loaded = edition == W1_DEMO_102 ? w1_load_ilbm_pixels(picture, path)
                                    : w1_load_packed_picture(picture, "", path);
    if (!loaded)
        fprintf(stderr, "Could not open picture %s\n", path);
    free(path);
    return loaded;
}

static void put_picture(const W1Picture *source, W1Picture *frame, int x, int y)
{
    int plane, row;
    for (plane = 0; plane < 4; ++plane)
        for (row = 0; row < source->height; ++row)
            memcpy(frame->planes[plane] + (size_t)(row + y) * frame->stride + x / 8,
                   source->planes[plane] + (size_t)row * source->stride, source->width / 8);
}

static void remember_color(void *context, unsigned index, W1VgaColor color)
{
    W1GameBoard *board = context;
    board->palette[index] = color;
}

void w1_close_board(W1GameBoard *board)
{
    w1_release_picture(&board->frame);
    w1_release_picture(&scenery);
    w1_release_picture(&army_sheet);
    w1_release_picture(&terrain);
}

void w1_center_board(W1GameBoard *board, int x, int y)
{
    W1BoardSprites sprites;
    W1Viewport *view = &game.view;
    x = x < 0 ? 0 : x >= W1_MAP_WIDTH ? W1_MAP_WIDTH - 1 : x;
    y = y < 0 ? 0 : y >= W1_MAP_HEIGHT ? W1_MAP_HEIGHT - 1 : y;
    board->focus_x = view->x = (int16_t)x;
    board->focus_y = view->y = (int16_t)y;
    view->left = (int16_t)(x < 4 ? 0 : x - 4);
    view->top = (int16_t)(y < 4 ? 0 : y - 4);
    if (view->left > W1_MAP_WIDTH - 9)
        view->left = W1_MAP_WIDTH - 9;
    if (view->top > W1_MAP_HEIGHT - 8)
        view->top = W1_MAP_HEIGHT - 8;
    view->right = (int16_t)(view->left + 8);
    view->bottom = (int16_t)(view->top + 7);
    sprites.army_sheet = &army_sheet;
    sprites.viewport = &terrain;
    sprites.transparent_color = 0;
    w1_draw_viewport_terrain(tiles, view->left, view->top, &scenery, &terrain);
    w1_draw_ground_items(&game, &sprites, -1, -1);
    w1_draw_visible_armies(&game, &sprites, NULL, 0, -1, -1);
    put_picture(&terrain, &board->frame, 8, 5);
}

void w1_center_on_capital(W1GameBoard *board)
{
    const W1SavedPlayer *player = &game.player_records[game.production.player];
    w1_center_board(board, player->capital_x, player->capital_y);
}

int w1_open_board(W1GameBoard *board, const char *tables, const char *pictures, const char *save)
{
    W1Edition edition;
    static W1ScenarioSetup setup;
    static W1HeroRules hero_rules;
    W1PaletteTables palettes;
    W1Picture minimap = {0};
    FILE *file = fopen(tables, "rb");
    int loaded;
    game.production.armies = armies;
    game.production.tiles = tiles;
    loaded = w1_read_scenario_tables(file, &edition, &game, &setup) &&
             w1_read_hero_rules(file, &hero_rules) && w1_read_palette_tables(file, &palettes);
    if (file)
        fclose(file);
    if (!loaded) {
        fprintf(stderr, "Could not read world, hero and color tables from %s. Regenerate them with prepare_scenario.py.\n", tables);
        return 0;
    }
    file = fopen(save, "rb");
    loaded = file && w1_read_saved_game(file, edition, &game) == W1_SAVE_OK;
    if (file)
        fclose(file);
    if (!loaded || game.production.player < 0 || game.production.player >= 8) {
        fprintf(stderr, "Could not load %s for this game edition.\n", save);
        return 0;
    }
    loaded = load_sheet(&board->frame, edition, pictures, "MAIN") &&
             board->frame.width == 640 && board->frame.height == 200 &&
             load_sheet(&minimap, edition, pictures, "STRAT") && minimap.width == 224 && minimap.height == 160 &&
             load_sheet(&scenery, edition, pictures, "SCENERY") && scenery.width == 640 && scenery.height == 200 &&
             load_sheet(&army_sheet, edition, pictures, "ARMIES") && army_sheet.width == 640 && army_sheet.height == 200 &&
             w1_create_picture(&terrain, W1_TERRAIN_VIEW_WIDTH, W1_TERRAIN_VIEW_HEIGHT);
    if (loaded) {
        w1_apply_game_palette(&palettes, 0, 1, remember_color, board);
        put_picture(&minimap, &board->frame, 408, 5);
        if (game.view.right - game.view.left == 8 && game.view.bottom - game.view.top == 7)
            w1_center_board(board, game.view.x, game.view.y);
        else
            w1_center_on_capital(board);
    } else {
        w1_close_board(board);
    }
    w1_release_picture(&minimap);
    return loaded;
}
