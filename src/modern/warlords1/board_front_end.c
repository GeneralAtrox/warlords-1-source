/* Front-end glue: title and setup screens before the board. */
#include "board_internal.h"

/* The world waits behind the title and setup screens until Start or Load. */
static struct {
    W1Edition edition;
    W1ScenarioSetup *setup;
    char *pictures;
    int have_reports;
    uint16_t seed;
} pending;

static FILE *open_map(const char *pictures)
{
    static const char *const places[] = {"%s/../ILLURIA.MAP", "%s/ILLURIA.MAP"};
    char path[600];
    for (unsigned i = 0; i < 2; ++i) {
        if (snprintf(path, sizeof path, places[i], pictures) >= (int)sizeof path) return NULL;
        FILE *file = fopen(path, "rb");
        if (file) return file;
    }
    return fopen("ILLURIA.MAP", "rb");
}

int open_front_end(W1GameBoard *board, W1Edition edition, const char *pictures,
                   W1ScenarioSetup *setup, int have_reports, uint16_t seed)
{
    W1SaveSlot slots[W1_SAVE_SLOT_COUNT] = {0};
    FILE *map = open_map(pictures);
    int have_map = map && w1_load_illuria_map(map, tiles);
    char *setup_path = edition == W1_RETAIL_210 ? sheet_path(edition, pictures, "SETUP") : NULL;
    int have_saves = 0;
    if (map) fclose(map);
    if (edition == W1_RETAIL_210) {
        w1_scan_saved_game_slots(edition, slots);
        for (unsigned i = 0; i < W1_SAVE_SLOT_COUNT; ++i) have_saves |= slots[i].occupied;
    }
    int opened = have_map && load_sheet(&board->frame, edition, pictures, "MAIN") &&
                 board->frame.width == 640 && board->frame.height == 200 &&
                 load_sheet(&font_sheet, edition, pictures, "FONTS") && font_sheet.width == 256 &&
                 (edition != W1_RETAIL_210 || setup_path) &&
                 w1_front_end_open(&front_end, setup_path, have_saves);
    free(setup_path);
    if (opened && have_report_text && read_sheet(&fantasy_font, edition, pictures, "FANT", 0)) {
        if (fantasy_font.width == 256 && fantasy_font.height == 54) {
            front_end.fant = &fantasy_font;
            front_end.widths = report_text.glyph_width;
        } else {
            w1_release_picture(&fantasy_font);
        }
    }
    if (!opened) {
        if (!have_map) fprintf(stderr, "Could not find ILLURIA.MAP beside the %s folder.\n", pictures);
        free(setup);
        w1_close_board(board);
        return 0;
    }
    pending.edition = edition;
    pending.setup = setup;
    pending.pictures = malloc(strlen(pictures) + 1);
    if (pending.pictures) strcpy(pending.pictures, pictures);
    pending.have_reports = have_reports;
    pending.seed = seed;
    active_edition = edition;
    w1_apply_game_palette(&palettes, 3, 1, remember_color, board);
    set_board_sound_folder(pictures);
    if (w1_launch_switches.ai_only) {
        for (int i = 0; i < 8; ++i) {
            front_end.human[i] = 0;
            front_end.level[i] = 2;
        }
        return pending.pictures != NULL && start_campaign(board, W1_FRONT_END_START) && !board->finished;
    }
    board_play_sound(W1_SOUND_HORN); /* 1260:02CE */
    return pending.pictures != NULL;
}

/* 1312:000E after setup: w1_start_new_game with the generator seeded before the
 * title, then the first round. The save stream round trip gives the board the
 * same state that loading a w1new save gives it. */
static int start_campaign(W1GameBoard *board, enum W1FrontEndAction action)
{
    uint32_t rng;
    FILE *stream = tmpfile();
    for (int i = 0; i < 8; ++i) {
        game.diplomacy.human[i] = front_end.human[i];
        game.difficulty[i] = front_end.level[i];
    }
    /* The setup screen has no Observe, Enhance or Intense Combat controls. The
     * original starts every game with DS:208E, 209E and 2088 as the image holds
     * them (all 0; only the undocumented switch t sets 209E for computer sides).
     * Only the in-game options panel (200C:2414) changes them. */
    memset(game.observe, 0, sizeof game.observe);
    memset(game.enhance, 0, sizeof game.enhance);
    game.intense_combat = 0;
    if (pending.edition == W1_DEMO_102) {
        for (int i = 0; i < 8; ++i) {
            game.diplomacy.human[i] = i == 4;
            game.difficulty[i] = 3;
        }
        game.difficulty[0] = game.difficulty[3] = 1;
        game.difficulty[1] = 0;
    }
    /* 26D5:0008 on Start with the t switch: every computer side gets DS:209E = 1. */
    if (action == W1_FRONT_END_START && w1_launch_switches.extra_tough)
        for (int i = 0; i < 8; ++i) game.enhance[i] = (int16_t)(game.diplomacy.human[i] != 1);
    w1_ms_srand(&rng, pending.seed);
    w1_start_new_game(pending.edition, &game, pending.setup, &rng);
    memcpy(game.name, "Illuria", 7);
    int ready = stream && w1_write_saved_game(stream, pending.edition, &game) == W1_SAVE_OK &&
                fseek(stream, 0L, SEEK_SET) == 0 &&
                w1_read_saved_game(stream, pending.edition, &game) == W1_SAVE_OK;
    if (stream) fclose(stream);
    free(pending.setup);
    pending.setup = NULL;
    w1_front_end_close(&front_end);
    w1_release_picture(&font_sheet);
    random_state = rng;
    ready = ready && finish_opening(board, pending.edition, pending.pictures, pending.have_reports,
                                    pending.seed, 0);
    free(pending.pictures);
    pending.pictures = NULL;
    if (!ready) {
        fprintf(stderr, "Could not start a new game.\n");
        board->finished = 1;
        return 1;
    }
    if (action == W1_FRONT_END_START) {
        /* Round one: the computer sides move first, then each human side gets
         * 1a12:007E's notice, its hero offer and, on turn one, 1312:226A. */
        w1_start_first_round(&turns);
        cycle_side = -1;
        redraw_handoff(board);
    }
    if (action == W1_FRONT_END_LOAD) open_campaign_picker(board, 0, -1);
    return 1;
}

int front_end_action(W1GameBoard *board, enum W1FrontEndAction action)
{
    if (action == W1_FRONT_END_SHOW_SETUP) {
        w1_apply_game_palette(&palettes, 0, 1, remember_color, board);
        return 1;
    }
    if (action != W1_FRONT_END_START && action != W1_FRONT_END_LOAD) return action != W1_FRONT_END_NONE;
    w1_front_end_draw_leaving(&front_end, &board->frame, &font_sheet, action);
    if (action == W1_FRONT_END_START && front_end.setup.height) board_play_sound(W1_SOUND_DRUMROLL);
    if (board->present) board->present(board, board->display);
    /* 26d5:02CD: the original holds this panel for the 3.8-second drumroll. */
    if (action == W1_FRONT_END_START && board->wait_message && front_end.setup.height)
        board->wait_message(board, 69);
    return start_campaign(board, action);
}
