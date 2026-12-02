#include "game_board.h"
#include "board_overlays.h"
#include "board_text.h"
#include "computer_strategy.h"
#include "hero_recruitment.h"
#include "player_orders.h"
#include "scenario.h"
#include "scenario_extensions.h"
#include "terrain_view.h"
#include "turns.h"
#include "warlords1.h"

#include <stdlib.h>
#include <string.h>

static W1SavedGame game;
static W1Army armies[W1_ARMY_SLOTS];
static uint16_t tiles[W1_MAP_WIDTH * W1_MAP_HEIGHT];
static W1Picture scenery, army_sheet, cursor_sheet, terrain, font_sheet;
static W1PlayerRules player_rules;
static W1PlayerOrders orders;
static W1TurnController turns;
static W1ProductionText production_text;
static W1HumanProduction production_dialog;
static W1ComputerRules computer_rules;
static W1ComputerContext computer_context;
static int have_computer_rules;
static char entered_name[20];
static uint32_t random_state;
static W1Edition active_edition;
static int allow_orders;
static unsigned cursor_phase;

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
    w1_release_picture(&cursor_sheet);
    w1_release_picture(&font_sheet);
    w1_release_picture(&terrain);
}

static void draw_selection(W1GameBoard *board)
{
    static const uint8_t side_color[8] = {1, 15, 14, 13, 12, 9, 8, 2};
    const W1Army *unit = orders.selection.leader;
    if (unit && cursor_sheet.height) {
        unsigned cell = cursor_phase + (orders.selection.group_active ? 4 : 0);
        w1_draw_selection_cursor(&cursor_sheet, &board->frame, unit->x - game.view.left,
                                 unit->y - game.view.top, cell, side_color[game.production.player]);
    }
}

static void draw_turn_panel(W1GameBoard *board)
{
    char status[79], message[79] = "";
    const char *action = "", *second = "", *third = "";
    int side = game.production.player;
    if (!font_sheet.height) return;
    sprintf(status, "Turn %d    Side %d    Gold %d", game.turn, side, game.player_records[side].gold);
    switch (turns.phase) {
    case W1_TURN_HUMAN:
        action = "End turn (Alt+E)";
        break;
    case W1_TURN_HERO:
        if (turns.offer.decision == W1_HERO_HIRE) {
            sprintf(message, "Hire a hero in %.20s for %d gold?",
                    game.production.cities[turns.offer.city].name, turns.offer.price);
            action = "Hire (Y)";
            second = "Decline (N)";
        } else {
            sprintf(message, "Name the hero in %.20s: %s", game.production.cities[turns.offer.city].name,
                    entered_name[0] ? entered_name : turns.offer.name);
            action = "Confirm (Enter)";
        }
        break;
    case W1_TURN_SURRENDER:
        strcpy(message, "Your opponents offer to surrender. Accept their surrender?");
        action = "Accept (Y)";
        second = "Decline (N)";
        break;
    case W1_TURN_PRODUCTION:
        snprintf(message, sizeof message, "%.78s", production_dialog.message);
        if (production_dialog.notice) {
            action = "Continue (Enter)";
        } else {
            action = "Repeat (Y)";
            second = "Stop (N)";
            third = "Repeat all (A)";
        }
        break;
    case W1_TURN_COMPUTER:
    case W1_TURN_COMPUTER_STRATEGY:
    case W1_TURN_COMPUTER_HERO_ORDERS:
        strcpy(message, "This computer turn is still under reconstruction.");
        break;
    case W1_TURN_COMPUTER_ARMIES:
        strcpy(message, "The computer has prepared its orders. Army marching is under reconstruction.");
        break;
    case W1_TURN_FINISHED:
        strcpy(message, "The game has ended.");
        break;
    }
    w1_draw_board_text(&board->frame, &font_sheet, 0, 1, 169, status, 78);
    w1_draw_board_text(&board->frame, &font_sheet, 0, 1, 179, message, 78);
    w1_draw_board_text(&board->frame, &font_sheet, 0, 1, 189, action, 19);
    w1_draw_board_text(&board->frame, &font_sheet, 0, 20, 189, second, 20);
    w1_draw_board_text(&board->frame, &font_sheet, 0, 40, 189, third, 39);
}

static void draw_board(W1GameBoard *board)
{
    W1BoardSprites sprites;
    sprites.army_sheet = &army_sheet;
    sprites.viewport = &terrain;
    sprites.transparent_color = 0;
    w1_draw_viewport_terrain(tiles, game.view.left, game.view.top, &scenery, &terrain);
    w1_draw_ground_items(&game, &sprites, -1, -1);
    w1_draw_visible_armies(&game, &sprites, orders.selection.leader, !orders.selection.group_active, -1, -1);
    put_picture(&terrain, &board->frame, 8, 5);
    draw_selection(board);
    draw_turn_panel(board);
}

