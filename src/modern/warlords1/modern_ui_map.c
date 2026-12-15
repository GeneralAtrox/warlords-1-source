/* The Modern UI's map: any number of tiles drawn with the game's own tile and army routines, and
 * the comparison that tells a plain map from a dialog drawn over it. */
#include "board_internal.h"
#include "modern_ui.h"
#include <assert.h>

enum { MAP_X = 8, MAP_Y = 5, MAP_W = W1_TERRAIN_VIEW_WIDTH, MAP_H = W1_TERRAIN_VIEW_HEIGHT,
       TILE_W = 40, TILE_H = 20, FRAME_W = 640, FRAME_H = 200 };

/* Pictures of the last drawing, kept between paints. The map is too large for w1_create_picture. */
static W1Picture canvas, clean_frame, reference;
static uint8_t *canvas_memory, *canvas_pixels;
static size_t canvas_capacity;
static uint8_t raw_pixels[FRAME_W * FRAME_H], clean_pixels[FRAME_W * FRAME_H];
static uint8_t reference_pixels[FRAME_W * FRAME_H], last_map[MAP_W * MAP_H];
static int have_last_map;
static W1PanelModel last_panel;

static int clamp(int value, int low, int high)
{
    return value < low ? low : value > high ? high : value;
}

/* The opening, the setup screens and the console slot chooser own the whole frame. The rest of
 * the Modern UI relies on a nine-by-eight game.view, so any other view also shows the frame. */
int w1_modern_available(const W1GameBoard *board)
{
    return !front_end.stage && font_sheet.height && scenery.height && army_sheet.height &&
           game.view.right - game.view.left == 8 && game.view.bottom - game.view.top == 7 &&
           board->frame.width == FRAME_W && board->frame.height == FRAME_H &&
           (!board->picker || campaign_picker_open(board));
}

W1ModernCamera w1_modern_camera(int cols, int rows)
{
    W1ModernCamera camera;
    assert(game.view.right - game.view.left == 8 && game.view.bottom - game.view.top == 7);
    camera.cols = clamp(cols, 9, W1_MAP_WIDTH);
    camera.rows = clamp(rows, 8, W1_MAP_HEIGHT);
    camera.left = clamp(game.view.left - (camera.cols - 9) / 2, 0, W1_MAP_WIDTH - camera.cols);
    camera.top = clamp(game.view.top - (camera.rows - 8) / 2, 0, W1_MAP_HEIGHT - camera.rows);
    return camera;
}

static int size_canvas(int cols, int rows)
{
    unsigned stride = (unsigned)((cols + 2) * TILE_W + 16) / 16 * 2, height = (unsigned)rows * TILE_H + 10;
    size_t plane = (size_t)stride * height;
    if (plane * 12 > canvas_capacity) {
        uint8_t *memory = realloc(canvas_memory, plane * 12); /* four planes, then 8-bit indices */
        if (!memory) return 0;
        canvas_memory = memory;
        canvas_capacity = plane * 12;
    }
    canvas.width = (uint16_t)(stride * 8);
    canvas.height = (uint16_t)height;
    canvas.stride = (uint16_t)stride;
    for (int p = 0; p < 4; ++p) canvas.planes[p] = canvas_memory + p * plane;
    canvas_pixels = canvas_memory + 4 * plane;
    memset(canvas_memory, 0, plane * 4);
    return 1;
}

/* A part of a picture that starts at a byte column, for the routines that draw one window. */
static W1Picture part_of(const W1Picture *whole, int x, int y, int width, int height)
{
    W1Picture part = *whole;
    part.width = (uint16_t)width;
    part.height = (uint16_t)height;
    for (int p = 0; p < 4; ++p) part.planes[p] += (size_t)y * whole->stride + x / 8;
    return part;
}

enum { PASS_TERRAIN, PASS_ITEMS, PASS_ARMIES, PASSES };

/* One nine-by-eight part of the map, as draw_board draws the game's own view. */
static void draw_block(W1Picture *window, int left, int top, int pass)
{
    static W1SavedGame block;
    W1BoardSprites sprites = {&army_sheet, window, 0};
    if (pass == PASS_TERRAIN) {
        w1_draw_viewport_terrain(tiles, left, top, &scenery, window);
        return;
    }
    block = game; /* A copy: the game's own view is never written. */
    block.view.left = (int16_t)left;
    block.view.top = (int16_t)top;
    block.view.right = (int16_t)(left + 8);
    block.view.bottom = (int16_t)(top + 7);
    block.view.x = (int16_t)(left + 4);
    block.view.y = (int16_t)(top + 4);
    if (pass == PASS_ITEMS)
        w1_draw_ground_items(&block, &sprites, -1, -1);
    else
        w1_draw_visible_armies(&block, &sprites, orders.selection.leader, !orders.selection.group_active, -1, -1);
}

