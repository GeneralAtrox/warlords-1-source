/* The turn panel drawn beside the map. */
#include "board_internal.h"
#include "board_panel.h"

static void open_dialog(W1PanelModel *model, enum W1PanelDialog dialog, int x, int y, int width, int height)
{
    model->dialog = dialog;
    model->client.x = (int16_t)x;
    model->client.y = (int16_t)y;
    model->client.width = (int16_t)width;
    model->client.height = (int16_t)height;
}

/* The status and message lines, and the command of each button, for the current turn phase. */
static void describe_turn(W1PanelModel *model)
{
    const char **actions = model->actions;
    int side = game.production.player;
    snprintf(model->status, sizeof model->status, "Turn %d  Side %d  Gold %d", game.turn, side,
             game.player_records[side].gold);
    switch (turns.phase) {
    case W1_TURN_HUMAN:
        actions[0] = "End turn (Alt+E)";
        if (turns.production) actions[1] = "City orders (U)";
        actions[2] = have_city_rules ? "Hero items (I)  Build (B)  Raze (R)" : "Hero items (I)";
        if (board_feedback) snprintf(model->message, sizeof model->message, "%s", board_feedback);
        else if (war_result_message()) snprintf(model->message, sizeof model->message, "%s", war_result_message());
        if (disband != W1_DISBAND_IDLE) {
            if (disband == W1_DISBAND_CONFIRM) {
                strcpy(model->message,orders.selection.group_active ? "Disband these armies?" : "Disband this army?");
                actions[0] = "Disband (Y)";
                actions[1] = "Keep (N)";
            } else {
                strcpy(model->message,"You cannot disband heroes!");
                actions[0] = "OK (Enter)";
                actions[1] = "";
            }
            actions[2] = "";
        } else if (vector_review.active) {
            open_dialog(model, W1_DIALOG_VECTOR_REVIEW, 22, 12, 332, 146);
            strcpy(model->message, vector_review.target >= 0 ? "Choose a city on the map or use the arrows and star." :
                   "F5-F8 choose a unit. Select Prod or Loc to place the order.");
            actions[0] = actions[1] = actions[2] = "";
        } else if (faction_options.active) {
            open_dialog(model, W1_DIALOG_FACTIONS, 22, 12, 332, 146);
            strcpy(model->message,"Choose a faction setting. Select OK to return to the board.");
            actions[0] = actions[1] = actions[2] = "";
        } else if (showing_heroes) {
            model->dialog = W1_DIALOG_HEROES;
            strcpy(model->message, "Choose a hero on the map, or use Next and Prev.");
            actions[0] = "OK (Enter)";
            actions[1] = "Next (N)";
            actions[2] = "Prev (P)   Items (U/D)";
        } else if (showing_stack) {
            model->dialog = W1_DIALOG_STACK;
            strcpy(model->message,"Click a unit or press its number to include or exclude it.");
            actions[0] = "OK (Enter)";
            actions[1] = actions[2] = "";
        } else if (advice.mode != W1_ADVICE_CLOSED) {
            w1_show_advice_choices(&game.inventory, &advice, model->message, &actions[0], &actions[1], &actions[2]);
        } else if (ruin_choice_active()) {
            actions[0] = ruin.outcome == W1_RUIN_ALTAR ? "Pray (Y)" : "Sit (Y)";
            actions[1] = "Leave (N)";
            actions[2] = "";
        } else if (showing_library) {
            snprintf(model->status, sizeof model->status, "%s", library_text.intro[0]);
            snprintf(model->message, sizeof model->message, "%s", library_text.intro[1]);
            actions[0] = "Close (Enter)";
            actions[1] = actions[2] = "";
            model->dialog = W1_DIALOG_LIBRARY;
        } else if (showing_search_items) {
            model->dialog = W1_DIALOG_SEARCH_ITEMS;
            actions[0] = "Close (Enter)";
            actions[1] = actions[2] = "";
        } else if (construction.action != W1_NO_CONSTRUCTION) {
            switch (construction.action) {
            case W1_IMPROVE_CITY:
                snprintf(model->message, sizeof model->message, "Improve %.20s from defence %d to %d for %d gold?",
                         game.production.cities[construction.city].name, game.production.cities[construction.city].defense,
                         game.production.cities[construction.city].defense + 1, construction.price);
                break;
            case W1_BUILD_TOWER: strcpy(model->message, "Build a tower here for 100 gold?"); break;
            case W1_RAZE_CITY: strcpy(model->message, "Raze this city?"); break;
            case W1_RAZE_TOWER: strcpy(model->message, "Raze this tower?"); break;
            default: break;
            }
            actions[0] = "Confirm (Y)";
            actions[1] = "Cancel (N)";
            actions[2] = "";
        } else if (item_menu != W1_ITEMS_CLOSED) {
            model->dialog = W1_DIALOG_HERO_ITEMS;
            strcpy(model->message, "Click an item, or use [ and ] then Enter.");
            actions[0] = "Pick up (G)";
            actions[1] = "Drop (D)";
            actions[2] = "Inventory (I)   Exit (X)";
        } else if (city_review_controls_active() || city_orders.mode == W1_CITY_UNIT_INFO) {
            if (city_orders.mode == W1_PICK_VECTOR) {
                strcpy(model->status, "Choose a friendly city to receive the unit.");
                if (!board_feedback && highlighted_city >= 0)
                    snprintf(model->message, sizeof model->message, "%.20s    Click a city or press F9.",
                             game.production.cities[highlighted_city].name);
            } else {
                model->dialog = W1_DIALOG_CITY;
                if (!board_feedback) strcpy(model->message, "Choose a unit by number or click its name.");
            }
            actions[0] = "Build (B)";
            actions[1] = "Send to city (V)";
            actions[2] = "Stop (S)       Exit (X)";
        } else if (city_orders.mode == W1_PICK_CITY) {
            strcpy(model->status, "Choose a city for production.");
            if (!board_feedback && highlighted_city >= 0)
                snprintf(model->message, sizeof model->message, "%.20s    Click a city or press Enter.",
                         game.production.cities[highlighted_city].name);
            actions[0] = "Previous ([)";
            actions[1] = "Next (])";
            actions[2] = "Select (Enter)   Exit (X)";
        }
        break;
    case W1_TURN_HERO:
        if (turns.offer.decision == W1_HERO_HIRE) {
            sprintf(model->message, "Hire a hero in %.20s for %d gold?",
                    game.production.cities[turns.offer.city].name, turns.offer.price);
            actions[0] = "Hire (Y)";
            actions[1] = "Decline (N)";
        } else {
            sprintf(model->message, "Name the hero in %.20s: %s", game.production.cities[turns.offer.city].name,
                    editing_hero ? hero_editor.text : turns.offer.name);
            actions[0] = "Confirm (Enter)";
        }
        break;
    case W1_TURN_SURRENDER:
        strcpy(model->message, "Your opponents offer to surrender. Accept their surrender?");
        actions[0] = "Accept (Y)";
        actions[1] = "Decline (N)";
        break;
    case W1_TURN_PRODUCTION:
        snprintf(model->message, sizeof model->message, "%.78s", production_dialog.message);
        if (production_dialog.notice) {
            actions[0] = "Continue (Enter)";
        } else {
            actions[0] = "Repeat (Y)";
            actions[1] = "Stop (N)";
            actions[2] = "Repeat all (A)";
        }
        break;
    case W1_TURN_COMPUTER:
    case W1_TURN_COMPUTER_STRATEGY:
    case W1_TURN_COMPUTER_HERO_ORDERS:
        strcpy(model->message, "This computer turn is still under reconstruction.");
        break;
    case W1_TURN_COMPUTER_ARMIES:
        strcpy(model->message, "The computer has prepared its orders. Army movement is pending.");
        break;
    case W1_TURN_COMPUTER_CITIES:
        strcpy(model->message, "The computer has moved its armies. City planning is under reconstruction.");
        break;
    case W1_TURN_COMPUTER_CITY_ORDERS:
        strcpy(model->message, "The computer has planned its expansion. Garrison orders are pending.");
        break;
    case W1_TURN_COMPUTER_OFFENSIVES:
        strcpy(model->message, "The computer has assigned its garrisons. Further attack orders are pending.");
        break;
    case W1_TURN_COMPUTER_SPECIAL_ORDERS:
        strcpy(model->message, "The computer is preparing special orders for heroes and armies.");
        break;
    case W1_TURN_COMPUTER_SECOND_MARCH:
        strcpy(model->message, "The computer has more army orders to resolve.");
        break;
    case W1_TURN_FINISHED:
        strcpy(model->message, "The game has ended.");
        break;
    }
    if (watching_computers()) {
        int confirming = turns.phase == W1_TURN_OBSERVER_CONFIRM;
        strcpy(model->message, confirming ? "Stop computer play and inspect Illuria?" :
                                                 "The last human side has fallen. The computers continue the war.");
        actions[0] = confirming ? "Inspect (Esc)" : "Continue (Enter)";
        actions[1] = confirming ? "Continue (Enter)" : "Stop (Esc)";
        actions[2] = "";
    }
    if (turns.phase == W1_TURN_FINISHED && war_result_message())
        snprintf(model->message, sizeof model->message, "%s", war_result_message());
    if (board_feedback == tile_detail && !w1_board_menu_active())
        snprintf(model->status, sizeof model->status, "%s", tile_heading);
    if (city_review_controls_active()) model->focus = (int)city_review_focus;
}

