/* The board key handler. */
#include "board_internal.h"

int w1_board_answer(W1GameBoard *board, unsigned key)
{
    if (front_end.stage)
        return front_end_action(board, w1_front_end_key(&front_end, &board->frame, &font_sheet, key));
    if (key >= 0x13b && key <= 0x13e) return 0; /* F1-F4 belong to the setup screen. */
    if (showing_about) {
        if (key == 13) {
            showing_about = 0;
            draw_board(board);
        }
        return 1;
    }
    if ((key == '?' || key == '/') && font_sheet.height && turns.phase == W1_TURN_HUMAN && !w1_board_menu_active()) {
        showing_about = 1;
        draw_board(board);
        return 1;
    }
    if (menu_background.height) {
        if (dragging_menu) return 1;
        if (key == 13 || key == 27) return close_board_menu(board, key == 13, 1);
        if (key == 0x14b || key == 0x14d) {
            int step = key == 0x14b ? -1 : 1;
            int next = menu_heading + step;
            if (next == MENU_SETTINGS && active_edition != W1_RETAIL_210) next += step;
            if (next >= MENU_ABOUT && next <= MENU_END) {
                hide_board_menu(board);
                open_board_menu(board, next, 0);
            } else menu_alert = 1;
            return 1;
        }
        if (key == 0x148 || key == 0x150) {
            int next = menu_row + (key == 0x148 ? -1 : 1);
            if (next >= 0 && next < board_menus[menu_heading].count) menu_row = next;
            else menu_alert = 1;
        }
        draw_board_menu(board);
        return 1;
    }
    if (allow_orders && font_sheet.height && turns.phase == W1_TURN_HUMAN && !w1_board_menu_active()) {
        for (int i = MENU_ABOUT; i <= MENU_END; ++i)
            if (key == board_menus[i].accelerator && (i != MENU_SETTINGS || active_edition == W1_RETAIL_210))
                return open_board_menu(board, i, i == last_menu_heading ? last_menu_row : 0);
    }
    if (w1_board_showing_vector_arrival()) {
        w1_answer_vector_arrival(&turns, w1_decode_vector_arrival_key(key));
        redraw_handoff(board);
        return 1;
    }
    if (vector_review.active) {
        unsigned control = 0;
        if (key >= 0x13f && key <= 0x142)
            w1_select_vector_production_slot(&vector_review, (int)(key - 0x13f));
        else switch (key) {
        case 'p': case 'P': control = W1_REVIEW_PRODUCE; break;
        case 'l': case 'L': control = W1_REVIEW_LOCATE; break;
        case 's': case 'S': control = W1_REVIEW_STOP; break;
        case ']': control = vector_review.target >= 0 ? W1_REVIEW_FORWARD : W1_REVIEW_NEXT; break;
        case '[': control = vector_review.target >= 0 ? W1_REVIEW_BACKWARD : W1_REVIEW_PREV; break;
        case 9: case 0x10f: case 0x14b: case 0x14d: case 0x148: case 0x150:
            vector_review.focus = w1_next_review_focus(vector_review.focus, key, vector_review.target >= 0);
            break;
        case 13:
            control = vector_review.focus;
            if (!control) control = vector_review.target >= 0 ? W1_REVIEW_CONFIRM : W1_REVIEW_OK;
            break;
        }
        if (control) w1_apply_review_control(&vector_review, &game, control);
        draw_board(board);
        return 1;
    }
    if (quit_choice != W1_QUIT_CLOSED) {
        if (key == 9 || key == 0x14d) quit_choice = W1_QUIT_CANCEL;
        else if (key == 0x10f || key == 0x14b) quit_choice = W1_QUIT_EXIT;
        else if (key == 13) {
            board->finished = quit_choice == W1_QUIT_EXIT;
            quit_choice = W1_QUIT_CLOSED;
        } else return 1;
        draw_board(board);
        return 1;
    }
    if (key == 17 && font_sheet.height && turns.phase == W1_TURN_HUMAN && !w1_board_menu_active()) {
        quit_choice = W1_QUIT_EXIT;
        draw_board(board);
        return 1;
    }
    if (faction_options.active) {
        if (key == 13) {
            w1_apply_faction_option(&faction_options, &game, faction_options.focus);
        } else if (key == 9 || key == 0x10f || key == 0x148 || key == 0x150 ||
                   key == 0x14b || key == 0x14d) {
            w1_move_option_focus(&faction_options, key);
        }
        draw_board(board);
        return 1;
    }
    if (key == 19) return open_campaign_picker(board, 1, 0);
    if ((key == 0x11f || key == 0x126) && turns.phase == W1_TURN_HUMAN && !w1_board_menu_active()) {
        if (active_edition == W1_RETAIL_210)
            return open_campaign_picker(board, key == 0x11f, 1);
        board_feedback = key == 0x11f ? "Saving is unavailable in the demo." : "Loading is unavailable in the demo.";
        draw_board(board);
        return 1;
    }
    int yes = key == 'y' || key == 'Y';
    int no = key == 'n' || key == 'N';
    if (war_notices.index<war_notices.count) {
        notice_ticks=0;
        if (++war_notices.index==war_notices.count) {
            copy_war_panel(board,1);
            if (turns.phase==W1_TURN_FINISHED && turns.ending.outcome==W1_NO_SURVIVORS) {
                board->finished=1;
                return 1;
            }
            if (!watching_computers()) run_computer_sides(0);
            redraw_handoff(board);
        } else {
            play_notice_page_sound();
            draw_board(board);
        }
        return 1;
    }
    if (disband != W1_DISBAND_IDLE) {
        if (disband == W1_DISBAND_CONFIRM) {
            if (!yes && !no && key != 27) return 0;
            if (yes) w1_disband_selected_armies(&orders);
        }
        disband = W1_DISBAND_IDLE;
        board_feedback = NULL;
        after_order(board);
        return 1;
    }
    if (showing_heroes) {
        if (key == 13 || key == 'o' || key == 'O') {
            showing_heroes = 0;
        } else if (key == 'n' || key == 'N' || key == 'p' || key == 'P') {
            if (hero_report.count > 1)
                w1_cycle_report_hero(&orders, &hero_report, key == 'n' || key == 'N');
        } else if (key == 'u' || key == 'U' || key == 'd' || key == 'D') {
            w1_scroll_hero_items(&game.inventory, &hero_report, key == 'd' || key == 'D');
        } else return 0;
        draw_board(board);
        return 1;
    }
    if (showing_stack) {
        if (key == 13) {
            w1_apply_stack_report(&orders,&stack_report);
            showing_stack = 0;
            after_order(board);
        } else if (key >= '1' && key <= '8' && w1_toggle_stack_member(&stack_report, key-'1')) {
            draw_board(board);
        } else return 0;
        return 1;
    }
    if (showing_scores) {
        showing_scores = W1_NO_CHART;
        copy_war_panel(board,1);
        draw_board(board);
        return 1;
    }
    if ((key == 'j' || key == 'J') && active_edition == W1_RETAIL_210 && can_show_scores())
        return open_board_report(board, W1_SPECIAL_LOCATIONS);
    int gold_requested = (key == 'g' || key == 'G') && turns.phase == W1_TURN_HUMAN;
    int cities_requested = (key == 's' || key == 'S') && turns.phase == W1_TURN_HUMAN;
    int armies_requested = (key == 'a' || key == 'A') && turns.phase == W1_TURN_HUMAN;
    int production_requested = (key == 'p' || key == 'P') && turns.phase == W1_TURN_HUMAN;
    int hatreds_requested = (key == 'h' || key == 'H') && turns.phase == W1_TURN_HUMAN;
    int find_requested = (key == 'f' || key == 'F') && turns.phase == W1_TURN_HUMAN;
    if ((key == 'w' || key == 'W' || gold_requested || cities_requested || armies_requested ||
         production_requested || hatreds_requested || find_requested) && can_show_scores()) {
        if (find_requested) return open_board_report(board, W1_FIND_HEROES);
        if (hatreds_requested) return open_board_report(board, W1_HATREDS_REPORT);
        if (production_requested) return open_board_report(board, W1_PRODUCTION_CHART);
        if (armies_requested) return open_board_report(board, W1_ARMIES_CHART);
        if (cities_requested) return open_board_report(board, W1_CITIES_CHART);
        if (gold_requested) return open_board_report(board, W1_GOLD_CHART);
        return open_board_report(board, W1_WINNING_CHART);
    }
    if (watching_computers()) {
        if (turns.phase == W1_TURN_OBSERVER_CONFIRM) {
            if (have_notice_text && report_background) copy_war_panel(board,1);
            w1_answer_observer(&turns,key==27);
            redraw_handoff(board);
        } else {
            if (key != 13 && key != 27) return 0;
            turns.ending.stop_computers = key == 27;
            w1_board_observe_turn(board);
        }
        return 1;
    }
    if (advice.mode != W1_ADVICE_CLOSED) {
        if (!w1_handle_advice_key(&orders, &advice, key, &advice_names, search_message)) return 0;
        board_feedback = search_message;
        draw_board(board);
        return 1;
    }
    if (ruin_choice_active()) {
        if (!yes && !no && key != 27) return 0;
        w1_answer_hero_ruin(&orders,&ruin,yes);
        describe_ruin();
        draw_board(board);
        return 1;
    }
    if (city_orders.mode != W1_CITY_CLOSED) return city_key(board, key);
    if (construction.action != W1_NO_CONSTRUCTION) return construction_key(board, key);
    if (showing_search_items || showing_library) {
        if (key != 13 && key != 27 && key != 'x' && key != 'X') return 0;
        showing_library = 0;
        showing_search_items = 0;
        board_feedback = NULL;
        draw_board(board);
        return 1;
    }
    if ((key == 't' || key == 'T') && turns.phase == W1_TURN_HUMAN && font_sheet.height)
        return hero_item_key(board, 'g');
    if (item_menu != W1_ITEMS_CLOSED ||
        (turns.phase == W1_TURN_HUMAN && font_sheet.height &&
         (key == 'i' || key == 'I' || key == 'd' || key == 'D')))
        return hero_item_key(board, key);
    if (!allow_orders && (key == 'c' || key == 'C' || key == 0x147)) {
        w1_center_on_capital(board);
        return 1;
    }
    if (allow_orders && turns.phase == W1_TURN_HUMAN) {
        if (active_edition == W1_RETAIL_210 && font_sheet.height && (key == 'o' || key == 'O')) {
            w1_open_faction_options(&faction_options, &game);
            board_feedback = NULL;
            draw_board(board);
            return 1;
        }
        if (key == 0x118) {
            w1_toggle_observe(&march_state.observe_all);
            board_feedback = march_state.observe_all ? "Observe on." : "Observe off.";
            draw_board(board);
            return 1;
        }
        if (key == 0x132) {
            w1_toggle_sound(&sound_enabled);
            board_feedback = sound_enabled ? "Sound on." : "Sound off.";
            draw_board(board);
            return 1;
        }
        if (page_tactical_view(board, key)) return 1;
        if (key == '+' || key == '=' || key == '*' || key == 0x143 || key == 0x144) {
            if (keyboard_focus == W1_FOCUS_INFO)
                show_tile_info(board, board->focus_x, board->focus_y);
            else if (keyboard_focus == W1_FOCUS_PICK) {
                int16_t x = (int16_t)board->focus_x, y = (int16_t)board->focus_y;
                if (board->mouse_present)
                    w1_player_pointer_tile(&orders, board->pointer_x, board->pointer_y,
                                           board->shift_down, &x, &y);
                w1_pick_player_army(&orders, &board->pick, (int16_t)x, (int16_t)y, key,
                                    key == '*' || key == 0x144);
                after_order(board);
            }
            return 1;
        }
        if (key == 'q' || key == 'Q') {
            disband = w1_request_disband(&orders);
            board_feedback = disband == W1_DISBAND_IDLE ? "Select troops to disband." : NULL;
            draw_board(board);
            return 1;
        }
        if (key == 'c' || key == 'C') { w1_center_on_capital(board); return 1; }
        if (key == ' ') {
            if (w1_center_selected_army(&game.view, orders.selection.leader)) after_order(board);
            return 1;
        }
        if (key == '-' || key == '_') { w1_board_deselect(board); return 1; }
    }
    if (allow_orders && font_sheet.height && turns.phase == W1_TURN_HUMAN && active_edition == W1_RETAIL_210 &&
        (key == 'k' || key == 'K')) {
        showing_heroes = w1_open_hero_report(&orders, &hero_report);
        if (showing_heroes) board_feedback = NULL;
        draw_board(board);
        return 1;
    }
    if (allow_orders && turns.phase == W1_TURN_HUMAN && active_edition == W1_RETAIL_210 &&
        (key == 'm' || key == 'M')) {
        showing_stack = w1_open_stack_report(&orders,&stack_report);
        board_feedback = showing_stack ? NULL : "Select an army to view its stack.";
        draw_board(board);
        return 1;
    }
    if (allow_orders && turns.phase == W1_TURN_HUMAN &&
        (key == 'n' || key == 'N' || key == 10 || key == 11)) {
        if (key == 10) w1_quit_group(&orders, &cycle);
        else if (key == 11) {
            if (!w1_defend_group(&orders, &cycle)) return 1;
        }
        else w1_next_group(&orders, &cycle);
        board_feedback = orders.selection.leader ? NULL : "No active army in the cycle.";
        after_order(board);
        return 1;
    }
    if (turns.phase == W1_TURN_HUMAN && font_sheet.height && (key == 'z' || key == 'Z')) {
        w1_search_selected_tile();
        draw_board(board);
        return 1;
    }
    if (turns.phase == W1_TURN_HUMAN && have_city_rules && font_sheet.height &&
        (key == 'b' || key == 'B' || key == 'r' || key == 'R'))
        return construction_key(board, key);
    if (turns.phase == W1_TURN_HUMAN && turns.production && font_sheet.height &&
        active_edition == W1_RETAIL_210 && (key == 'l' || key == 'L')) {
        if (w1_open_vector_review(&vector_review, &game.production, game.view.x, game.view.y)) draw_board(board);
        return 1;
    }
    if (turns.phase == W1_TURN_HUMAN && turns.production && font_sheet.height && (key == 'u' || key == 'U')) {
        w1_deselect_player_army(&orders);
        city_orders.mode = W1_PICK_CITY;
        highlighted_city = w1_owned_city_on_tile(&game.production, board->focus_x, board->focus_y);
        if (highlighted_city < 0) next_owned_city(1);
        board_feedback = NULL;
        draw_board(board);
        return 1;
    }
    if (turns.phase == W1_TURN_PRODUCTION) {
        enum W1ProductionChoice choice;
        if (production_dialog.notice && key == 13) choice = W1_ACKNOWLEDGE_NOTICE;
        else if (!production_dialog.notice && yes) choice = W1_REPEAT_UNIT;
        else if (!production_dialog.notice && no) choice = W1_STOP_PRODUCTION;
        else if (!production_dialog.notice && (key == 'a' || key == 'A')) choice = W1_REPEAT_REMAINING;
        else return 0;
        if (choice != W1_ACKNOWLEDGE_NOTICE && board->present) {
            if (focus_drawn) focus_backing(&board->frame, focus_marker, 1);
            put_picture(&minimap, &board->frame, 408, 5);
            draw_focus_sprite(&board->frame, focus_marker);
            board->present(board, board->display);
        }
        w1_turn_production_input(&turns, choice);
    } else if (turns.phase == W1_TURN_SURRENDER && (yes || no)) {
        w1_answer_surrender(&turns, yes);
    } else if (turns.phase == W1_TURN_HERO && turns.offer.decision == W1_HERO_HIRE && (yes || no)) {
        w1_turn_hero_input(&turns, yes ? W1_ACCEPT_HIRE : W1_DECLINE_HIRE, NULL);
    } else if (turns.phase == W1_TURN_HERO && turns.offer.decision == W1_HERO_NAME) {
        unsigned width = active_edition == W1_DEMO_102 ? 15 : 19;
        if (!editing_hero) {
            memset(&hero_editor, 0, sizeof hero_editor);
            strncpy(hero_editor.text, turns.offer.name, width);
            editing_hero = 1;
        }
        unsigned exit_key = w1_edit_board_text(&hero_editor, width, key);
        if (hero_editor.alert) orders.blocked_move_alert = 1;
        if (exit_key == 13) {
            w1_turn_hero_input(&turns, W1_CONFIRM_HERO_NAME, hero_editor.text);
            editing_hero = 0;
        } else {
            if (exit_key) editing_hero = 0;
            draw_turn_panel(board);
            return 1;
        }
    } else return 0;
    draw_board(board);
    return 1;
}