void w1_center_board(W1GameBoard *board, int x, int y)
{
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
    draw_board(board);
}

static void after_order(W1GameBoard *board)
{
    cursor_phase = 0;
    /* Human orders update the viewport and can move its focus along the
     * route. Reapply the board redraw's original nine-by-eight clipping. */
    w1_center_board(board, game.view.x, game.view.y);
}

int w1_board_prompt_active(void)
{
    return font_sheet.height && turns.phase != W1_TURN_HUMAN;
}

int w1_board_end_turn(W1GameBoard *board)
{
    if (!font_sheet.height || turns.phase != W1_TURN_HUMAN) return 0;
    entered_name[0] = 0;
    w1_end_human_turn(&turns);
    while (turns.phase == W1_TURN_COMPUTER) {
        int previous_side = game.production.player;
        if (have_computer_rules)
            w1_start_computer_orders(&turns, &computer_context, &computer_rules, &player_rules, NULL);
        else
            w1_begin_computer_strategy(&turns, NULL);
        if (game.production.player == previous_side) break;
    }
    if (turns.phase != W1_TURN_SURRENDER) {
        w1_open_player_orders(&orders, active_edition, &game, &player_rules, &random_state);
        cursor_phase = 0;
    }
    board->focus_x = game.view.x;
    board->focus_y = game.view.y;
    draw_board(board);
    return 1;
}

int w1_board_answer(W1GameBoard *board, unsigned key)
{
    int yes = key == 'y' || key == 'Y';
    int no = key == 'n' || key == 'N';
    if (turns.phase == W1_TURN_PRODUCTION) {
        enum W1ProductionChoice choice;
        if (production_dialog.notice && key == 13) choice = W1_ACKNOWLEDGE_NOTICE;
        else if (!production_dialog.notice && yes) choice = W1_REPEAT_UNIT;
        else if (!production_dialog.notice && no) choice = W1_STOP_PRODUCTION;
        else if (!production_dialog.notice && (key == 'a' || key == 'A')) choice = W1_REPEAT_REMAINING;
        else return 0;
        w1_turn_production_input(&turns, choice);
    } else if (turns.phase == W1_TURN_SURRENDER && (yes || no)) {
        w1_answer_surrender(&turns, yes);
    } else if (turns.phase == W1_TURN_HERO && turns.offer.decision == W1_HERO_HIRE && (yes || no)) {
        w1_turn_hero_input(&turns, yes ? W1_ACCEPT_HIRE : W1_DECLINE_HIRE, NULL);
    } else if (turns.phase == W1_TURN_HERO && turns.offer.decision == W1_HERO_NAME) {
        size_t length = strlen(entered_name);
        if (key == 13) {
            w1_turn_hero_input(&turns, W1_CONFIRM_HERO_NAME, length ? entered_name : turns.offer.name);
        } else if (key == 8 && length) {
            entered_name[length - 1] = 0;
            draw_turn_panel(board);
            return 1;
        } else if (key >= 32 && key < 127 && length < (active_edition == W1_DEMO_102 ? 17u : 19u)) {
            entered_name[length] = (char)key;
            entered_name[length + 1] = 0;
            draw_turn_panel(board);
            return 1;
        } else return 0;
    } else return 0;
    draw_board(board);
    return 1;
}