static void add_link(W1PanelModel *model, int shown, int fits, int column, int y, int cells, const char *label)
{
    if (!shown || model->link_count == W1_PANEL_LINKS) return;
    W1PanelLink *link = &model->links[model->link_count++];
    link->label = label;
    link->column = (uint8_t)column;
    link->y = (uint8_t)y;
    link->cells = (uint8_t)cells;
    link->fits = (uint8_t)(fits != 0);
}

static void list_links(W1PanelModel *model)
{
    size_t length = strlen(model->message);
    int scores = can_show_scores(), human = turns.phase == W1_TURN_HUMAN;
    int open = human && !w1_board_menu_active();
    add_link(model, human && scores, strlen(model->status) < 27, 28, 169, 8, "Find (F)");
    add_link(model, open && active_edition == W1_RETAIL_210, 1, 36, 169, 10, "Stack (M)");
    add_link(model, scores, 1, 51, 169, 14, "Winning (W)");
    add_link(model, open, 1, 66, 169, 12, "Search (Z)");
    add_link(model, human && scores, !length, 1, 179, 11, "Hatreds (H)");
    add_link(model, open, length < 15, 16, 179, 14, "Production (P)");
    add_link(model, open, length < 30, 31, 179, 10, "Armies (A)");
    add_link(model, open, length < 42, 43, 179, 10, "Cities (S)");
    add_link(model, open, length < 54, 55, 179, 8, "Gold (G)");
    add_link(model, open && orders.selection.leader, length < 64, 66, 179, 12, "Disband (Q)");
}