static void draw_canvas(const W1ModernCamera *camera)
{
    static const uint8_t side_color[8] = {1, 15, 14, 13, 12, 9, 8, 2};
    const W1Army *unit = orders.selection.leader;
    /* Blocks run from the right and the bottom, as the tiles of one block do: a sprite's left
     * neighbour is drawn over its edge. The last block of a row overlaps the one before. */
    for (int pass = 0; pass < PASSES; ++pass)
        for (int row = camera->rows - 8; row >= 0; row = row ? clamp(row - 8, 0, row) : -1)
            for (int column = camera->cols - 9; column >= 0; column = column ? clamp(column - 9, 0, column) : -1) {
                W1Picture window = part_of(&canvas, MAP_X + column * TILE_W, MAP_Y + row * TILE_H, MAP_W + TILE_W, MAP_H);
                draw_block(&window, camera->left + column, camera->top + row, pass);
            }
    if (!unit || !cursor_sheet.height) return;
    int column = unit->x - camera->left, row = unit->y - camera->top;
    if (column < 0 || column >= camera->cols || row < 0 || row >= camera->rows) return;
    W1Picture tile = part_of(&canvas, column * TILE_W, row * TILE_H, MAP_X + 2 * TILE_W, MAP_Y + TILE_H);
    w1_draw_selection_cursor(&cursor_sheet, &tile, 0, 0, cursor_phase + (orders.selection.group_active ? 4 : 0),
                             side_color[game.production.player & 7]);
}

int w1_modern_draw_map(const W1Surface *to, const W1ModernLayout *layout, const uint32_t palette[16])
{
    const W1ModernCamera *camera = &layout->camera;
    if (!size_canvas(camera->cols, camera->rows)) return 0;
    draw_canvas(camera);
    w1_win32_convert_frame(&canvas, canvas_pixels);
    W1Rectangle from = {MAP_X, MAP_Y, (int16_t)(camera->cols * TILE_W), (int16_t)(camera->rows * TILE_H)};
    w1_ui_blit(to, &layout->canvas, &layout->map, canvas_pixels, canvas.width, &from, palette, 0);
    return 1;
}

/* The camera's outline on the strategic map, in place of the original's nine-by-eight marker. */
void w1_modern_draw_marker(const W1Surface *to, const W1ModernLayout *layout)
{
    const W1ModernCamera *camera = &layout->camera;
    W1FocusMarker home = w1_focus_marker_target(game.view.x, game.view.y);
    /* While the original slides its marker the outline slides by the same distance. */
    int left = clamp(camera->left + focus_marker.x - home.x, 0, W1_MAP_WIDTH - camera->cols);
    int top = clamp(camera->top + focus_marker.y - home.y, 0, W1_MAP_HEIGHT - camera->rows);
    int w = layout->side.right - layout->side.left, h = layout->side.bottom - layout->side.top;
    RECT box = {layout->side.left + (43 + 2 * left) * w / 264, layout->side.top + (2 + top) * h / 160,
                layout->side.left + (43 + 2 * (left + camera->cols)) * w / 264,
                layout->side.top + (2 + top + camera->rows) * h / 160};
    for (int ring = 0; ring < 2 * layout->scale; ++ring) {
        uint32_t color = ring < layout->scale ? W1_LIGHT : W1_INK;
        RECT edge[4] = {{box.left, box.top, box.right, box.top + 1}, {box.left, box.bottom - 1, box.right, box.bottom},
                        {box.left, box.top, box.left + 1, box.bottom}, {box.right - 1, box.top, box.right, box.bottom}};
        for (int i = 0; i < 4; ++i) w1_modern_fill(to, edge[i], color);
        InflateRect(&box, -1, -1);
    }
}

/* Take the open DOS menu and the save window off the copy, as closing them would. */
static void uncover_frame(const W1GameBoard *board)
{
    if (menu_background.height) {
        int settings = menu_heading == MENU_END && active_edition != W1_RETAIL_210;
        put_picture(&menu_bar_background, &clean_frame, 0, 0);
        put_picture(&menu_background, &clean_frame, board_menus[settings ? MENU_SETTINGS : menu_heading].x, MENU_Y);
    }
    if (board->picker && board->picker->background) {
        const W1Rectangle *r = &board->picker->client;
        const uint8_t *saved = board->picker->background;
        unsigned first = (r->x - 14) / 8, bytes = (r->x + r->width + 14 + 7) / 8 - first;
        for (int p = 0; p < 4; ++p)
            for (int y = r->y - 7; y < r->y + r->height + 7; ++y, saved += bytes)
                memcpy(clean_frame.planes[p] + y * clean_frame.stride + first, saved, bytes);
    }
}

/* 1 when the marker is still on the frame; it is then taken off the clean copy. */
static int lift_marker(void)
{
    if (!focus_drawn) return 0;
    size_t from = (size_t)(7 + focus_marker.y) * clean_frame.stride, size = (size_t)9 * clean_frame.stride;
    int same = 1;
    for (int p = 0; p < 4; ++p) memcpy(reference.planes[p] + from, clean_frame.planes[p] + from, size);
    focus_backing(&reference, focus_marker, 1);
    w1_draw_focus_marker(&army_sheet, &reference, focus_marker.x, focus_marker.y, 0);
    for (int p = 0; p < 4; ++p) same &= !memcmp(reference.planes[p] + from, clean_frame.planes[p] + from, size);
    if (same) focus_backing(&clean_frame, focus_marker, 1);
    return same;
}

