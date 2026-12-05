/* Running the computer sides and ending the turn. */
#include "board_internal.h"

static W1CityPlanning city_plan;

void run_computer_sides(int watching)
{
    const W1DemoOrderMemory board_memory = {NULL, NULL, W1_ARMY_SLOTS};
    while (turns.phase == W1_TURN_COMPUTER) {
        int previous_side = game.production.player;
        if (turns.ending.observe_computers) march_state.observe_all = 1;
        if (have_computer_rules && have_march_rules)
            w1_march_computer_armies(&turns, &computer_context, &computer_rules, &player_rules,
                                     &march_state, &march_rules, &board_memory);
        else if (have_computer_rules)
            w1_start_computer_orders(&turns, &computer_context, &computer_rules, &player_rules, &board_memory);
        else
            w1_begin_computer_strategy(&turns, NULL);
        if (turns.phase == W1_TURN_COMPUTER_CITIES && have_city_rules)
            w1_plan_computer_expansion(&turns, &computer_context, &computer_rules, &player_rules,
                                       &city_rules, &city_plan);
        if (turns.phase == W1_TURN_COMPUTER_CITY_ORDERS && have_offensive_rules)
            w1_review_city_orders(&turns, &computer_context, &computer_rules, &city_rules,
                                  &offensive_rules, &city_plan);
        if (turns.phase == W1_TURN_COMPUTER_OFFENSIVES)
            w1_issue_computer_production(&turns, &computer_context, &city_rules, &city_plan, &city_supply);
        if (turns.phase == W1_TURN_COMPUTER_SPECIAL_ORDERS)
            w1_complete_computer_marches(&turns, &computer_context, &computer_rules, &player_rules,
                                          &march_state, &march_rules, &city_supply, &board_memory);
        if (watching || watching_computers() || game.production.player == previous_side) break;
    }
}

void redraw_handoff(W1GameBoard *board)
{
    collect_war_notices(board);
    int side = game.production.player;
    if ((unsigned)side < 8 && game.diplomacy.human[side] == 1 &&
        (side != cycle_side || game.turn != cycle_turn)) {
        w1_set_cycle_origin(&cycle, (int16_t)side);
        cycle_side = side;
        cycle_turn = game.turn;
        begin_human_side_notice(board, side);
    }
    if (turns.phase != W1_TURN_SURRENDER) {
        open_board_orders(board);
        cursor_phase = 0;
    }
    open_capital_review();
    sync_keyboard_focus(board);
    draw_board(board);
}

int w1_board_observe_turn(W1GameBoard *board)
{
    if (front_end.stage)
        return front_end_action(board, w1_front_end_tick(&front_end, &board->frame, &font_sheet));
    if (war_notices.index<war_notices.count) {
        if (war_notices.timed_pages & (1u<<war_notices.index)) {
            /* The two frontends call this once per four BIOS clock ticks. */
            notice_ticks+=4;
            if (notice_ticks>=100) return w1_board_answer(board,13);
        }
        return 0;
    }
    if (showing_scores || turns.phase != W1_TURN_COMPUTER || !watching_computers()) return 0;
    if (turns.ending.stop_computers && have_notice_text) {
        if (!report_background) report_background = malloc(4*32*80);
        if (report_background) copy_war_panel(board, 0);
    }
    run_computer_sides(1);
    redraw_handoff(board);
    return 1;
}

int w1_board_end_turn(W1GameBoard *board)
{
    if (front_end.stage) return 0;
    if (!font_sheet.height || turns.phase != W1_TURN_HUMAN || w1_board_menu_active()) return 0;
    board_feedback = NULL;
    editing_hero = 0;
    w1_end_human_turn(&turns);
    collect_war_notices(board);
    if (!watching_computers() && war_notices.index>=war_notices.count) run_computer_sides(0);
    redraw_handoff(board);
    return 1;
}

int w1_search_selected_tile(void)
{
    W1PlayerSearch search;
    W1SearchResult result = w1_search_player_tile(&orders, &search);
    switch (result) {
    case W1_SEARCH_NO_ARMY: board_feedback = "Select an army to search."; break;
    case W1_SEARCH_EXHAUSTED: board_feedback = "This army has no movement left."; break;
    case W1_SEARCH_GROUND:
        showing_search_items = game.inventory.list.count > 0;
        board_feedback = showing_search_items ? NULL : "Nothing was found here.";
        break;
    case W1_SEARCH_TEMPLE:
        snprintf(search_message, sizeof search_message, "%.20s: %d %s received a blessing.",
                 game.inventory.sites[search.site].name, search.newly_blessed,
                 search.newly_blessed == 1 ? "army" : "armies");
        board_feedback = search_message;
        break;
    case W1_SEARCH_HERO_ENCOUNTER:
        if (game.inventory.sites[search.site].type == 1) {
            if (have_library_text) {
                showing_library = w1_search_library(&orders, &library_text, library_clue);
                board_feedback = showing_library ? NULL : library_text.intro[1];
            } else {
                board_feedback = "Reimport the scenario tables for the Library text.";
            }
        } else if (w1_visit_seer(&orders, &advice, search.site)) {
            board_feedback = NULL;
        } else if (!have_march_rules || !turns.heroes) {
            board_feedback = "Import the original scenario tables to search this site.";
        } else {
            board_play_sound(W1_SOUND_DRAMATIC); /* 307e:03D1, before the messages */
            w1_enter_hero_ruin(&orders,search.site,march_rules.guardian_strength,turns.heroes->templates,&ruin);
            describe_ruin();
        }
        break;
    }
    return result != W1_SEARCH_NO_ARMY && result != W1_SEARCH_EXHAUSTED;
}

void show_tile_info(W1GameBoard *board, int x, int y)
{
    W1TileInfo info;
    if (!have_tile_labels) {
        board_feedback = "Import the original scenario tables to see tile information.";
    } else if (w1_inspect_tile(&game, &player_rules, &tile_labels, library_text.regions,
                               advice_names.factions, x, y, &info)) {
        snprintf(tile_heading, sizeof tile_heading, "Info %d',%d' %s", x, y, info.name);
        if (info.kind == W1_INFO_CITY)
            snprintf(tile_detail, sizeof tile_detail, "%s    Defense %d    Income %d gp",
                     info.owner, info.defense, info.income);
        else if (info.site_status[0])
            snprintf(tile_detail, sizeof tile_detail, "%s    %s", info.region, info.site_status);
        else
            snprintf(tile_detail, sizeof tile_detail, "%s", info.region);
        board_feedback = tile_detail;
    }
    draw_board(board);
}