void w1_build_panel_model(W1PanelModel *model)
{
    memset(model, 0, sizeof *model);
    model->actions[0] = model->actions[1] = model->actions[2] = "";
    model->focus = -1;
    if (!font_sheet.height) return;
    if (showing_about) {
        model->kind = W1_PANEL_ABOUT;
        open_dialog(model, W1_DIALOG_NONE, 28, 15, 320, 140);
        model->actions[0] = "Close (Enter)";
        return;
    }
    if (quit_choice != W1_QUIT_CLOSED) {
        model->kind = W1_PANEL_QUIT;
        open_dialog(model, W1_DIALOG_NONE, 56, 49, 264, 72);
        strcpy(model->message, "Choose Exit or Cancel.");
        return;
    }
    if (war_notices.index<war_notices.count || (turns.phase==W1_TURN_OBSERVER_CONFIRM && have_notice_text)) {
        int page = war_notices.index<war_notices.count;
        model->kind = W1_PANEL_NOTICE;
        snprintf(model->message, sizeof model->message, "%s",
                 page ? war_notices.messages[war_notices.index] : notice_text.line[15]);
        model->actions[0] = "Continue (Enter)";
        if (!page) model->actions[1] = "Stop (Esc)";
        return;
    }
    if (turns.phase == W1_TURN_VECTOR_ARRIVAL) {
        model->kind = W1_PANEL_VECTOR_ARRIVAL;
        return;
    }
    model->kind = showing_scores ? W1_PANEL_REPORT : W1_PANEL_TEXT;
    describe_turn(model);
    list_links(model);
}

