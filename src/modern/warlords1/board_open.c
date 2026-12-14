/* Opening the board and finishing its set-up. */
#include "board_internal.h"

static W1HeroRules hero_rules;

int w1_open_board(W1GameBoard *board, const char *tables, const char *pictures, const char *save,
                  uint16_t session_seed)
{
    W1Edition edition;
    W1ScenarioSetup *setup = malloc(sizeof *setup);
    FILE *file = fopen(tables, "rb");
    int loaded;
    int have_reports = 0;
    have_about_text = 0;
    have_computer_rules = 0;
    have_march_rules = 0;
    have_city_rules = 0;
    have_offensive_rules = 0;
    have_city_text = 0;
    have_library_text = have_report_text = have_tile_labels = 0;
    keyboard_focus = W1_FOCUS_TOOL;
    memset(&board->pick, 0, sizeof board->pick);
    board->pick.previous_x = board->pick.previous_y = -1;
    board->pick.speed_class = 5;
    board->mouse_present = 0;
    game.production.armies = armies;
    board->finished = 0;
    sound_enabled = !w1_launch_switches.sound_off; /* 1260:00D8 */
    board->present = NULL;
    board->wait_message = NULL;
    board->display = NULL;
    war_notices.index = war_notices.count = 0;
    have_notice_text = 0;
    game.production.tiles = tiles;
    loaded = setup && w1_read_scenario_tables(file, &edition, &game, setup) &&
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
        memset(&advice_names, 0, sizeof advice_names);
        have_report_text = w1_read_scenario_extension(file,"W1WINREP",&report_text,sizeof report_text);
        if (have_report_text > 0 && !memchr(report_text.title,0,sizeof report_text.title)) have_report_text = -1;
        have_about_text = w1_read_scenario_extension(file, "W1ABOUT1", about_lines, sizeof about_lines);
        for (int i = 0; i < 11 && have_about_text > 0; ++i)
            if (!memchr(about_lines[i], 0, sizeof about_lines[i])) have_about_text = -1;
        have_battle_text = w1_read_scenario_extension(file,"W1BATTXT",battle_suffixes,sizeof battle_suffixes);
        for (int i=0;i<4 && have_battle_text>0;++i)
            if (!memchr(battle_suffixes[i],0,sizeof battle_suffixes[i])) have_battle_text=-1;
        have_notice_text = w1_read_scenario_extension(file,"W1ENDTXT",&notice_text,sizeof notice_text);
        for (int i=0;i<16 && have_notice_text>0;++i)
            if (!memchr(notice_text.line[i],0,sizeof notice_text.line[i])) have_notice_text=-1;
        int have_advice_names = w1_read_scenario_extension(file, "W1ADVICE", &advice_names, sizeof advice_names);
        have_reports = w1_read_scenario_extension(file, "W1REPORT", &production_text, sizeof production_text);
        have_computer_rules = w1_read_computer_rules(file, &computer_rules);
        have_march_rules = w1_read_march_rules(file, &march_rules);
        have_city_rules = w1_read_city_strategy_rules(file, &city_rules);
        have_offensive_rules = w1_read_offensive_rules(file, &offensive_rules);
        have_city_text = w1_read_scenario_extension(file, "W1CITYUI", &city_text, sizeof city_text);
        if (have_city_text > 0) {
            if (!memchr(city_text.gold, 0, sizeof city_text.gold)) have_city_text = -1;
            for (int i = 0; i < 3; ++i)
                if (!memchr(city_text.transfer[i], 0, sizeof city_text.transfer[i])) have_city_text = -1;
        }
        have_library_text = w1_read_library_text(file, &library_text);
        have_tile_labels = w1_read_tile_labels(file, &tile_labels);
        if (have_tile_labels == 1 && (!have_library_text || !have_advice_names)) have_tile_labels = 0;
        loaded = have_about_text >= 0 && have_battle_text >= 0 && have_tile_labels >= 0 && have_notice_text >= 0 && have_report_text >= 0 && have_advice_names >= 0 && have_library_text >= 0 && have_city_text >= 0 && have_reports >= 0 && have_city_rules >= 0 && have_offensive_rules >= 0 &&
                 have_computer_rules >= 0 && have_march_rules >= 0 &&
                 (!have_reports || w1_open_production_dialog(&production_dialog, &production_text));
    }
    if (file)
        fclose(file);
    if (!loaded) {
        free(setup);
        fprintf(stderr, "Could not read world, hero and color tables from %s. Regenerate them with prepare_scenario.py.\n", tables);
        return 0;
    }
    if (!save) return open_front_end(board, edition, pictures, setup, have_reports, session_seed);
    free(setup);
    if (strcmp(save, "--select-slot") == 0 || strcmp(save, "--load-menu") == 0) {
        save = save[2] == 's' ? choose_saved_game(edition) : open_slot_picker(board, edition, pictures, &palettes);
        if (!save) return 0;
    }
    int16_t save_result = w1_load_saved_game(save, edition, &game);
    if (save_result == W1_SAVE_WRONG_VERSION) {
        fprintf(stderr, "%s: Not a Version 2 save file.\n", save);
        return 0;
    }
    if (save_result != W1_SAVE_OK || game.production.player < 0 || game.production.player >= 8) {
        fprintf(stderr, "Could not load %s for this game edition.\n", save);
        return 0;
    }
    return finish_opening(board, edition, pictures, have_reports, session_seed, 1);
}

