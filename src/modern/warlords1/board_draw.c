/* Drawing the board, the focus marker and board orders. */
#include "board_internal.h"

static uint8_t focus_background[4][9][4];

void focus_backing(W1Picture *frame, W1FocusMarker marker, int restore)
{
    int x = (411 + 2 * marker.x) / 8, y = 7 + marker.y;
    /* This 32-pixel backing strip follows the same linear addressing as the sprite. */
    for (int p = 0; p < 4; ++p) {
        for (int row = 0; row < 9; ++row) {
            uint8_t *dest = frame->planes[p] + (y+row)*frame->stride + x;
            if (restore) memcpy(dest, focus_background[p][row], 4);
            else memcpy(focus_background[p][row], dest, 4);
        }
    }
}

void draw_focus_sprite(W1Picture *frame, W1FocusMarker marker)
{
    focus_backing(frame, marker, 0);
    w1_draw_focus_marker(&army_sheet, frame, marker.x, marker.y, 0);
    focus_drawn = 1;
}

void present_focus_move(void *context, W1FocusMarker from, W1FocusMarker to)
{
    W1GameBoard *board = context;
    if (focus_drawn) focus_backing(&board->frame, from, 1);
    draw_focus_sprite(&board->frame, to);
    w1_present_focus_step(board);
}

void draw_board(W1GameBoard *board)
{
    if (focus_drawn) {
        focus_backing(&board->frame, focus_marker, 1);
        focus_drawn = 0;
    }
    W1BoardSprites sprites;
    /* The 360x160 map occupies a byte-aligned rectangle of the board's own planes. */
    W1Picture terrain;
    terrain.width = W1_TERRAIN_VIEW_WIDTH;
    terrain.height = W1_TERRAIN_VIEW_HEIGHT;
    terrain.stride = board->frame.stride;
    for (int plane = 0; plane < 4; ++plane)
        terrain.planes[plane] = board->frame.planes[plane] + 5 * terrain.stride + 1;
    if (allow_orders && !orders.selection.leader && !w1_board_menu_active())
        keyboard_focus = w1_keyboard_focus_action(&game, 0);
    sprites.army_sheet = &army_sheet;
    sprites.viewport = &terrain;
    sprites.transparent_color = 0;
    w1_draw_viewport_terrain(tiles, game.view.left, game.view.top, &scenery, &terrain);
    w1_draw_ground_items(&game, &sprites, -1, -1);
    w1_draw_visible_armies(&game, &sprites, orders.selection.leader, !orders.selection.group_active, -1, -1);
    draw_selection(board);
    put_picture(&minimap, &board->frame, 408, 5);
    if (w1_board_showing_vector_arrival()) {
        int home = armies[turns.deliveries.pending_army].home_city;
        const W1ProductionCity *cities = game.production.cities;
        int dest = turns.deliveries.city;
        if ((unsigned)home < W1_CITY_COUNT)
            w1_draw_strategic_marker(&army_sheet, &board->frame, 408, 5, cities[home].x, cities[home].y, 1);
        w1_draw_strategic_marker(&army_sheet, &board->frame, 408, 5, cities[dest].x, cities[dest].y, 0);
    } else if (vector_review.active && vector_review.target >= 0)
        w1_draw_city_vector_targets(&game.production, &army_sheet, &board->frame, 408, 5,
                                    vector_review.displayed_destination >= 0 ? vector_review.displayed_destination : vector_review.city);
    else if (vector_review.active)
        w1_paint_vector_review_map(&board->frame, &army_sheet, &game.production, vector_review.city);
    else if (city_orders.mode == W1_REVIEW_CITY || city_orders.mode == W1_CITY_UNIT_INFO)
        w1_draw_city_vector_route(&game.production, &army_sheet, &board->frame, 408, 5, city_orders.city);
    else if (city_orders.mode == W1_PICK_VECTOR)
        w1_draw_city_vector_targets(&game.production, &army_sheet, &board->frame, 408, 5, city_orders.city);
    else if (turns.phase == W1_TURN_PRODUCTION) {
        for (unsigned i = 0; i < production_dialog.map_mark_count; ++i) {
            const W1ProductionCity *city = &game.production.cities[production_dialog.map_cities[i]];
            w1_draw_strategic_marker(&army_sheet, &board->frame, 408, 5, city->x, city->y,
                                     production_dialog.map_markers[i]);
        }
    } else if (showing_scores != W1_PRODUCTION_CHART && showing_scores != W1_ARMIES_CHART &&
             showing_scores != W1_FIND_HEROES && showing_scores != W1_ARMY_INFO_REPORT &&
             showing_scores != W1_SPECIAL_LOCATIONS)
        w1_draw_strategic_cities(&game.production, &army_sheet, &board->frame, 408, 5);
    if (!vector_review.active && !showing_heroes &&
        showing_scores != W1_PRODUCTION_CHART && showing_scores != W1_ARMIES_CHART &&
        showing_scores != W1_FIND_HEROES && showing_scores != W1_ARMY_INFO_REPORT &&
        showing_scores != W1_SPECIAL_LOCATIONS) {
        focus_marker = w1_focus_marker_target(game.view.x, game.view.y);
        draw_focus_sprite(&board->frame, focus_marker);
    }
    draw_turn_panel(board);
    if (city_orders.mode == W1_CITY_UNIT_INFO) {
        int type = city_orders.types[city_orders.slot];
        w1_draw_city_unit_details(&board->frame, &fantasy_font, &font_sheet, &city_unit_art,
                                   &report_text, &game.production.cities[city_orders.city],
                                   type, production_text.units[type], 1);
        w1_draw_board_text(&board->frame, &font_sheet, 0, 32, 113, " OK ", 4);
    }
    paint_surrender_scroll(board);
}

void open_board_orders(W1GameBoard *board)
{
    w1_open_player_orders(&orders, active_edition, &game, &player_rules, &random_state);
    orders.present_combat = present_combat;
    orders.display = board;
}

int map_coordinate(int value, int limit)
{
    return value < 0 ? 0 : value >= limit ? limit - 1 : value;
}

void sync_keyboard_focus(W1GameBoard *board)
{
    board->focus_x = map_coordinate(game.view.x, W1_MAP_WIDTH);
    board->focus_y = map_coordinate(game.view.y, W1_MAP_HEIGHT);
}

void w1_center_board(W1GameBoard *board, int x, int y)
{
    if (board_feedback == tile_detail) board_feedback = NULL;
    game.view.x = (int16_t)x;
    game.view.y = (int16_t)y;
    w1_center_viewport(&game.view);
    sync_keyboard_focus(board);
    draw_board(board);
}

void after_order(W1GameBoard *board)
{
    cursor_phase = 0;
    /* Human orders update the viewport and can move its focus along the
     * route. Reapply the board redraw's original nine-by-eight clipping. */
    w1_center_board(board, game.view.x, game.view.y);
}