/* The caller clears the panel first: 8,167 624x32 in colour 3. */
void w1_draw_panel_model(W1Picture *frame, const W1PanelModel *model)
{
    if (model->kind == W1_PANEL_NOTICE) {
        w1_draw_war_notice(frame,&fantasy_font,&report_text,model->message,1);
        if (!fantasy_font.height)
            w1_draw_board_text(frame,&font_sheet,0,1,178,model->message,78);
        return;
    }
    w1_draw_board_text(frame, &font_sheet, 0, 1, 169, model->status, 78);
    w1_draw_board_text(frame, &font_sheet, 0, 1, 179, model->message, 78);
    for (int i = 0; i < model->link_count; ++i) {
        const W1PanelLink *link = &model->links[i];
        if (link->fits)
            w1_draw_board_text(frame, &font_sheet, 0, link->column, link->y, link->label, link->cells);
    }
    w1_draw_board_text(frame, &font_sheet, 0, 1, 189, model->actions[0], 19);
    w1_draw_board_text(frame, &font_sheet, 0, 20, 189, model->actions[1], 20);
    w1_draw_board_text(frame, &font_sheet, 0, 40, 189, model->actions[2], 39);
    if (model->focus >= 0) {
        static const uint8_t column[] = {1, 20, 40, 55};
        static const uint8_t length[] = {9, 16, 8, 8};
        invert_menu_rectangle(frame, 8*column[model->focus], 188, 8*length[model->focus], 9, 15);
    }
}

static void draw_vector_arrival(W1GameBoard *board)
{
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
}

static void draw_panel_dialog(W1GameBoard *board, enum W1PanelDialog dialog)
{
    switch (dialog) {
    case W1_DIALOG_VECTOR_REVIEW: draw_vector_review(board); break;
    case W1_DIALOG_FACTIONS:
        w1_draw_faction_options(&faction_options, &game, &board->frame, &font_sheet, advice_names.factions);
        break;
    case W1_DIALOG_HEROES: draw_hero_report(board); break;
    case W1_DIALOG_STACK: draw_stack_report(board); break;
    case W1_DIALOG_LIBRARY:
        clear_order_list(board);
        w1_draw_board_text(&board->frame, &font_sheet, 0, 2, 25, library_clue, 42);
        if (strlen(library_clue) > 42)
            w1_draw_board_text(&board->frame, &font_sheet, 0, 2, 34, library_clue + 42, 42);
        break;
    case W1_DIALOG_SEARCH_ITEMS:
        clear_order_list(board);
        w1_draw_board_text(&board->frame, &font_sheet, 0, 2, 12, "Items found here", 42);
        for (int i = 0; i < game.inventory.list.count; ++i)
            w1_draw_board_text(&board->frame, &font_sheet, 0, 2, 25 + 9*i, game.inventory.list.names[i], 20);
        break;
    case W1_DIALOG_HERO_ITEMS: draw_hero_items(board); break;
    case W1_DIALOG_CITY: draw_city_orders(board); break;
    default: break;
    }
}

void draw_turn_panel(W1GameBoard *board)
{
    W1PanelModel model;
    w1_build_panel_model(&model);
    switch (model.kind) {
    case W1_PANEL_HIDDEN: return;
    case W1_PANEL_ABOUT: draw_about_dialog(board); return;
    case W1_PANEL_QUIT: draw_quit_dialog(board); return;
    case W1_PANEL_NOTICE: w1_draw_panel_model(&board->frame, &model); return;
    default: break;
    }
    if (show_computer_turn_banner(board)) return;
    if (model.kind == W1_PANEL_VECTOR_ARRIVAL) {
        draw_vector_arrival(board);
        return;
    }
    /* The text rows cover 169-176, 179-186 and 189-196 only. Clear the whole panel, as the
     * captions at y 172 and 178 do, or their glyph and button rows stay visible between the lines. */
    w1_fill_rectangle(&board->frame, 8, 167, 624, 32, 3);
    draw_panel_dialog(board, model.dialog);
    if (model.kind == W1_PANEL_REPORT) {
        draw_report_chart(board);
        return;
    }
    w1_draw_panel_model(&board->frame, &model);
}
