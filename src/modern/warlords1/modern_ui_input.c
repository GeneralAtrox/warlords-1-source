/* The Modern UI's pointer and keys. Everything ends in the board's own entry points, with the
 * pointer position translated to the 640x200 screen they expect. */
#include "board_internal.h"
#include "modern_ui.h"
#include <assert.h>

/* A board position that is on no control and no menu. */
enum { NOWHERE_X = 0, NOWHERE_Y = 100 };

static int inside(const RECT *at, int x, int y)
{
    return x >= at->left && x < at->right && y >= at->top && y < at->bottom;
}

static int scale_to(int value, int length, int units)
{
    return length > 0 ? (int)((2 * (int64_t)value + 1) * units / (2 * (int64_t)length)) : 0; /* the pixel's centre */
}

static void point_at(W1GameBoard *board, int x, int y, int present)
{
    board->pointer_x = x;
    board->pointer_y = y;
    board->mouse_present = present;
}

/* Click the board point that a drawn part of the frame shows under the pointer. */
static int click_part(W1GameBoard *board, const RECT *at, const W1Rectangle *from, int x, int y, unsigned buttons, int inspect)
{
    int px = from->x + scale_to(x - at->left, at->right - at->left, from->width);
    int py = from->y + scale_to(y - at->top, at->bottom - at->top, from->height);
    int city_map = choosing_city_on_map() || city_orders.mode == W1_REVIEW_CITY;
    if (px >= 408 && py >= 5 && py < 165 && (city_map || !w1_board_prompt_active())) {
        /* The board adds its map pointer's hotspot; here the arrow's tip already points. */
        px = px - player_rules.cursor_hotspots[9][0] < 405 ? 405 : px - player_rules.cursor_hotspots[9][0];
        py = py - player_rules.cursor_hotspots[9][1] < 1 ? 1 : py - player_rules.cursor_hotspots[9][1];
    }
    point_at(board, px, py, 1);
    return w1_board_click(board, px, py, buttons, board->pick.alt_down, inspect);
}

/* The board shifts a map position by its pointer's hotspot, which depends on the tile. Move the
 * position inside the tile until the board reads the tile that the arrow's tip is on. */
static void aim(int tile_x, int tile_y, int *u, int *v, int inspect)
{
    int left = 8 + 40 * (tile_x - game.view.left), top = 5 + 20 * (tile_y - game.view.top);
    *u = *u < 1 ? 1 : *u > 38 ? 38 : *u;
    *v = *v < 1 ? 1 : *v > 18 ? 18 : *v;
    for (int attempt = 0; attempt < 6; ++attempt) {
        int16_t x, y;
        int cursor = city_orders.mode != W1_CITY_CLOSED ?
            w1_city_order_pointer_tile(&orders, left + *u, top + *v, &x, &y) :
            w1_player_pointer_tile(&orders, left + *u, top + *v, inspect, &x, &y);
        if (x == tile_x && y == tile_y) return;
        int most_u = 39 - player_rules.cursor_hotspots[cursor][0], most_v = 19 - player_rules.cursor_hotspots[cursor][1];
        if (*u > most_u) *u = most_u;
        if (*v > most_v) *v = most_v;
    }
    *u = 10;
    *v = 2;
}

/* Click a map tile at a position inside it. A tile outside the nine-by-eight view is clicked
 * through a view moved just far enough to hold it; the view returns unless the order moved it. */
static int click_tile(W1GameBoard *board, int tile_x, int tile_y, int u, int v, unsigned buttons, int inspect)
{
    const W1Viewport kept = game.view;
    W1Viewport reach = kept;
    if (tile_x < kept.left) reach.x = (int16_t)(tile_x + 4);
    if (tile_x > kept.right) reach.x = (int16_t)(tile_x - 4);
    if (tile_y < kept.top) reach.y = (int16_t)(tile_y + 4);
    if (tile_y > kept.bottom) reach.y = (int16_t)(tile_y - 3);
    int outside = reach.x != kept.x || reach.y != kept.y;
    if (outside) {
        w1_center_viewport(&reach);
        game.view = reach;
    }
    aim(tile_x, tile_y, &u, &v, inspect);
    int px = 8 + 40 * (tile_x - game.view.left) + u, py = 5 + 20 * (tile_y - game.view.top) + v;
    point_at(board, px, py, !outside);
    int changed = w1_board_click(board, px, py, buttons, board->pick.alt_down, inspect);
    if (outside && !memcmp(&game.view, &reach, sizeof reach)) {
        game.view = kept;
        sync_keyboard_focus(board);
        if (changed) draw_board(board);
    }
    assert(game.view.right - game.view.left == 8 && game.view.bottom - game.view.top == 7);
    return changed;
}

