/* Shared state of the game board, sheet loading and small state queries. */
#include "board_internal.h"

W1SavedGame game;
W1Army armies[W1_ARMY_SLOTS];
uint16_t tiles[W1_MAP_WIDTH * W1_MAP_HEIGHT];
W1Picture scenery, army_sheet, cursor_sheet, font_sheet;
W1PlayerRules player_rules;
W1PlayerOrders orders;
int16_t sound_enabled;
int menu_alert;
W1VectorReview vector_review;
W1FrontEnd front_end;

int w1_take_board_alert(void)
{
    int pending = orders.blocked_move_alert || vector_review.alert_pending || menu_alert;
    menu_alert = 0;
    vector_review.alert_pending = 0;
    orders.blocked_move_alert = 0;
    return pending && sound_enabled;
}

W1ArmyCycle cycle;
W1StackReport stack_report;
int showing_stack, showing_heroes;
W1FactionOptions faction_options;

const W1BoardMenu board_menus[] = {
    {0x11e, 8, 151, 132, 64, 1, {{" About Warlords", "? ", '?'}}},
    {0x122, 72, 159, 108, 48, 5, {{" Observe Off", "alt O ", 0x118}, {" Sound Off", "alt M ", 0x132},
                    {" Save Game", "alt S ", 0x11f, 1}, {" Load Game", "alt L ", 0x126},
                    {" Quit", "^ Q ", 17, 1}}},
    {0x12e, 120, 111, 76, 80, 4, {{" Build", "- B ", 'b'}, {" Capital", "- C ", 'c'},
                      {" Disband", "- Q ", 'q'}, {" Raze", "- R ", 'r'}}},
    {0x113, 200, 135, 100, 72, 6, {{" Armies", "- A ", 'a'}, {" Cities", "- S ", 's'},
                      {" Gold", "- G ", 'g'}, {" Hatreds", "- H ", 'h'},
                      {" Production", "- P ", 'p'}, {" Winning", "- W ", 'w'}}},
    {0x123, 272, 103, 68, 64, 5, {{" Drop", "- D ", 'd'}, {" Find", "- F ", 'f'},
                      {" Inv", "- I ", 'i'}, {" Search", "- Z ", 'z'}, {" Take", "- T ", 't'}}},
    {0x12f, 336, 135, 100, 48, 5, {{" Stack", "- M ", 'm'}, {" Production", "- L ", 'l'},
                      {" Heroes", "- K ", 'k'}, {" Ruins", "- J ", 'j'}, {" Control", "- O ", 'o', 1}}},
    {0x114, 384, 135, 84, 64, 1, {{" End Turn", "alt E ", 0x112}}}
};

W1Picture menu_background, menu_bar_background;
int dragging_menu;
int menu_heading, menu_row, last_menu_heading, last_menu_row;
enum W1QuitChoice quit_choice;
int showing_about;
int have_about_text;
char about_lines[11][48];
W1Rectangle about_cancel = {273, 140, 64, 13};
W1HeroReport hero_report;
W1Picture minimap;
W1FocusMarker focus_marker;
int focus_drawn;
W1Disband disband;
W1TileLabels tile_labels;
W1FocusAction keyboard_focus;
char tile_heading[79], tile_detail[79];
int have_tile_labels;
int cycle_side, cycle_turn;
W1TurnController turns;
W1ProductionText production_text;
W1HumanProduction production_dialog;
W1CityOrders city_orders;
enum W1CityReviewControl city_review_focus;
W1Picture city_unit_art;
char *city_picture_path;
W1ConstructionOrder construction;
int highlighted_city;
W1HeroItemMenu item_menu;
int highlighted_item;
int showing_search_items;
W1RuinEncounter ruin;
W1LibraryText library_text;
int have_library_text, showing_library;
char library_clue[96];
W1SeerAdvice advice;
W1AdviceNames advice_names;
char search_message[79];
const char *board_feedback;
int showing_scores, have_report_text;
W1Picture fantasy_font;
W1WarReportText report_text;
W1WarNoticeText notice_text;
char battle_suffixes[4][40];
int have_battle_text;
W1WarNotices war_notices;
int have_notice_text;
unsigned notice_ticks;
uint8_t *report_background;
struct W1CityText city_text;
int have_city_text;
W1ComputerRules computer_rules;
W1ComputerContext computer_context;
int have_computer_rules;
W1MarchRules march_rules;
W1MarchState march_state;
int have_march_rules;
W1CityStrategyRules city_rules;
W1Reinforcements city_supply;
int have_city_rules;
W1OffensiveRules offensive_rules;
int have_offensive_rules;
W1TextEditor hero_editor;
int editing_hero;

int w1_board_naming_hero(void)
{
    return !front_end.stage && turns.phase == W1_TURN_HERO && turns.offer.decision == W1_HERO_NAME;
}

uint32_t random_state;
W1Edition active_edition;
int allow_orders;
unsigned cursor_phase;