void w1_board_direction(W1GameBoard *board, int direction)
{
    static const int8_t dx[8] = {0, 1, 1, 1, 0, -1, -1, -1};
    static const int8_t dy[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
    if (w1_board_prompt_active() || direction < 0 || direction >= 8)
        return;
    if (orders.selection.leader) {
        w1_step_player_army(&orders, (int16_t)direction);
        after_order(board);
    } else {
        w1_center_board(board, board->focus_x + dx[direction], board->focus_y + dy[direction]);
    }
}

void w1_board_select_focus(W1GameBoard *board, int whole_stack)
{
    if (allow_orders && !w1_board_prompt_active()) {
        w1_order_player_tile(&orders, (int16_t)board->focus_x, (int16_t)board->focus_y, whole_stack);
        after_order(board);
    }
}

int w1_board_click(W1GameBoard *board, int pixel_x, int pixel_y, int whole_stack)
{
    if (font_sheet.height && pixel_y >= 188 && pixel_y < 199) {
        if (turns.phase == W1_TURN_PRODUCTION) {
            if (pixel_x >= 8 && pixel_x < 144)
                return w1_board_answer(board, production_dialog.notice ? 13 : 'y');
            if (pixel_x >= 160 && pixel_x < 232) return w1_board_answer(board, 'n');
            if (pixel_x >= 320 && pixel_x < 440) return w1_board_answer(board, 'a');
            return 0;
        }
        if (pixel_x >= 8 && pixel_x < 144) {
            if (turns.phase == W1_TURN_HUMAN) return w1_board_end_turn(board);
            return w1_board_answer(board, turns.phase == W1_TURN_HERO &&
                                   turns.offer.decision == W1_HERO_NAME ? 13 : 'y');
        }
        if (pixel_x >= 160 && pixel_x < 248 &&
            (turns.phase == W1_TURN_SURRENDER || (turns.phase == W1_TURN_HERO && turns.offer.decision == W1_HERO_HIRE)))
            return w1_board_answer(board, 'n');
    }
    if (w1_board_prompt_active()) return 0;
    if (pixel_x >= 411 && pixel_x < 629 && pixel_y >= 7 && pixel_y < 163) {
        w1_center_board(board, (pixel_x - 411) / 2, pixel_y - 7);
        return 1;
    }
    if (allow_orders && pixel_x > 8 && pixel_x < 367 && pixel_y > 5 && pixel_y < 164) {
        w1_order_player_pixel(&orders, (int16_t)pixel_x, (int16_t)pixel_y, whole_stack);
        after_order(board);
        return 1;
    }
    return 0;
}

void w1_board_deselect(W1GameBoard *board)
{
    if (allow_orders && !w1_board_prompt_active()) {
        w1_deselect_player_army(&orders);
        after_order(board);
    }
}

int w1_board_animate_selection(W1GameBoard *board)
{
    if (!orders.selection.leader)
        return 0;
    cursor_phase = (cursor_phase + 1) & 3;
    draw_selection(board);
    return 1;
}

int w1_save_board_copy(const char *path)
{
    if (w1_board_prompt_active()) {
        fprintf(stderr, "The original save format requires an active human turn. No save written to %s.\n", path);
        return 0;
    }
    return w1_write_new_save(path, active_edition, &game);
}

void w1_center_on_capital(W1GameBoard *board)
{
    const W1SavedPlayer *player = &game.player_records[game.production.player];
    w1_center_board(board, player->capital_x, player->capital_y);
}

int w1_open_board(W1GameBoard *board, const char *tables, const char *pictures, const char *save,
                  uint16_t session_seed)
{
    W1Edition edition;
    static W1ScenarioSetup setup;
    static W1HeroRules hero_rules;
    W1PaletteTables palettes;
    W1Picture minimap = {0};
    FILE *file = fopen(tables, "rb");
    int loaded;
    int have_reports = 0;
    have_computer_rules = 0;
    game.production.armies = armies;
    game.production.tiles = tiles;
    loaded = w1_read_scenario_tables(file, &edition, &game, &setup) &&
             w1_read_hero_rules(file, &hero_rules) && w1_read_palette_tables(file, &palettes);
    allow_orders = 0;
    if (loaded) {
        int next = fgetc(file);
        if (next != EOF) {
            ungetc(next, file);
            loaded = allow_orders = w1_read_player_rules(file, &player_rules);
        } else if (ferror(file)) {
            loaded = 0;
        } else {
            fprintf(stderr, "Map navigation enabled. Regenerate %s with prepare_scenario.py for army orders.\n", tables);
        }
    }
    if (loaded && allow_orders) {
        have_reports = w1_read_scenario_extension(file, "W1REPORT", &production_text, sizeof production_text);
        have_computer_rules = w1_read_computer_rules(file, &computer_rules);
        loaded = have_reports >= 0 && have_computer_rules >= 0 &&
                 (!have_reports || w1_open_production_dialog(&production_dialog, &production_text));
    }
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
             (!allow_orders || (load_sheet(&cursor_sheet, edition, pictures, "CURS") &&
                                cursor_sheet.width == 240 && cursor_sheet.height == 40)) &&
             w1_create_picture(&terrain, W1_TERRAIN_VIEW_WIDTH, W1_TERRAIN_VIEW_HEIGHT);
    if (loaded) {
        active_edition = edition;
        cursor_phase = 0;
        w1_ms_srand(&random_state, session_seed);
        w1_open_player_orders(&orders, edition, &game, &player_rules, &random_state);
        w1_open_turns(&turns, edition, &game, &hero_rules, &random_state);
        if (have_reports) turns.production = &production_dialog;
        if (have_computer_rules) w1_open_computer_context(&computer_context, &computer_rules, &player_rules);
        if (allow_orders && (!load_sheet(&font_sheet, edition, pictures, "FONTS") ||
                             font_sheet.width != 256 || font_sheet.height != 120)) {
            w1_release_picture(&font_sheet);
            fprintf(stderr, "Add the original FONTS picture to enable turn controls.\n");
        }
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