static int menu_row_point(int row)
{
    int y = MENU_Y + 2 + row * 10;
    for (int i = 0; i <= row; ++i) y += 2 * board_menus[menu_heading].rows[i].separator_before;
    return y + 4;
}

static int heading_point(int heading)
{
    return board_menus[heading == MENU_END && active_edition != W1_RETAIL_210 ? MENU_SETTINGS : heading].x + 4;
}

static int press_heading(W1GameBoard *board, int heading)
{
    int was_open = menu_background.height ? menu_heading : w1_display_menu_open ? W1_DISPLAY_HEADING : -1;
    if (menu_background.height && (heading == W1_DISPLAY_HEADING || heading == was_open))
        close_board_menu(board, 0, 0);
    w1_display_menu_open = heading == W1_DISPLAY_HEADING && was_open != heading;
    w1_display_menu_row = -1;
    if (heading != W1_DISPLAY_HEADING && heading != was_open)
        w1_board_menu_pointer(board, heading_point(heading), 0, W1_MENU_PRESS);
    return 1;
}

/* Menus stay open after a click, and a second click chooses. Returns -1 when no menu took it. */
static int menu_pointer(W1GameBoard *board, const W1ModernLayout *layout, int x, int y, enum W1MenuPointerEvent event)
{
    int heading = w1_modern_heading_at(layout, x, y), row = w1_modern_row_at(layout, x, y);
    int open = menu_background.height || w1_display_menu_open;
    if (event == W1_MENU_PRESS && heading >= 0) return press_heading(board, heading);
    if (!open) return event == W1_MENU_PRESS && inside(&layout->menu, x, y) ? 0 : -1;
    if (w1_display_menu_open) {
        int changed = row != w1_display_menu_row;
        w1_display_menu_row = row;
        if (event == W1_MENU_MOVE || (event == W1_MENU_RELEASE && row < 0)) return changed;
        w1_display_menu_open = 0;
        if (row >= 0) w1_set_ui_mode((enum W1UiMode)row);
        return 1;
    }
    if (event == W1_MENU_PRESS && row < 0) return close_board_menu(board, 0, 0);
    if (event == W1_MENU_RELEASE && row < 0) { dragging_menu = 0; return 0; }
    if (event == W1_MENU_MOVE && heading == W1_DISPLAY_HEADING) return 0;
    if (heading >= 0) return w1_board_menu_pointer(board, heading_point(heading), 0, event);
    if (row < 0) return w1_board_menu_pointer(board, NOWHERE_X, NOWHERE_Y, event);
    return w1_board_menu_pointer(board, heading_point(menu_heading), menu_row_point(row), event);
}

static int click_panel(W1GameBoard *board, const W1ModernLayout *layout, const W1ModernScene *scene,
                       int x, int y, unsigned buttons, int inspect)
{
    static const W1Rectangle from = {8, 167, 624, 32};
    RECT at = w1_modern_frame_panel(layout);
    if (!scene->native_panel)
        return inside(&at, x, y) ? click_part(board, &at, &from, x, y, buttons, inspect) :
                                   w1_board_click(board, NOWHERE_X, NOWHERE_Y, buttons, 0, inspect);
    W1ModernButton list[W1_MODERN_BUTTONS];
    int count = w1_modern_buttons(layout, &scene->model, list);
    for (int i = 0; i < count; ++i)
        if (list[i].key && inside(&list[i].at, x, y))
            return list[i].key == 0x112 ? w1_board_end_turn(board) : w1_board_answer(board, list[i].key);
    /* A click beside the buttons still answers a notice, which any click of the original does. */
    return scene->model.kind == W1_PANEL_NOTICE ? w1_board_click(board, NOWHERE_X, NOWHERE_Y, buttons, 0, inspect) : 0;
}