/* Compare the frame's map window with a picture of the same window. The selected army's animated
 * outline is skipped. Returns 1 when they differ, and the differing part in frame pixels. */
static int map_differs(const uint8_t *map, int stride, W1Rectangle *part)
{
    const W1Army *unit = orders.selection.leader;
    int skip_x = unit ? (unit->x - game.view.left) * TILE_W : -1000;
    int skip_y = unit ? (unit->y - game.view.top) * TILE_H : -1000;
    int left = MAP_W, right = -1, top = MAP_H, bottom = -1;
    for (int y = 0; y < MAP_H; ++y) {
        const uint8_t *a = clean_pixels + (y + MAP_Y) * FRAME_W + MAP_X, *b = map + y * stride;
        if (!memcmp(a, b, MAP_W)) continue;
        for (int x = 0; x < MAP_W; ++x) {
            if (a[x] == b[x] || (x >= skip_x && x < skip_x + TILE_W + 8 && y >= skip_y && y < skip_y + TILE_H)) continue;
            if (x < left) left = x;
            if (x > right) right = x;
            if (y < top) top = y;
            bottom = y;
        }
    }
    if (right < 0) return 0;
    part->x = (int16_t)(left + MAP_X);
    part->y = (int16_t)(top + MAP_Y);
    part->width = (int16_t)(right + 1 - left);
    part->height = (int16_t)(bottom + 1 - top);
    return 1;
}

static int rows_black(int x, int width)
{
    for (int y = MAP_Y; y < MAP_Y + 2; ++y)
        for (int i = x; i < x + width; ++i)
            if (clean_pixels[y * FRAME_W + i]) return 0;
    return 1;
}

static void compare_windows(W1ModernScene *scene)
{
    W1Rectangle stale;
    const uint8_t *map = reference_pixels + MAP_Y * FRAME_W + MAP_X;
    scene->overlay = map_differs(map, FRAME_W, &scene->pane_from);
    if (!scene->overlay) {
        for (int y = 0; y < MAP_H; ++y) memcpy(last_map + y * MAP_W, map + y * FRAME_W, MAP_W);
        have_last_map = 1;
    } else if (have_last_map && !map_differs(last_map, MAP_W, &stale)) {
        scene->overlay = 0; /* The frame shows the map before the latest change, not a dialog. */
    } else if (scene->model.client.width) {
        scene->pane_from = scene->model.client;
    } else if (rows_black(MAP_X, MAP_W) && rows_black(408, 224)) {
        W1Rectangle both = {MAP_X, MAP_Y, 624, MAP_H}; /* BEG and HEAD are one picture across both windows. */
        scene->pane_from = both;
        scene->marker = 0;
    }
    scene->native_panel = scene->model.kind == W1_PANEL_ABOUT || scene->model.kind == W1_PANEL_QUIT;
    for (int y = 167; y < 199 && !scene->native_panel; ++y) {
        if (memcmp(clean_pixels + y * FRAME_W + MAP_X, reference_pixels + y * FRAME_W + MAP_X, 624)) return;
        if (y == 198) scene->native_panel = scene->model.kind != W1_PANEL_HIDDEN;
    }
}

void w1_modern_scene(const W1GameBoard *board, W1ModernScene *scene)
{
    memset(scene, 0, sizeof *scene);
    scene->frame = raw_pixels;
    scene->clean = clean_pixels;
    /* Opening a menu leaves the panel as it was drawn, so its text is still the last one shown. */
    if (menu_background.height && last_panel.kind != W1_PANEL_HIDDEN) scene->model = last_panel;
    else w1_build_panel_model(&scene->model);
    w1_win32_convert_frame(&board->frame, raw_pixels);
    memcpy(clean_pixels, raw_pixels, sizeof clean_pixels);
    if ((!clean_frame.height && !w1_create_picture(&clean_frame, FRAME_W, FRAME_H)) ||
        (!reference.height && !w1_create_picture(&reference, FRAME_W, FRAME_H))) return;
    put_picture(&board->frame, &clean_frame, 0, 0);
    uncover_frame(board);
    if (board->picker) scene->picker = board->picker->client;
    scene->marker = lift_marker();
    w1_win32_convert_frame(&clean_frame, clean_pixels);
    W1Picture window = part_of(&reference, MAP_X, MAP_Y, MAP_W, MAP_H);
    for (int pass = 0; pass < PASSES; ++pass) draw_block(&window, game.view.left, game.view.top, pass);
    w1_fill_rectangle(&reference, 8, 167, 624, 32, 3);
    w1_draw_panel_model(&reference, &scene->model);
    w1_win32_convert_frame(&reference, reference_pixels);
    compare_windows(scene);
    if (scene->native_panel) last_panel = scene->model;
}
