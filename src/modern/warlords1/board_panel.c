/* The turn panel drawn beside the map. */
#include "board_internal.h"

void draw_turn_panel(W1GameBoard *board)
{
    char status[79], message[79] = "";
    const char *action = "", *second = "", *third = "";
    int side = game.production.player;
    if (!font_sheet.height) return;
    if (showing_about) {
        draw_about_dialog(board);
        return;
    }
    if (quit_choice != W1_QUIT_CLOSED) {
        draw_quit_dialog(board);
        return;
    }
    if (war_notices.index<war_notices.count || (turns.phase==W1_TURN_OBSERVER_CONFIRM && have_notice_text)) {
        const char *notice=war_notices.index<war_notices.count ? war_notices.messages[war_notices.index] : notice_text.line[15];
        w1_draw_war_notice(&board->frame,&fantasy_font,&report_text,notice,1);
        if (!fantasy_font.height)
            w1_draw_board_text(&board->frame,&font_sheet,0,1,178,notice,78);
        return;
    }
    if (show_computer_turn_banner(board)) return;
    if (turns.phase == W1_TURN_VECTOR_ARRIVAL) {
        const W1Army *unit = &armies[turns.deliveries.pending_army];
        const W1ProductionCity *cities = game.production.cities;
        char name[80] = "", caption[81];
        if ((unsigned)unit->type < 16) {
            const char *home = (unsigned)unit->home_city < W1_CITY_COUNT ? cities[unit->home_city].name : "";
            w1_format_army_name(unit->serial, home, unit->type, production_dialog.report.units, name, sizeof name);
        }
        snprintf(caption, sizeof caption, "%.50s reaches %.20s", name, cities[turns.deliveries.city].name);
        w1_draw_notice_caption(&board->frame, &fantasy_font, &report_text, caption, 172, 1);
        if (!fantasy_font.height) {
            unsigned width = (unsigned)strlen(caption) * 8;
            w1_draw_label_field(&board->frame, &font_sheet, 0, (640-width)/2, 172, caption, width + 1, 3);
        }
        w1_draw_vector_arrival_button(&board->frame, &army_sheet, 1, 0);
        w1_draw_vector_arrival_button(&board->frame, &army_sheet, 0, 0);
        return;
    }
    /* The text rows below cover 169-176, 179-186 and 189-196 only. Clear the whole panel, as the
     * captions at y 172 and 178 do, or their glyph and button rows stay visible between the lines. */
    w1_fill_rectangle(&board->frame, 8, 167, 624, 32, 3);
    sprintf(status, "Turn %d  Side %d  Gold %d", game.turn, side, game.player_records[side].gold);
    switch (turns.phase) {
    case W1_TURN_HUMAN:
        action = "End turn (Alt+E)";
        if (turns.production) second = "City orders (U)";
        third = have_city_rules ? "Hero items (I)  Build (B)  Raze (R)" : "Hero items (I)";
        if (board_feedback) snprintf(message, sizeof message, "%s", board_feedback);
        else if (war_result_message()) snprintf(message, sizeof message, "%s", war_result_message());
        if (disband != W1_DISBAND_IDLE) {
            if (disband == W1_DISBAND_CONFIRM) {
                strcpy(message,orders.selection.group_active ? "Disband these armies?" : "Disband this army?");
                action = "Disband (Y)";
                second = "Keep (N)";
            } else {
                strcpy(message,"You cannot disband heroes!");
                action = "OK (Enter)";
                second = "";
            }
            third = "";
        } else if (vector_review.active) {
            draw_vector_review(board);
            strcpy(message, vector_review.target >= 0 ? "Choose a city on the map or use the arrows and star." :
                   "F5-F8 choose a unit. Select Prod or Loc to place the order.");
            action = second = third = "";
        } else if (faction_options.active) {
            w1_draw_faction_options(&faction_options, &game, &board->frame, &font_sheet, advice_names.factions);
            strcpy(message,"Choose a faction setting. Select OK to return to the board.");
            action = second = third = "";
        } else if (showing_heroes) {
            draw_hero_report(board);
            strcpy(message, "Choose a hero on the map, or use Next and Prev.");
            action = "OK (Enter)";
            second = "Next (N)";
            third = "Prev (P)   Items (U/D)";
        } else if (showing_stack) {
            draw_stack_report(board);
            strcpy(message,"Click a unit or press its number to include or exclude it.");
            action = "OK (Enter)";
            second = third = "";
        } else if (advice.mode != W1_ADVICE_CLOSED) {
            w1_show_advice_choices(&game.inventory, &advice, message, &action, &second, &third);
        } else if (ruin_choice_active()) {
            action = ruin.outcome == W1_RUIN_ALTAR ? "Pray (Y)" : "Sit (Y)";
            second = "Leave (N)";
            third = "";
        } else if (showing_library) {
            snprintf(status, sizeof status, "%s", library_text.intro[0]);
            snprintf(message, sizeof message, "%s", library_text.intro[1]);
            action = "Close (Enter)";
            second = third = "";
            clear_order_list(board);
            w1_draw_board_text(&board->frame, &font_sheet, 0, 2, 25, library_clue, 42);
            if (strlen(library_clue) > 42)
                w1_draw_board_text(&board->frame, &font_sheet, 0, 2, 34, library_clue + 42, 42);
        } else if (showing_search_items) {
            clear_order_list(board);
            w1_draw_board_text(&board->frame, &font_sheet, 0, 2, 12, "Items found here", 42);
            for (int i = 0; i < game.inventory.list.count; ++i)
                w1_draw_board_text(&board->frame, &font_sheet, 0, 2, 25 + 9*i, game.inventory.list.names[i], 20);
            action = "Close (Enter)";
            second = third = "";
        } else if (construction.action != W1_NO_CONSTRUCTION) {
            switch (construction.action) {
            case W1_IMPROVE_CITY:
                snprintf(message, sizeof message, "Improve %.20s from defence %d to %d for %d gold?",
                         game.production.cities[construction.city].name, game.production.cities[construction.city].defense,
                         game.production.cities[construction.city].defense + 1, construction.price);
                break;
            case W1_BUILD_TOWER: strcpy(message, "Build a tower here for 100 gold?"); break;
            case W1_RAZE_CITY: strcpy(message, "Raze this city?"); break;
            case W1_RAZE_TOWER: strcpy(message, "Raze this tower?"); break;
            default: break;
            }
            action = "Confirm (Y)";
            second = "Cancel (N)";
            third = "";
        } else if (item_menu != W1_ITEMS_CLOSED) {
            draw_hero_items(board);
            strcpy(message, "Click an item, or use [ and ] then Enter.");
            action = "Pick up (G)";
            second = "Drop (D)";
            third = "Inventory (I)   Exit (X)";
        } else if (city_review_controls_active() || city_orders.mode == W1_CITY_UNIT_INFO) {
            if (city_orders.mode == W1_PICK_VECTOR) {
                strcpy(status, "Choose a friendly city to receive the unit.");
                if (!board_feedback && highlighted_city >= 0)
                    snprintf(message, sizeof message, "%.20s    Click a city or press F9.",
                             game.production.cities[highlighted_city].name);
            } else {
                draw_city_orders(board);
                if (!board_feedback) strcpy(message, "Choose a unit by number or click its name.");
            }
            action = "Build (B)";
            second = "Send to city (V)";
            third = "Stop (S)       Exit (X)";
        } else if (city_orders.mode == W1_PICK_CITY) {
            strcpy(status, "Choose a city for production.");
            if (!board_feedback && highlighted_city >= 0)
                snprintf(message, sizeof message, "%.20s    Click a city or press Enter.",
                         game.production.cities[highlighted_city].name);
            action = "Previous ([)";
            second = "Next (])";
            third = "Select (Enter)   Exit (X)";
        }
        break;
    case W1_TURN_HERO:
        if (turns.offer.decision == W1_HERO_HIRE) {
            sprintf(message, "Hire a hero in %.20s for %d gold?",
                    game.production.cities[turns.offer.city].name, turns.offer.price);
            action = "Hire (Y)";
            second = "Decline (N)";
        } else {
            sprintf(message, "Name the hero in %.20s: %s", game.production.cities[turns.offer.city].name,
                    editing_hero ? hero_editor.text : turns.offer.name);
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
        strcpy(message, "The computer has prepared its orders. Army movement is pending.");
        break;
    case W1_TURN_COMPUTER_CITIES:
        strcpy(message, "The computer has moved its armies. City planning is under reconstruction.");
        break;
    case W1_TURN_COMPUTER_CITY_ORDERS:
        strcpy(message, "The computer has planned its expansion. Garrison orders are pending.");
        break;
    case W1_TURN_COMPUTER_OFFENSIVES:
        strcpy(message, "The computer has assigned its garrisons. Further attack orders are pending.");
        break;
    case W1_TURN_COMPUTER_SPECIAL_ORDERS:
        strcpy(message, "The computer is preparing special orders for heroes and armies.");
        break;
    case W1_TURN_COMPUTER_SECOND_MARCH:
        strcpy(message, "The computer has more army orders to resolve.");
        break;
    case W1_TURN_FINISHED:
        strcpy(message, "The game has ended.");
        break;
    }
    if (watching_computers()) {
        int confirming = turns.phase == W1_TURN_OBSERVER_CONFIRM;
        strcpy(message, confirming ? "Stop computer play and inspect Illuria?" :
                                                 "The last human side has fallen. The computers continue the war.");
        action = confirming ? "Inspect (Esc)" : "Continue (Enter)";
        second = confirming ? "Continue (Enter)" : "Stop (Esc)";
        third = "";
    }
    if (turns.phase == W1_TURN_FINISHED && war_result_message())
        snprintf(message, sizeof message, "%s", war_result_message());
    if (showing_scores) {
        draw_report_chart(board);
        return;
    }
    if (board_feedback == tile_detail && !w1_board_menu_active())
        snprintf(status, sizeof status, "%s", tile_heading);
    w1_draw_board_text(&board->frame, &font_sheet, 0, 1, 169, status, 78);
    if (turns.phase == W1_TURN_HUMAN && can_show_scores() && strlen(status) < 27)
        w1_draw_board_text(&board->frame, &font_sheet, 0, 28, 169, "Find (F)", 8);
    if (turns.phase == W1_TURN_HUMAN && active_edition == W1_RETAIL_210 && !w1_board_menu_active())
        w1_draw_board_text(&board->frame,&font_sheet,0,36,169,"Stack (M)",10);
    if (!showing_scores && can_show_scores())
        w1_draw_board_text(&board->frame, &font_sheet, 0, 51, 169, "Winning (W)", 14);
    if (turns.phase == W1_TURN_HUMAN && !w1_board_menu_active())
        w1_draw_board_text(&board->frame, &font_sheet, 0, 66, 169, "Search (Z)", 12);
    w1_draw_board_text(&board->frame, &font_sheet, 0, 1, 179, message, 78);
    if (turns.phase == W1_TURN_HUMAN && can_show_scores() && !*message)
        w1_draw_board_text(&board->frame, &font_sheet, 0, 1, 179, "Hatreds (H)", 11);
    if (turns.phase == W1_TURN_HUMAN && !w1_board_menu_active() && strlen(message) < 15)
        w1_draw_board_text(&board->frame, &font_sheet, 0, 16, 179, "Production (P)", 14);
    if (turns.phase == W1_TURN_HUMAN && !w1_board_menu_active() && strlen(message) < 30)
        w1_draw_board_text(&board->frame, &font_sheet, 0, 31, 179, "Armies (A)", 10);
    if (turns.phase == W1_TURN_HUMAN && !w1_board_menu_active() && strlen(message) < 42)
        w1_draw_board_text(&board->frame, &font_sheet, 0, 43, 179, "Cities (S)", 10);
    if (turns.phase == W1_TURN_HUMAN && !w1_board_menu_active() && strlen(message) < 54)
        w1_draw_board_text(&board->frame, &font_sheet, 0, 55, 179, "Gold (G)", 8);
    if (turns.phase == W1_TURN_HUMAN && !w1_board_menu_active() && orders.selection.leader && strlen(message) < 64)
        w1_draw_board_text(&board->frame,&font_sheet,0,66,179,"Disband (Q)",12);
    w1_draw_board_text(&board->frame, &font_sheet, 0, 1, 189, action, 19);
    w1_draw_board_text(&board->frame, &font_sheet, 0, 20, 189, second, 20);
    w1_draw_board_text(&board->frame, &font_sheet, 0, 40, 189, third, 39);
    if (city_review_controls_active()) {
        static const uint8_t column[] = {1, 20, 40, 55};
        static const uint8_t length[] = {9, 16, 8, 8};
        invert_menu_rectangle(&board->frame, 8*column[city_review_focus], 188,
                              8*length[city_review_focus], 9, 15);
    }
}