static int click_map(W1GameBoard *board, const W1ModernLayout *layout, int x, int y, unsigned buttons, int inspect)
{
    const W1ModernCamera *camera = &layout->camera;
    const RECT *at = &layout->canvas;
    int px = scale_to(x - at->left, at->right - at->left, camera->cols * 40);
    int py = scale_to(y - at->top, at->bottom - at->top, camera->rows * 20);
    if (!inside(at, x, y)) return 0;
    return click_tile(board, camera->left + px / 40, camera->top + py / 20, px % 40, py % 20, buttons, inspect);
}

static int click_frame(W1GameBoard *board, int width, int height, int x, int y, unsigned buttons, int inspect)
{
    RECT at = w1_fit_board(width, height);
    if (!inside(&at, x, y)) return 0;
    int px = scale_to(x - at.left, at.right - at.left, 640), py = scale_to(y - at.top, at.bottom - at.top, 200);
    point_at(board, px, py, 1);
    if (!board->picker) return w1_board_click(board, px, py, buttons, board->pick.alt_down, inspect);
    if (!(buttons & 1)) return 0;
    w1_picker_click(board, px, py);
    return 1;
}

int w1_modern_pointer(W1GameBoard *board, int width, int height, int x, int y,
                      enum W1MenuPointerEvent event, unsigned buttons, int inspect)
{
    static const W1Rectangle side = {368, 5, 264, 160};
    W1ModernLayout layout;
    W1ModernScene scene;
    board->mouse_present = 0;
    if (!w1_modern_available(board))
        return event == W1_MENU_PRESS && click_frame(board, width, height, x, y, buttons, inspect);
    w1_modern_layout(&layout, width, height, w1_ui_mode());
    if (board->picker) {
        const W1Rectangle *client = &board->picker->client;
        RECT at = w1_modern_picker_pane(&layout, client);
        if (event != W1_MENU_PRESS || !(buttons & 1) || !inside(&at, x, y)) return 0;
        w1_picker_click(board, client->x + scale_to(x - at.left, at.right - at.left, client->width),
                        client->y + scale_to(y - at.top, at.bottom - at.top, client->height));
        return 1;
    }
    int menu = menu_pointer(board, &layout, x, y, event);
    if (menu >= 0) return menu;
    if (event != W1_MENU_PRESS) {
        /* The + and = keys act on the tile under the pointer, when the game's own view holds it. */
        const RECT *at = &layout.canvas;
        int px = scale_to(x - at->left, at->right - at->left, layout.camera.cols * 40);
        int py = scale_to(y - at->top, at->bottom - at->top, layout.camera.rows * 20);
        px += 8 + 40 * (layout.camera.left - game.view.left);
        py += 5 + 20 * (layout.camera.top - game.view.top);
        point_at(board, px, py, inside(&layout.map, x, y) && px >= 8 && px < 368 && py >= 5 && py < 165);
        return 0;
    }
    w1_modern_scene(board, &scene);
    if (inside(&layout.panel, x, y)) return click_panel(board, &layout, &scene, x, y, buttons, inspect);
    if (scene.overlay) {
        RECT at = w1_modern_pane(&layout, &scene);
        if (inside(&at, x, y)) return click_part(board, &at, &scene.pane_from, x, y, buttons, inspect);
        if (inside(&layout.map, x, y)) return w1_board_click(board, NOWHERE_X, NOWHERE_Y, buttons, 0, inspect);
    }
    if (inside(&layout.side, x, y)) return click_part(board, &layout.side, &side, x, y, buttons, inspect);
    return inside(&layout.map, x, y) ? click_map(board, &layout, x, y, buttons, inspect) : 0;
}

int w1_ui_pointer(W1GameBoard *board, HWND window, int x, int y, enum W1MenuPointerEvent event,
                  unsigned buttons, int inspect)
{
    RECT client;
    GetClientRect(window, &client);
    return w1_modern_pointer(board, client.right, client.bottom, x, y, event, buttons, inspect);
}