char *sheet_path(W1Edition edition, const char *folder, const char *name)
{
    size_t length = strlen(folder);
    char *path;
    if (length > (size_t)-1 - 14)
        return 0;
    path = malloc(length + 14);
    if (!path)
        return 0;
    sprintf(path, "%s/%s.%s", folder, name, edition == W1_DEMO_102 ? "LBM" : "PCK");
    return path;
}

int read_sheet(W1Picture *picture, W1Edition edition, const char *folder, const char *name, int required)
{
    char *path = sheet_path(edition, folder, name);
    if (!path) return 0;

    int loaded = edition == W1_DEMO_102 ? w1_load_ilbm_pixels(picture, path)
                                    : w1_load_packed_picture(picture, "", path);
    if (!loaded && required)
        fprintf(stderr, "Could not open picture %s\n", path);
    free(path);
    return loaded;
}

int load_sheet(W1Picture *picture, W1Edition edition, const char *folder, const char *name)
{
    return read_sheet(picture, edition, folder, name, 1);
}

void put_picture(const W1Picture *source, W1Picture *frame, int x, int y)
{
    int plane, row;
    for (plane = 0; plane < 4; ++plane)
        for (row = 0; row < source->height; ++row)
            memcpy(frame->planes[plane] + (size_t)(row + y) * frame->stride + x / 8,
                   source->planes[plane] + (size_t)row * source->stride, source->width / 8);
}

void remember_color(void *context, unsigned index, W1VgaColor color)
{
    W1GameBoard *board = context;
    board->palette[index] = color;
}

void w1_close_board(W1GameBoard *board)
{
    w1_front_end_close(&front_end);
    if (campaign_picker_open(board)) close_save_picker(board);
    w1_release_picture(&menu_bar_background);
    dragging_menu = 0;
    focus_drawn = 0;
    w1_release_picture(&menu_background);
    free(city_picture_path);
    city_picture_path = NULL;
    w1_release_picture(&city_unit_art);
    free(report_background);
    report_background = NULL;
    w1_release_picture(&board->frame);
    w1_release_picture(&minimap);
    w1_release_picture(&scenery);
    w1_release_picture(&army_sheet);
    w1_release_picture(&cursor_sheet);
    w1_release_picture(&font_sheet);
    w1_release_picture(&fantasy_font);
}

void draw_selection(W1GameBoard *board)
{
    static const uint8_t side_color[8] = {1, 15, 14, 13, 12, 9, 8, 2};
    const W1Army *unit = orders.selection.leader;
    if (unit && cursor_sheet.height) {
        unsigned cell = cursor_phase + (orders.selection.group_active ? 4 : 0);
        w1_draw_selection_cursor(&cursor_sheet, &board->frame, unit->x - game.view.left,
                                 unit->y - game.view.top, cell, side_color[game.production.player]);
    }
}

void clear_order_list(W1GameBoard *board)
{
    for (unsigned y = 10; y < 162; y += 8)
        w1_draw_board_text(&board->frame, &font_sheet, 0, 2, y, "", 42);
}

int w1_board_showing_vector_arrival(void)
{
    return turns.phase == W1_TURN_VECTOR_ARRIVAL && war_notices.index >= war_notices.count;
}

int city_review_controls_active(void)
{
    return city_orders.mode == W1_REVIEW_CITY || city_orders.mode == W1_PICK_VECTOR;
}

int w1_board_uses_dialog_focus(void)
{
    return showing_about || menu_background.height || w1_board_showing_vector_arrival() ||
           vector_review.active || city_review_controls_active() ||
           faction_options.active || quit_choice != W1_QUIT_CLOSED;
}

int w1_board_prompt_active(void)
{
    if (front_end.stage) return 1;
    return font_sheet.height && (turns.phase != W1_TURN_HUMAN || w1_board_menu_active());
}

int w1_board_menu_active(void)
{
    return w1_board_uses_dialog_focus() || disband != W1_DISBAND_IDLE || showing_heroes || showing_stack || showing_scores || war_notices.index<war_notices.count || watching_computers() || w1_board_computer_turn_active() || city_orders.mode != W1_CITY_CLOSED || item_menu != W1_ITEMS_CLOSED ||
           construction.action != W1_NO_CONSTRUCTION || showing_search_items || showing_library || ruin_choice_active() ||
           advice.mode != W1_ADVICE_CLOSED;
}

W1PaletteTables palettes;

/* The original plays its samples from the game folder, one above PICTS. */
static int pending_sound = -1;
static char sound_folder[600];

void board_play_sound(W1Sound sound)
{
    if (sound_enabled) pending_sound = (int)sound;
}

int w1_take_board_sound(void)
{
    int sound = pending_sound;
    pending_sound = -1;
    return sound;
}

void set_board_sound_folder(const char *pictures)
{
    if (snprintf(sound_folder, sizeof sound_folder, "%s/..", pictures) >= (int)sizeof sound_folder)
        sound_folder[0] = 0;
}

const char *w1_board_sound_folder(void)
{
    return sound_folder;
}

int w1_board_sound_on(void)
{
    return sound_enabled != 0;
}
