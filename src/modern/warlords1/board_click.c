/* Directions, selection and pointer clicks on the board. */
#include "board_internal.h"

void w1_board_direction(W1GameBoard *board, int direction)
{
    if (front_end.stage) return;
    static const int8_t dx[8] = {0, 1, 1, 1, 0, -1, -1, -1};
    static const int8_t dy[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
    if (direction < 0 || direction >= 8 ||
        (w1_board_prompt_active() && !choosing_city_on_map()))
        return;
    if (orders.selection.leader) {
        w1_step_player_army(&orders, (int16_t)direction);
        after_order(board);
    } else {
        w1_center_board(board, map_coordinate(board->focus_x + dx[direction], W1_MAP_WIDTH),
                        map_coordinate(board->focus_y + dy[direction], W1_MAP_HEIGHT));
    }
}

void w1_board_select_focus(W1GameBoard *board, int whole_stack)
{
    if (allow_orders && !w1_board_prompt_active()) {
        w1_order_player_tile(&orders, (int16_t)board->focus_x, (int16_t)board->focus_y, whole_stack);
        after_order(board);
    }
}

void w1_calibrate_board_pick(W1GameBoard *board, W1ReadTicks read_ticks)
{
    if (active_edition == W1_RETAIL_210)
        board->pick.speed_class = (int16_t)w1_measure_cpu_speed(read_ticks);
}

int w1_board_click_strategic_map(W1GameBoard *board, int pixel_x, int pixel_y)
{
    int city_map_active = choosing_city_on_map() || city_orders.mode == W1_REVIEW_CITY;
    if ((!city_map_active && w1_board_prompt_active()) ||
        pixel_x < 405 || pixel_x >= 623 || pixel_y < 1 || pixel_y >= 157)
        return 0;
    /* Cursor image 9 adds (13,7) before the map origin (411,7) is subtracted. */
    int x = (pixel_x - 398) / 2;
    int y = pixel_y;
    if (allow_orders) {
        x = (pixel_x + player_rules.cursor_hotspots[9][0] - 411) / 2;
        y = pixel_y + player_rules.cursor_hotspots[9][1] - 7;
    }
    if (board_feedback == tile_detail) board_feedback = NULL;
    w1_center_board_focus(&game.view, &focus_marker, (int16_t)x, (int16_t)y, present_focus_move, board);
    sync_keyboard_focus(board);
    draw_board(board);
    return 1;
}

static int16_t city_button(int16_t id)
{
    return (int16_t)(id == 2 ? city_orders.mode != W1_PICK_CITY : city_orders.mode != W1_PICK_VECTOR);
}

static int16_t city_under_pointer(int16_t x, int16_t y)
{
    return w1_owned_city_on_tile(&game.production, x, y);
}

static void send_to_city(int16_t x, int16_t y)
{
    choose_board_city(x, y, city_under_pointer(x, y));
}

static void tactical_click(W1GameBoard *board, int px, int py, unsigned buttons, int inspect, int city_order)
{
    static const W1PixelControls controls = {city_button, send_to_city, city_under_pointer};
    W1PixelClick click = {0};
    w1_prepare_player_pixel(&click, &orders, px, py, inspect, city_order);
    w1_dispatch_player_pixel(&click, (int16_t)buttons, &controls);
    if (city_order) {
        if (click.action == W1_PIXEL_REVIEW) choose_board_city(click.x, click.y, click.city);
        if (click.action == W1_PIXEL_REJECT) {
            board_feedback = NULL;
            w1_close_city_orders(&city_orders);
            orders.blocked_move_alert = 1;
        }
        draw_board(board);
    } else if (click.action == W1_PIXEL_INSPECT &&
               (unsigned)click.x < W1_MAP_WIDTH && (unsigned)click.y < W1_MAP_HEIGHT) {
        show_tile_info(board, click.x, click.y);
    } else {
        w1_apply_pixel_order(&orders, &board->pick, &click, px, py, 0);
        after_order(board);
    }
}

int w1_board_click(W1GameBoard *board, int pixel_x, int pixel_y,
                   unsigned buttons, int alt_down, int inspect)
{
    if (front_end.stage)
        return front_end_action(board, w1_front_end_click(&front_end, &board->frame, &font_sheet,
                                                          pixel_x, pixel_y));
    if (w1_board_computer_turn_active() && turns.phase == W1_TURN_COMPUTER)
        return 0; /* 16E8:0858 reads only the keyboard. */
    if (showing_about) {
        if (pixel_x >= about_cancel.x && pixel_x < about_cancel.x + about_cancel.width &&
            pixel_y >= about_cancel.y && pixel_y < about_cancel.y + about_cancel.height)
            return w1_board_answer(board, 13);
        return 1;
    }
    if (w1_board_showing_vector_arrival()) {
        int choice = w1_hit_test_vector_arrival_buttons(pixel_x, pixel_y);
        if (choice >= 0) return w1_board_answer(board, choice ? 13 : 27);
        return 1;
    }
    if (vector_review.active) {
        vector_review_click(pixel_x, pixel_y);
        draw_board(board);
        return 1;
    }
    if (quit_choice != W1_QUIT_CLOSED) {
        for (int choice = W1_QUIT_EXIT; choice <= W1_QUIT_CANCEL; ++choice) {
            W1Rectangle button = quit_button(choice);
            if (pixel_x >= button.x && pixel_x < button.x+button.width &&
                pixel_y >= button.y && pixel_y < button.y+button.height) {
                quit_choice = choice;
                return w1_board_answer(board, 13);
            }
        }
        return 1;
    }
    if (faction_options.active) {
        unsigned control = w1_faction_option_at(pixel_x, pixel_y);
        if (control) {
            faction_options.focus = control;
            w1_apply_faction_option(&faction_options, &game, control);
            draw_board(board);
        }
        return 1;
    }
    if (war_notices.index<war_notices.count) return w1_board_answer(board,13);
    if (disband != W1_DISBAND_IDLE) {
        if (disband == W1_DISBAND_HERO_ONLY) return w1_board_answer(board,13);
        if (pixel_y >= 188 && pixel_y < 199) {
            if (pixel_x >= 8 && pixel_x < 144) return w1_board_answer(board,'y');
            if (pixel_x >= 160 && pixel_x < 296) return w1_board_answer(board,'n');
        }
        return 0;
    }
    if (showing_heroes) {
        if (pixel_y >= 116 && pixel_y < 130) {
            if (pixel_x >= 70 && pixel_x < 115) return w1_board_answer(board, 'n');
            if (pixel_x >= 140 && pixel_x < 191) return w1_board_answer(board, 'p');
            if (pixel_x >= 212 && pixel_x < 250) return w1_board_answer(board, 13);
        }
        if (pixel_y >= 73 && pixel_y < 87 && pixel_x >= 16 && pixel_x < 54) return w1_board_answer(board, 'u');
        if (pixel_y >= 101 && pixel_y < 115 && pixel_x >= 11 && pixel_x < 49) return w1_board_answer(board, 'd');
        if (pixel_y >= 188 && pixel_y < 199) {
            if (pixel_x >= 8 && pixel_x < 152) return w1_board_answer(board, 13);
            if (pixel_x >= 160 && pixel_x < 312) return w1_board_answer(board, 'n');
            if (pixel_x >= 320 && pixel_x < 392) return w1_board_answer(board, 'p');
        }
        if (pixel_x >= 411 && pixel_x < 629 && pixel_y >= 7 && pixel_y < 163 &&
            w1_pick_report_hero(&orders, &hero_report, (int16_t)((pixel_x-411)/2), (int16_t)(pixel_y-7))) {
            draw_board(board);
            return 1;
        }
        return 0;
    }
    if (showing_stack) {
        if ((pixel_x >= 286 && pixel_x < 329 && pixel_y >= 144 && pixel_y < 158) ||
            (pixel_x >= 8 && pixel_x < 144 && pixel_y >= 188 && pixel_y < 199))
            return w1_board_answer(board,13);
        if (pixel_x >= 27 && pixel_x < 59 && pixel_y >= 25 && pixel_y < 26+15*stack_report.count) {
            int row = (pixel_y-25)/15;
            if (row == stack_report.count) --row;
            return w1_board_answer(board,'1'+row);
        }
        return 0;
    }
    if (showing_scores) return w1_board_answer(board,13);
    if (pixel_y >= 169 && pixel_y < 177 && pixel_x >= 224 && pixel_x < 288 &&
        turns.phase == W1_TURN_HUMAN && can_show_scores() && board_feedback != tile_detail)
        return w1_board_answer(board, 'f');
    if (pixel_y >= 179 && pixel_y < 187 && pixel_x >= 8 && pixel_x < 96 &&
        turns.phase == W1_TURN_HUMAN && can_show_scores()) {
        const char *message = board_feedback ? board_feedback : war_result_message();
        if (!message || !*message) return w1_board_answer(board, 'h');
    }
    if (pixel_y >= 179 && pixel_y < 187 && pixel_x >= 128 && pixel_x < 240 &&
        turns.phase == W1_TURN_HUMAN && can_show_scores()) {
        const char *message = board_feedback ? board_feedback : war_result_message();
        if (!message || strlen(message) < 15) return w1_board_answer(board, 'p');
    }
    if (pixel_y >= 179 && pixel_y < 187 && pixel_x >= 248 && pixel_x < 328 &&
        turns.phase == W1_TURN_HUMAN && can_show_scores()) {
        const char *message = board_feedback ? board_feedback : war_result_message();
        if (!message || strlen(message) < 30) return w1_board_answer(board, 'a');
    }
    if (pixel_y >= 179 && pixel_y < 187 && pixel_x >= 344 && pixel_x < 424 &&
        turns.phase == W1_TURN_HUMAN && can_show_scores()) {
        const char *message = board_feedback ? board_feedback : war_result_message();
        if (!message || strlen(message) < 42) return w1_board_answer(board, 's');
    }
    if (pixel_y >= 179 && pixel_y < 187 && pixel_x >= 440 && pixel_x < 504 &&
        turns.phase == W1_TURN_HUMAN && can_show_scores()) {
        const char *message = board_feedback ? board_feedback : war_result_message();
        if (!message || strlen(message) < 54) return w1_board_answer(board, 'g');
    }
    if (pixel_y >= 168 && pixel_y < 178 && pixel_x >= 408 && pixel_x < 520 && can_show_scores())
        return w1_board_answer(board, 'w');
    if (turns.phase == W1_TURN_OBSERVER_CONFIRM) {
        if (have_notice_text) return w1_board_answer(board,13);
        if (pixel_y >= 188 && pixel_y < 199) {
            if (pixel_x >= 8 && pixel_x < 152) return w1_board_answer(board, 27);
            if (pixel_x >= 160 && pixel_x < 312) return w1_board_answer(board, 13);
        }
        return 0;
    }
    if (advice.mode != W1_ADVICE_CLOSED)
        return w1_board_answer(board, w1_advice_click(advice.mode, pixel_x, pixel_y));
    if (ruin_choice_active()) {
        if (pixel_y >= 188 && pixel_y < 199) {
            if (pixel_x >= 8 && pixel_x < 144) return w1_board_answer(board,'y');
            if (pixel_x >= 160 && pixel_x < 272) return w1_board_answer(board,'n');
        }
        return 0;
    }
    if (showing_search_items || showing_library) {
        if (pixel_y >= 188 && pixel_y < 199 && pixel_x >= 8 && pixel_x < 152)
            return w1_board_answer(board, 13);
        return 0;
    }
    if (construction.action != W1_NO_CONSTRUCTION) {
        if (pixel_y >= 188 && pixel_y < 199) {
            if (pixel_x >= 8 && pixel_x < 144) return construction_key(board, 'y');
            if (pixel_x >= 160 && pixel_x < 272) return construction_key(board, 'n');
        }
        return 0;
    }
    if (item_menu != W1_ITEMS_CLOSED) {
        if (pixel_y >= 188 && pixel_y < 199) {
            if (pixel_x >= 8 && pixel_x < 144) return hero_item_key(board, 'g');
            if (pixel_x >= 160 && pixel_x < 296) return hero_item_key(board, 'd');
            if (pixel_x >= 320 && pixel_x < 432) return hero_item_key(board, 'i');
            if (pixel_x >= 448 && pixel_x < 544) return hero_item_key(board, 'x');
        }
        if (pixel_x >= 16 && pixel_x < 352 && pixel_y >= 25 && pixel_y < 25 + 9 * game.inventory.list.count) {
            highlighted_item = (pixel_y - 25) / 9;
            return hero_item_key(board, 13);
        }
        return 0;
    }
    if (city_orders.mode != W1_CITY_CLOSED) {
        if (w1_board_click_strategic_map(board, pixel_x, pixel_y)) return 1;
        if (city_orders.mode == W1_CITY_UNIT_INFO) {
            if (pixel_x >= 256 && pixel_x < 288 && pixel_y >= 112 && pixel_y < 126)
                return city_key(board, 13);
            return 0;
        }
        if (pixel_y >= 188 && pixel_y < 199) {
            int controls = city_review_controls_active();
            if (pixel_x >= 8 && pixel_x < 144) return city_key(board, controls ? 'b' : '[');
            if (pixel_x >= 160 && pixel_x < 296) return city_key(board, controls ? 'v' : ']');
            if (pixel_x >= 320 && pixel_x < 432) return city_key(board, controls ? 's' : 13);
            if (pixel_x >= 432 && pixel_x < 544) return city_key(board, 'x');
        }
        if (city_orders.mode == W1_REVIEW_CITY) {
            if (pixel_x >= 16 && pixel_x < 352 && pixel_y >= 46 && pixel_y < 46 + 13 * city_orders.count)
                return city_key(board, '1' + (pixel_y - 46) / 13);
            return 0;
        }
        if (pixel_x < 8 || pixel_x >= 368 || pixel_y < 5 || pixel_y >= 165) return 0;
        tactical_click(board, pixel_x, pixel_y, buttons, 0, 1);
        return 1;
    }
    if (turns.phase == W1_TURN_HUMAN && font_sheet.height &&
        pixel_x >= 528 && pixel_x < 624 && pixel_y >= 168 && pixel_y < 178)
        return w1_board_answer(board, 'z');
    if (font_sheet.height && pixel_y >= 188 && pixel_y < 199) {
        if (turns.phase == W1_TURN_HUMAN && pixel_x >= 160 && pixel_x < 312)
            return w1_board_answer(board, 'u');
        if (turns.phase == W1_TURN_HUMAN && pixel_x >= 320 && pixel_x < 440)
            return w1_board_answer(board, 'i');
        if (turns.phase == W1_TURN_HUMAN && pixel_x >= 448 && pixel_x < 528)
            return w1_board_answer(board, 'b');
        if (turns.phase == W1_TURN_HUMAN && pixel_x >= 536 && pixel_x < 624)
            return w1_board_answer(board, 'r');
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
    if (allow_orders && orders.selection.leader && pixel_x >= 528 && pixel_x < 624 && pixel_y >= 178 && pixel_y < 188) {
        const char *message = board_feedback ? board_feedback : war_result_message();
        if (!message || strlen(message) < 64) return w1_board_answer(board,'q');
    }
    if (active_edition == W1_RETAIL_210 && pixel_x >= 288 && pixel_x < 368 && pixel_y >= 168 && pixel_y < 178)
        return w1_board_answer(board,'m');
    if (allow_orders) {
        switch (w1_command_bar_button(pixel_x, pixel_y)) {
        case W1_DESELECT_BUTTON:
            if (orders.selection.leader) w1_board_deselect(board);
            return 1;
        case W1_CITY_PRODUCTION_BUTTON:
            return w1_board_answer(board, 'u');
        case W1_ARMY_INFO_BUTTON:
            return turns.phase == W1_TURN_HUMAN && can_show_scores()
                && open_board_report(board, W1_ARMY_INFO_REPORT);
        case W1_CENTER_BUTTON:
            return w1_board_answer(board, ' ');
        case W1_NEXT_BUTTON:
            return w1_board_answer(board, 'n');
        case W1_QUIT_BUTTON:
            return w1_board_answer(board, 10);
        case W1_DEFEND_BUTTON:
            return w1_board_answer(board, 11);
        default:
            break;
        }
    }
    if (w1_board_click_strategic_map(board, pixel_x, pixel_y)) return 1;
    if (allow_orders && pixel_x > 8 && pixel_x < 367 && pixel_y > 5 && pixel_y < 164) {
        int16_t x, y;
        board->pick.alt_down = (int16_t)alt_down;
        if (active_edition == W1_RETAIL_210) {
            tactical_click(board, pixel_x, pixel_y, buttons, inspect, 0);
            return 1;
        }
        if (w1_inspect_player_pixel(&orders, pixel_x, pixel_y, inspect, &x, &y)) {
            show_tile_info(board, x, y);
            return 1;
        }
        w1_order_player_mouse(&orders, &board->pick, (int16_t)pixel_x, (int16_t)pixel_y, buttons);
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
    if (front_end.stage) return 0;
    if (!orders.selection.leader || w1_board_menu_active())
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
    w1_focus_player_capital(&game);
    w1_center_board(board, game.view.x, game.view.y);
}