int finish_opening(W1GameBoard *board, W1Edition edition, const char *pictures,
                   int have_reports, uint16_t session_seed, int reseed)
{
    set_board_sound_folder(pictures);
    int loaded = load_sheet(&board->frame, edition, pictures, "MAIN") &&
             board->frame.width == 640 && board->frame.height == 200 &&
             load_sheet(&minimap, edition, pictures, "STRAT") && minimap.width == 224 && minimap.height == 160 &&
             load_sheet(&scenery, edition, pictures, "SCENERY") && scenery.width == 640 && scenery.height == 200 &&
             load_sheet(&army_sheet, edition, pictures, "ARMIES") && army_sheet.width == 640 && army_sheet.height == 200 &&
             (!allow_orders || (load_sheet(&cursor_sheet, edition, pictures, "CURS") &&
                                cursor_sheet.width == 240 && cursor_sheet.height == 40));
    if (loaded) {
        active_edition = edition;
        city_picture_path = sheet_path(edition, pictures, "WLC");
        showing_search_items = 0;
        showing_scores = W1_NO_CHART;
        showing_stack = showing_heroes = 0;
        vector_review.active = 0;
        faction_options.active = 0;
        menu_alert = 0;
        last_menu_heading = -1;
        last_menu_row = 0;
        quit_choice = W1_QUIT_CLOSED;
        showing_about = 0;
        disband = W1_DISBAND_IDLE;
        ruin.outcome = W1_RUIN_UNAVAILABLE;
        showing_library = 0;
        advice.mode = W1_ADVICE_CLOSED;
        item_menu = W1_ITEMS_CLOSED;
        construction.action = W1_NO_CONSTRUCTION;
        w1_close_city_orders(&city_orders);
        board_feedback = NULL;
        cursor_phase = 0;
        if (reseed) w1_ms_srand(&random_state, session_seed);
        reset_campaign_turn(board, &hero_rules, have_reports ? &production_dialog : NULL);
        if (allow_orders && (!load_sheet(&font_sheet, edition, pictures, "FONTS") ||
                             font_sheet.width != 256 || font_sheet.height != 120)) {
            w1_release_picture(&font_sheet);
            fprintf(stderr, "Add the original FONTS picture to enable turn controls.\n");
        }
        if (have_report_text && read_sheet(&fantasy_font,edition,pictures,"FANT",0) &&
            (fantasy_font.width != 256 || fantasy_font.height != 54))
            w1_release_picture(&fantasy_font);
        w1_apply_game_palette(&palettes, 0, 1, remember_color, board);
        if (game.view.right - game.view.left == 8 && game.view.bottom - game.view.top == 7)
            w1_center_board(board, game.view.x, game.view.y);
        else
            w1_center_on_capital(board);
    } else {
        w1_close_board(board);
    }
    return loaded;
}
