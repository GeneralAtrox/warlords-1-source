#include "game_board.h"
#include "text_editor.h"
#include "faction_options.h"
#include "front_end.h"
#include "alert_sound.h"
#include "army_dispatch.h"
#include "army_cycle.h"
#include "army_commands.h"
#include "stack_report.h"
#include "hero_report.h"
#include "tile_info.h"
#include "board_overlays.h"
#include "battle_animation.h"
#include "board_text.h"
#include "city_orders.h"
#include "vector_review.h"
#include "city_strategy.h"
#include "city_reinforcements.h"
#include "computer_strategy.h"
#include "construction.h"
#include "hero_recruitment.h"
#include "player_orders.h"
#include "player_search.h"
#include "ruin_encounter.h"
#include "seer_board.h"
#include "scenario.h"
#include "scenario_extensions.h"
#include "terrain_view.h"
#include "turns.h"
#include "war_report.h"
#include "warlords1.h"

#include <stdlib.h>
#include <string.h>

static W1SavedGame game;
static W1Army armies[W1_ARMY_SLOTS];
static uint16_t tiles[W1_MAP_WIDTH * W1_MAP_HEIGHT];
static W1Picture scenery, army_sheet, cursor_sheet, font_sheet;
static W1PlayerRules player_rules;
static W1PlayerOrders orders;
static int16_t sound_enabled;
static int menu_alert;

static W1VectorReview vector_review;
static W1FrontEnd front_end;

int w1_take_board_alert(void)
{
    int pending = orders.blocked_move_alert || vector_review.alert_pending || menu_alert;
    menu_alert = 0;
    vector_review.alert_pending = 0;
    orders.blocked_move_alert = 0;
    return pending && sound_enabled;
}
static W1ArmyCycle cycle;
static W1StackReport stack_report;
static int showing_stack, showing_heroes;
static W1FactionOptions faction_options;
typedef struct {
    const char *label, *shortcut;
    unsigned command;
    int separator_before;
} W1BoardMenuRow;

typedef struct {
    unsigned accelerator;
    int x, width, shortcut_x, heading_width, count;
    W1BoardMenuRow rows[6];
} W1BoardMenu;

enum { MENU_ABOUT, MENU_GAME, MENU_COMMANDS, MENU_REPORTS, MENU_HERO, MENU_SETTINGS, MENU_END };
static const W1BoardMenu board_menus[] = {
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
enum { MENU_Y = 10 };
static W1Picture menu_background, menu_bar_background;
static int dragging_menu;
static int menu_heading, menu_row, last_menu_heading, last_menu_row;
enum W1QuitChoice { W1_QUIT_CLOSED, W1_QUIT_EXIT, W1_QUIT_CANCEL };
static enum W1QuitChoice quit_choice;
static int showing_about;
static int have_about_text;
static char about_lines[11][48];
static W1Rectangle about_cancel = {273, 140, 64, 13};
static const char *const quit_labels[] = {"", " Exit ", "Cancel"};
static W1HeroReport hero_report;
static W1Picture minimap;
static W1FocusMarker focus_marker;
static uint8_t focus_background[4][9][4];
static int focus_drawn;
static W1Disband disband;
static W1TileLabels tile_labels;
static W1FocusAction keyboard_focus;
static char tile_heading[79], tile_detail[79];
static int have_tile_labels;
static int cycle_side, cycle_turn;
static W1TurnController turns;
static W1ProductionText production_text;
static W1HumanProduction production_dialog;
static W1CityOrders city_orders;
enum W1CityReviewControl {
    W1_CITY_REVIEW_BUILD, W1_CITY_REVIEW_SEND, W1_CITY_REVIEW_STOP, W1_CITY_REVIEW_EXIT
};
static enum W1CityReviewControl city_review_focus;
static W1Picture city_unit_art;
static char *city_picture_path;
static W1ConstructionOrder construction;
static int highlighted_city;
static W1HeroItemMenu item_menu;
static int highlighted_item;
static int showing_search_items;
static W1RuinEncounter ruin;
static W1LibraryText library_text;
static int have_library_text, showing_library;
static char library_clue[96];
static W1SeerAdvice advice;
static W1AdviceNames advice_names;
static char search_message[79];
static const char *board_feedback;
enum { W1_NO_CHART, W1_WINNING_CHART, W1_GOLD_CHART, W1_CITIES_CHART, W1_ARMIES_CHART,
       W1_PRODUCTION_CHART, W1_HATREDS_REPORT, W1_FIND_HEROES, W1_ARMY_INFO_REPORT, W1_SPECIAL_LOCATIONS };
static int showing_scores, have_report_text;
static W1Picture fantasy_font;
static W1WarReportText report_text;
static W1WarNoticeText notice_text;
static char battle_suffixes[4][40];
static int have_battle_text;
static W1WarNotices war_notices;
static int have_notice_text;
static unsigned notice_ticks;
static uint8_t *report_background;
static struct { char gold[64], transfer[3][40]; } city_text;
static char city_result[160];
static int have_city_text;
static W1ComputerRules computer_rules;
static W1ComputerContext computer_context;
static int have_computer_rules;
static W1MarchRules march_rules;
static W1MarchState march_state;
static int have_march_rules;
static W1CityStrategyRules city_rules;
static W1CityPlanning city_plan;
static W1Reinforcements city_supply;
static int have_city_rules;
static W1OffensiveRules offensive_rules;
static int have_offensive_rules;
static W1TextEditor hero_editor;
static int editing_hero;

int w1_board_naming_hero(void)
{
    return !front_end.stage && turns.phase == W1_TURN_HERO && turns.offer.decision == W1_HERO_NAME;
}

static uint32_t random_state;
static W1Edition active_edition;
static int allow_orders;
static unsigned cursor_phase;

static char *sheet_path(W1Edition edition, const char *folder, const char *name)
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

static int read_sheet(W1Picture *picture, W1Edition edition, const char *folder, const char *name, int required)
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

static int load_sheet(W1Picture *picture, W1Edition edition, const char *folder, const char *name)
{
    return read_sheet(picture, edition, folder, name, 1);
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

static void close_save_picker(W1GameBoard *board);
static int campaign_picker_open(const W1GameBoard *board);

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

static void clear_order_list(W1GameBoard *board)
{
    for (unsigned y = 10; y < 162; y += 8)
        w1_draw_board_text(&board->frame, &font_sheet, 0, 2, y, "", 42);
}

static int menu_x(void)
{
    if (menu_heading == MENU_END && active_edition != W1_RETAIL_210)
        return board_menus[MENU_SETTINGS].x;
    return board_menus[menu_heading].x;
}

static int menu_row_top(int row)
{
    int y = MENU_Y + 2 + row * 10;
    for (int i = 0; i <= row; ++i)
        y += 2 * board_menus[menu_heading].rows[i].separator_before;
    return y;
}

static void invert_menu_rectangle(W1Picture *frame, int x, int y, int width, int height, unsigned color)
{
    int first = x / 8, last = (x + width - 1) / 8;
    for (unsigned plane = 0; plane < 4; ++plane) {
        if (!(color & (1u << plane))) continue;
        for (int row = y; row < y + height; ++row) {
            uint8_t *line = frame->planes[plane] + row * frame->stride;
            for (int column = first; column <= last; ++column) {
                unsigned mask = column == first ? 255u >> (x % 8) : 255u;
                if (column == last) mask &= 255u << (7 - (x + width - 1) % 8);
                line[column] ^= (uint8_t)mask;
            }
        }
    }
}

static void draw_board_menu(W1GameBoard *board)
{
    const W1BoardMenu *menu = &board_menus[menu_heading];
    W1Picture *frame = &board->frame;
    int x = menu_x(), w = menu->width, h = menu_background.height;
    w1_fill_rectangle(frame, x+1, MENU_Y, w-3, h-2, 1);
    w1_fill_rectangle(frame, x, MENU_Y+h-2, w-2, 1, 0);
    w1_fill_rectangle(frame, x+2, MENU_Y+h-1, w-2, 1, 0);
    w1_fill_rectangle(frame, x, MENU_Y, 1, h-2, 0);
    w1_fill_rectangle(frame, x+w-2, MENU_Y, 1, h-1, 0);
    w1_fill_rectangle(frame, x+w-1, MENU_Y+1, 1, h-1, 0);
    for (int row = 0; row < menu->count; ++row) {
        int y = menu_row_top(row);
        const char *label = menu->rows[row].label;
        if (menu_heading == MENU_GAME && row == 0 && !march_state.observe_all) label = " Observe On ";
        if (menu_heading == MENU_GAME && row == 1 && !sound_enabled) label = " Sound On ";
        if (menu->rows[row].separator_before)
            w1_fill_rectangle(frame, x+1, y-3, w-2, 1, 0);
        w1_draw_label_field(frame, &font_sheet, 2, x+3, y, label, menu->shortcut_x-3, 1);
        w1_draw_label_field(frame, &font_sheet, 2, x+menu->shortcut_x, y, menu->rows[row].shortcut,
                            w-menu->shortcut_x-1, 1);
        if (row == menu_row) invert_menu_rectangle(frame, x+1, y-1, w-3, 9, 15);
    }
}

static int open_board_menu(W1GameBoard *board, int heading, int row)
{
    menu_heading = heading;
    menu_row = row;
    const W1BoardMenu *menu = &board_menus[heading];
    int height = menu_row_top(menu->count - 1) - MENU_Y + 11;
    int width = (menu->width + 7) / 8 * 8;
    if (!w1_create_picture(&menu_background, width, height)) return 0;
    if (!w1_create_picture(&menu_bar_background, 640, MENU_Y)) {
        w1_release_picture(&menu_background);
        return 0;
    }
    for (unsigned plane = 0; plane < 4; ++plane) {
        size_t size = (size_t)MENU_Y * board->frame.stride;
        memcpy(menu_bar_background.planes[plane], board->frame.planes[plane], size);
        memcpy(board->frame.planes[plane], army_sheet.planes[plane] + 190 * army_sheet.stride, size);
    }
    for (unsigned plane = 0; plane < 4; ++plane)
        for (int y = 0; y < height; ++y)
            memcpy(menu_background.planes[plane] + y * menu_background.stride,
                   board->frame.planes[plane] + (y + MENU_Y) * board->frame.stride + menu_x()/8,
                   width/8);
    invert_menu_rectangle(&board->frame, menu_x(), 0, menu->heading_width, 9, 7);
    draw_board_menu(board);
    return 1;
}

static void hide_board_menu(W1GameBoard *board)
{
    put_picture(&menu_bar_background, &board->frame, 0, 0);
    w1_release_picture(&menu_bar_background);
    put_picture(&menu_background, &board->frame, menu_x(), MENU_Y);
    w1_release_picture(&menu_background);
}

static int close_board_menu(W1GameBoard *board, int accept, int remember)
{
    unsigned command = accept && menu_row >= 0 ? board_menus[menu_heading].rows[menu_row].command : 0;
    dragging_menu = 0;
    hide_board_menu(board);
    if (command) {
        if (remember) {
            last_menu_heading = menu_heading;
            last_menu_row = menu_row;
        }
        if (command == 0x112) w1_board_end_turn(board);
        else w1_board_answer(board, command);
    }
    return 1;
}

static int pointer_menu_heading(int x, int y)
{
    if (x < 8 || x >= 640 || y < 0 || y >= 9) return -1;
    for (int i = MENU_END; i >= MENU_ABOUT; --i) {
        if (i == MENU_SETTINGS && active_edition != W1_RETAIL_210) continue;
        int left = i == MENU_END && active_edition != W1_RETAIL_210 ? board_menus[MENU_SETTINGS].x : board_menus[i].x;
        if (x >= left) return i;
    }
    return -1;
}

int w1_board_menu_pointer(W1GameBoard *board, int x, int y, enum W1MenuPointerEvent event)
{
    if (front_end.stage) return 0;
    if (event == W1_MENU_CANCEL)
        return dragging_menu ? close_board_menu(board, 0, 0) : 0;
    if (!dragging_menu && event != W1_MENU_PRESS) return 0;
    int changed = event == W1_MENU_PRESS;
    int heading = pointer_menu_heading(x, y);
    if (!menu_background.height) {
        if (!allow_orders || !font_sheet.height || turns.phase != W1_TURN_HUMAN || w1_board_menu_active() ||
            y < 0 || y >= 5 || x < 0 || x >= 639 || (y >= 1 && x >= 405 && x <= 623)) return 0;
        if (heading < 0) return 0;
        if (!open_board_menu(board, heading, -1)) return 0;
    } else if (heading >= 0 && heading != menu_heading) {
        changed = 1;
        hide_board_menu(board);
        if (!open_board_menu(board, heading, -1)) {
            dragging_menu = 0;
            return 1;
        }
    }
    dragging_menu = 1;
    int row = -1;
    if (x >= menu_x() && x < menu_x() + board_menus[menu_heading].width)
        for (int i = 0; i < board_menus[menu_heading].count; ++i) {
            int top = menu_row_top(i);
            if (y >= top && y < top + 9) { row = i; break; }
        }
    if (row != menu_row) {
        menu_row = row;
        changed = 1;
        draw_board_menu(board);
    }
    if (event == W1_MENU_RELEASE) return close_board_menu(board, row >= 0, 0);
    return changed;
}

int w1_board_showing_vector_arrival(void)
{
    return turns.phase == W1_TURN_VECTOR_ARRIVAL && war_notices.index >= war_notices.count;
}

static int city_review_controls_active(void)
{
    return city_orders.mode == W1_REVIEW_CITY || city_orders.mode == W1_PICK_VECTOR;
}

int w1_board_uses_dialog_focus(void)
{
    return showing_about || menu_background.height || w1_board_showing_vector_arrival() ||
           vector_review.active || city_review_controls_active() ||
           faction_options.active || quit_choice != W1_QUIT_CLOSED;
}

static W1Rectangle quit_button(enum W1QuitChoice choice)
{
    W1Rectangle rect = {76, 97, 4, 13};
    if (choice == W1_QUIT_CANCEL) rect.x = 256;
    for (const char *s = quit_labels[choice]; *s; ++s)
        rect.width += fantasy_font.height ? report_text.glyph_width[(unsigned char)*s-32] : 8;
    return rect;
}

static void draw_quit_dialog(W1GameBoard *board)
{
    W1Rectangle panel = {56,49,264,72};
    w1_draw_dialog_border(&board->frame, &panel, 1);
    w1_fill_rectangle(&board->frame, panel.x, panel.y, panel.width, panel.height, 3);
    if (fantasy_font.height)
        w1_draw_fantasy_text(&board->frame, &fantasy_font, report_text.glyph_width, 120,69,"Exit to DOS?");
    else
        w1_draw_board_text(&board->frame, &font_sheet, 0, 15,69,"Exit to DOS?",12);
    for (int choice = W1_QUIT_EXIT; choice <= W1_QUIT_CANCEL; ++choice) {
        W1Rectangle button = quit_button(choice);
        if (fantasy_font.height)
            w1_draw_text_button(&board->frame, &fantasy_font, report_text.glyph_width, &button,
                                quit_labels[choice], 1, 1);
        else
            w1_draw_label_field(&board->frame, &font_sheet, 0, button.x,button.y+2,
                                quit_labels[choice],button.width,3);
        if (choice == quit_choice)
            w1_draw_beveled_frame(&board->frame, button.x-2,button.y-1,button.width+4,button.height+2,15,15);
    }
}

static void draw_about_dialog(W1GameBoard *board)
{
    static const char *const credits[] = {
        "Design, art and code by Steve Fawkner",
        "AI by Roger Keating",
        "DOS port by Stephen Hart",
        "DOS tools by Simon Hayes",
        "Produced by Gregor Whiley",
        "Ideas from Janeen Andrews,",
        "Karl-Peter Baum, Phillip Grinstein,",
        "Mark Hill, Justin Weaver and TIM"
    };
    const char *edition = active_edition == W1_DEMO_102 ? "Demo 1.02" : "Retail 2.10";
    W1Picture *frame = &board->frame;
    W1Rectangle panel = {28, 15, 320, 140};

    w1_draw_dialog_border(frame, &panel, 1);
    w1_fill_rectangle(frame, panel.x, panel.y, panel.width, panel.height, 3);
    if (have_about_text && fantasy_font.height) {
        static const uint8_t y[] = {2, 16, 27, 40, 52, 64, 76, 90, 102, 114, 126};
        const char *label = " Cancel ";
        for (unsigned i = 0; i < sizeof y; ++i) {
            int x = i == 0 ? 28 : i == 2 ? 64 : 8;
            w1_draw_fantasy_text(frame, &fantasy_font, report_text.glyph_width,
                                 panel.x + x, panel.y + y[i], about_lines[i]);
        }
        about_cancel.width = 4;
        for (const char *c = label; *c; ++c) about_cancel.width += report_text.glyph_width[*c - 32];
        w1_draw_text_button(frame, &fantasy_font, report_text.glyph_width, &about_cancel, label, 1, 1);
        return;
    }
    about_cancel.width = 64;
    w1_fill_rectangle(frame, panel.x + 8, panel.y + 29, panel.width - 16, 1, 11);
    w1_draw_board_text(frame, &font_sheet, 0, 5, 22, "About this Warlords build", 25);
    w1_draw_board_text(frame, &font_sheet, 0, 5, 34, edition, 11);
    for (unsigned i = 0; i < sizeof credits / sizeof credits[0]; ++i)
        w1_draw_board_text(frame, &font_sheet, 0, 5, 49 + 11 * i, credits[i], (unsigned)strlen(credits[i]));
    w1_fill_rectangle(frame, panel.x + 8, 136, panel.width - 16, 1, 11);
    w1_draw_beveled_frame(frame, about_cancel.x, about_cancel.y,
                          about_cancel.width, about_cancel.height, 15, 15);
    w1_draw_label_field(frame, &font_sheet, 0, about_cancel.x + 7, about_cancel.y + 2,
                        "Cancel", about_cancel.width - 14, 1);
}

static void draw_stack_report(W1GameBoard *board)
{
    static const char *const bonuses[] = {"-", "fly", "spc", "s/f"};
    clear_order_list(board);
    w1_draw_board_text(&board->frame, &font_sheet, 0, 10, 13, "Name              Bonus Move Strn", 33);
    for (int row = 0; row < stack_report.count; ++row) {
        const W1Army *unit = &armies[stack_report.slots[row]];
        const char *name = (unsigned)unit->type < 16 ? production_text.units[(int)unit->type] : "";
        int hero = unit->type == 15 && (unsigned)unit->serial < W1_HERO_SLOTS;
        char line[48], label[6], bonus[8];
        int y = 25 + row * 15;
        if (hero) name = (const char *)game.hero_name_bytes + 20 * unit->serial;
        if (stack_report.kind[row] == W1_STACK_HERO)
            snprintf(bonus, sizeof bonus, "%+d", stack_report.bonus[row]);
        else
            snprintf(bonus, sizeof bonus, "%s", bonuses[stack_report.kind[row]]);
        snprintf(label,sizeof label,"%d %c",row+1,(stack_report.checked & (1u << row)) ? '+' : '-');
        w1_draw_board_text(&board->frame,&font_sheet,0,3,y+2,label,4);
        int show_icon = (unsigned)unit->type < 16 && (unsigned)unit->owner < 8 &&
                        (!hero || memchr(name,0,16) != NULL);
        if (show_icon) {
            for (int plane = 0; plane < 4; ++plane)
                for (int line_no = 0; line_no < 14; ++line_no)
                    memcpy(board->frame.planes[plane] + (size_t)(y+line_no)*board->frame.stride + 7,
                           army_sheet.planes[plane] + (size_t)(14*unit->owner+line_no)*army_sheet.stride + 4*unit->type,4);
        }
        snprintf(line,sizeof line,"%-16.*s %4s %3d %4d",show_icon ? 16 : 20,name,bonus,unit->moves,stack_report.strength[row]);
        w1_draw_board_text(&board->frame,&font_sheet,0,show_icon ? 11 : 7,y+2,line,show_icon ? 32 : 36);
    }
    w1_draw_board_text(&board->frame,&font_sheet,0,36,145,"OK",4);
}

static void draw_hero_report(W1GameBoard *board)
{
    const W1Army *hero = &armies[hero_report.slots[hero_report.selected]];
    const W1ObjectList *items = &game.inventory.list;
    const char *name = (unsigned)hero->serial < W1_HERO_SLOTS ?
                       (const char *)game.hero_name_bytes + 20 * hero->serial : "";
    char line[64];
    clear_order_list(board);
    snprintf(line, sizeof line, "%.20s", name);
    w1_draw_board_text(&board->frame, &font_sheet, 0, 11, 6, line, 24);
    int tile = (unsigned)hero->x < W1_MAP_WIDTH && (unsigned)hero->y < W1_MAP_HEIGHT ?
               tiles[hero->y * W1_MAP_WIDTH + hero->x] & 127 : 0;
    snprintf(line, sizeof line, "%s %.20s", player_rules.terrain[tile] == 10 ? "In" : "Near",
             hero_report.city >= 0 ? game.production.cities[hero_report.city].name : "");
    w1_draw_board_text(&board->frame, &font_sheet, 0, 6, 19, line, 30);
    for (int row = -1; row < 7; ++row) {
        int slot = row < 0 ? hero_report.slots[hero_report.selected] : hero_report.companions[row];
        if (slot < 0) continue;
        const W1Army *unit = &armies[slot];
        if ((unsigned)unit->owner >= 8 || (unsigned)unit->type >= 16) continue;
        int y = row < 0 ? 5 : 30;
        int column = row < 0 ? 1 : 1 + row * 5;
        for (int plane = 0; plane < 4; ++plane)
            for (int line_no = 0; line_no < 14; ++line_no)
                memcpy(board->frame.planes[plane] + (size_t)(y+line_no)*board->frame.stride + column,
                       army_sheet.planes[plane] + (size_t)(14*unit->owner+line_no)*army_sheet.stride + 4*unit->type, 4);
    }
    snprintf(line, sizeof line, "Battle %+d        Strength %d", hero_report.strength_bonus, hero->strength);
    w1_draw_board_text(&board->frame, &font_sheet, 0, 3, 48, line, 35);
    snprintf(line, sizeof line, "Command %+d       Move %d", hero_report.command_bonus, hero->moves);
    w1_draw_board_text(&board->frame, &font_sheet, 0, 3, 61, line, 35);
    for (int row = -1; row <= 1; ++row) {
        int item = hero_report.item + row;
        const char *text = item >= 0 && item < items->count ? items->names[item] : "";
        snprintf(line, sizeof line, "%.20s", text);
        w1_draw_board_text(&board->frame, &font_sheet, 0, 10, 90 + row * 13, line, 25);
    }
    if (items->count) {
        const W1ItemRecord *item = &game.inventory.items[items->ids[hero_report.item]];
        snprintf(line, sizeof line, "%s %+d", item->effect == 2 ? "Com" : "Bat", item->value);
        w1_draw_board_text(&board->frame, &font_sheet, 0, 1, 90, line, 8);
    }
    w1_draw_board_text(&board->frame, &font_sheet, 0, 2, 73, hero_report.item > 0 ? "Up" : "", 5);
    w1_draw_board_text(&board->frame, &font_sheet, 0, 1, 101, hero_report.item+1 < items->count ? "Down" : "", 6);
    snprintf(line, sizeof line, "%d of %d", hero_report.selected + 1, hero_report.count);
    w1_draw_board_text(&board->frame, &font_sheet, 0, 1, 117, line, 8);
    w1_draw_board_text(&board->frame, &font_sheet, 0, 9, 117, hero_report.count > 1 ? "Next" : "", 6);
    w1_draw_board_text(&board->frame, &font_sheet, 0, 18, 117, hero_report.count > 1 ? "Prev" : "", 6);
    w1_draw_board_text(&board->frame, &font_sheet, 0, 27, 117, "OK", 4);
    w1_draw_hero_report_map(&hero_report, armies, &minimap, &army_sheet, &board->frame, 408, 5);
}

static void draw_hero_items(W1GameBoard *board)
{
    const W1ObjectList *list = &game.inventory.list;
    const char *heading = item_menu == W1_ITEMS_PICK_UP ? "Items on this tile" :
                          item_menu == W1_ITEMS_DROP ? "Choose an item to drop" : "Items carried by this hero";
    clear_order_list(board);
    w1_draw_board_text(&board->frame, &font_sheet, 0, 2, 12, heading, 42);
    if (!list->count) w1_draw_board_text(&board->frame, &font_sheet, 0, 2, 25, "No items", 42);
    for (int i = 0; i < list->count; ++i) {
        char line[32];
        snprintf(line, sizeof line, "%c %.20s", i == highlighted_item ? '>' : ' ', list->names[i]);
        w1_draw_board_text(&board->frame, &font_sheet, 0, 2, 25 + 9*i, line, 42);
    }
}

static void draw_city_orders(W1GameBoard *board)
{
    W1ProductionCity *city = &game.production.cities[city_orders.city];
    char line[80];
    clear_order_list(board);
    snprintf(line, sizeof line, "%.20s   Gold %d", city->name, game.player_records[game.production.player].gold);
    w1_draw_board_text(&board->frame, &font_sheet, 0, 2, 12, line, 42);
    if (city->remaining > 0 && (unsigned)city->unit_type < W1_CITY_UNIT_TYPES) {
        snprintf(line, sizeof line, "Current: %s, %d turns", production_text.units[(int)city->unit_type], city->remaining);
    } else strcpy(line, "Current: idle");
    w1_draw_board_text(&board->frame, &font_sheet, 0, 2, 23, line, 42);
    if (city->remaining > 0 && city->vector_enabled)
        snprintf(line, sizeof line, "Sending to (%d, %d)", city->vector_x, city->vector_y);
    else line[0] = 0;
    w1_draw_board_text(&board->frame, &font_sheet, 0, 2, 32, line, 42);
    for (int i = 0; i < city_orders.count; ++i) {
        int type = city_orders.types[i];
        snprintf(line, sizeof line, "%c%d %-16.16s %2d turns %3d gold",
                 i == city_orders.slot ? '>' : ' ', i + 1, production_text.units[type],
                 city->build_time[type], city->cost[type]);
        w1_draw_board_text(&board->frame, &font_sheet, 0, 2, 46 + 13*i, line, 42);
    }
    if (city_orders.slot >= 0) {
        int type = city_orders.types[city_orders.slot];
        snprintf(line, sizeof line, "Strength %d   Movement %d", city->strength[type], city->moves[type]);
        w1_draw_board_text(&board->frame, &font_sheet, 0, 2, 130, line, 42);
    }
}

static void review_label(W1Picture *frame, int x, int y, unsigned width, const char *text)
{
    w1_draw_label_field(frame, &font_sheet, 0, 22+x, 12+y, text, width, 0);
}

static void review_unit_icon(W1Picture *frame, int type, unsigned x, unsigned y)
{
    if ((unsigned)type < 16)
        w1_draw_report_army_icon(frame, &army_sheet, game.production.player, (unsigned)type, 22+x, 12+y, 0);
}

static void draw_vector_review(W1GameBoard *board)
{
    W1Picture *frame = &board->frame;
    const W1Rectangle client = {22,12,332,146};
    const W1ProductionCity *cities = game.production.cities;
    const W1ProductionCity *city = &cities[vector_review.city];
    char line[55];
    w1_draw_dialog_border(frame, &client, 1);
    w1_fill_rectangle(frame, client.x, client.y, client.width, client.height, 0);
    w1_draw_route_notice(frame, &scenery, vector_review.notice);
    review_label(frame, 44, 7, 130, city->name);
    if (city->remaining) {
        review_unit_icon(frame, city->unit_type, 183, 5);
        snprintf(line, sizeof line, "%dt", city->remaining);
        review_label(frame, 230, 8, 30, line);
    }
    for (int stage = 0; stage < W1_TRANSIT_STAGES; ++stage)
        review_unit_icon(frame, vector_review.routes.departing_units[stage], 262+36*stage, 5);
    for (int slot = 0; slot < vector_review.count; ++slot) {
        int type = vector_review.types[slot];
        unsigned x = 41+169*(slot/2), y = 24+16*(slot%2);
        snprintf(line, sizeof line, "F%d", slot+5);
        review_label(frame, x-34, y+2, 25, line);
        if (vector_review.selected == slot)
            w1_draw_beveled_frame(frame, 22+x-1, 12+y-1, 34, 16, 15, 8);
        review_unit_icon(frame, type, x, y);
        snprintf(line, sizeof line, "%dt/%dgp", city->build_time[type], city->cost[type]);
        review_label(frame, x+48, y+2, 74, line);
    }
    for (int row = 0; row < W1_INCOMING_ROUTES; ++row) {
        int source = vector_review.routes.sources[row];
        if (source < 0) continue;
        unsigned y = 72+15*row;
        review_label(frame, 44, y+4, 130, cities[source].name);
        review_unit_icon(frame, cities[source].unit_type, 183, y);
        snprintf(line, sizeof line, "%dt", cities[source].remaining);
        review_label(frame, 230, y+2, 30, line);
        for (int stage = 0; stage < W1_TRANSIT_STAGES; ++stage)
            review_unit_icon(frame, vector_review.routes.arriving_units[row][stage], 262+36*stage, y);
    }
    if (vector_review.displayed_destination >= 0)
        review_label(frame, 44, 136, 130, cities[vector_review.displayed_destination].name);
    for (unsigned control = W1_REVIEW_OK; control <= W1_REVIEW_OUTGOING; ++control) {
        if (!w1_review_button_visible(control, vector_review.target >= 0)) continue;
        unsigned i = control - W1_REVIEW_OK;
        W1Rectangle rect = {0,0,0,13};
        rect.x = 22+w1_review_buttons[i].x;
        rect.y = 12+w1_review_buttons[i].y;
        rect.width = w1_review_buttons[i].width;
        int enabled = w1_review_control_enabled(&vector_review, &game, control);
        if (fantasy_font.height)
            w1_draw_text_button(frame, &fantasy_font, report_text.glyph_width, &rect, w1_review_buttons[i].label, enabled, 1);
        else if (enabled) review_label(frame, w1_review_buttons[i].x, w1_review_buttons[i].y, rect.width, w1_review_buttons[i].label);
        if (vector_review.focus == control)
            w1_draw_beveled_frame(frame, rect.x, rect.y, rect.width, rect.height, 15, 15);
    }
}

static void vector_review_click(int x, int y)
{
    if (x >= 411 && x < 629 && y >= 7 && y < 163) {
        w1_pick_vector_dialog_city(&vector_review, &game, (int16_t)((x-411)/2), (int16_t)(y-7));
        return;
    }
    x -= 22;
    y -= 12;
    for (unsigned control = W1_REVIEW_OK; control <= W1_REVIEW_OUTGOING; ++control) {
        if (!w1_review_button_visible(control, vector_review.target >= 0)) continue;
        unsigned i = control - W1_REVIEW_OK;
        if (x >= w1_review_buttons[i].x && x < w1_review_buttons[i].x+w1_review_buttons[i].width &&
            y >= w1_review_buttons[i].y && y < w1_review_buttons[i].y+13) {
            w1_apply_review_control(&vector_review, &game, control);
            return;
        }
    }
    if (vector_review.target < 0) {
        for (int slot = 0; slot < vector_review.count; ++slot) {
            int left = 41+169*(slot/2), top = 24+16*(slot%2);
            if (x >= left && x < left+32 && y >= top && y < top+14)
                w1_select_vector_production_slot(&vector_review, slot);
        }
    }
}

static int ruin_choice_active(void)
{
    return ruin.outcome == W1_RUIN_ALTAR || ruin.outcome == W1_RUIN_THRONE;
}

static void describe_ruin(void)
{
    switch (ruin.outcome) {
    case W1_RUIN_HERO_SLAIN: board_feedback = "The guardian slew your hero."; break;
    case W1_RUIN_EMPTY: board_feedback = "The ruin is empty."; break;
    case W1_RUIN_ARTIFACT:
        snprintf(search_message,sizeof search_message,"Found %.20s. It lies on this tile.",
                 game.inventory.items[ruin.amount].name);
        board_feedback = search_message;
        break;
    case W1_RUIN_GOLD:
        snprintf(search_message,sizeof search_message,"Your hero found %d gold.",ruin.amount);
        board_feedback = search_message;
        break;
    case W1_RUIN_ALLIES:
        snprintf(search_message,sizeof search_message,"%d %s joined your side.",ruin.amount,
                 ruin.amount == 1 ? "ally" : "allies");
        board_feedback = search_message;
        break;
    case W1_RUIN_ALTAR: board_feedback = "Your hero finds an altar. Pray here?"; break;
    case W1_RUIN_THRONE: board_feedback = "Your hero finds an ancient throne. Sit on it?"; break;
    case W1_RUIN_LEFT: board_feedback = "Your hero left the ruin."; break;
    case W1_RUIN_STRENGTH:
        board_feedback = ruin.amount > 0 ? "Your hero gained a point of strength." :
                         ruin.amount < 0 ? "Your hero lost a point of strength." : "Your hero's strength stayed the same.";
        break;
    default: board_feedback = "This hero encounter is still under reconstruction."; break;
    }
}

static int watching_computers(void)
{
    return turns.ending.observe_computers &&
           (turns.phase == W1_TURN_COMPUTER || turns.phase == W1_TURN_OBSERVER_CONFIRM);
}

static int can_show_scores(void)
{
    return font_sheet.height && war_notices.index>=war_notices.count && turns.phase != W1_TURN_OBSERVER_CONFIRM &&
           (turns.phase == W1_TURN_FINISHED || watching_computers() ||
                                 (turns.phase == W1_TURN_HUMAN && !w1_board_menu_active()));
}

static void copy_war_panel(W1GameBoard *board, int restore)
{
    for (unsigned p=0;p<4;++p) {
        uint8_t *panel=board->frame.planes[p]+167*board->frame.stride;
        uint8_t *backup=report_background+p*32*80;
        if (restore) memcpy(panel,backup,32*80);
        else memcpy(backup,panel,32*80);
    }
}

static void collect_war_notices(W1GameBoard *board)
{
    if (!have_notice_text || war_notices.index<war_notices.count ||
        (!turns.ending.eliminated && !turns.ending.show_demo_limit && !turns.ending.round_notice)) return;
    if (!report_background) report_background=malloc(4*32*80);
    if (!report_background) return;
    w1_collect_war_notices(&war_notices,&turns.ending,&notice_text,advice_names.factions);
    notice_ticks=0;
    if (war_notices.count) copy_war_panel(board,0);
}

static void draw_report_chart(W1GameBoard *board)
{
    if (showing_scores == W1_HATREDS_REPORT || showing_scores == W1_FIND_HEROES ||
        showing_scores == W1_ARMY_INFO_REPORT || showing_scores == W1_SPECIAL_LOCATIONS) {
        const char *prompt;
        if (showing_scores == W1_HATREDS_REPORT) {
            w1_draw_hatreds_report(&board->frame, &fantasy_font, &font_sheet, &army_sheet, &scenery,
                                   &report_text, &game, advice_names.factions, active_edition, 1);
            prompt = "How the other leaders view you";
        } else if (showing_scores == W1_SPECIAL_LOCATIONS) {
            prompt = w1_show_special_location_status_map(&board->frame, &army_sheet, &game);
        } else if (showing_scores == W1_FIND_HEROES) {
            prompt = w1_draw_find_heroes(&board->frame, &game.production, 1);
        } else {
            prompt = w1_draw_army_info(&board->frame, &game.production, 1);
        }
        w1_draw_war_notice(&board->frame, &fantasy_font, &report_text, prompt, 1);
        if (!fantasy_font.height)
            w1_draw_board_text(&board->frame, &font_sheet, 0, 25, 178, prompt, 30);
        return;
    }
    if (showing_scores == W1_PRODUCTION_CHART) {
        w1_draw_production_report(&board->frame, &fantasy_font, &army_sheet, &report_text, &game, 1);
        if (!have_report_text || !fantasy_font.height)
            w1_draw_board_text(&board->frame, &font_sheet, 0, 69, 178, "Produce", 7);
        return;
    }
    if (showing_scores == W1_ARMIES_CHART) {
        w1_draw_armies_report(&board->frame, &fantasy_font, &report_text, &game.production, 1);
        if (!have_report_text || !fantasy_font.height)
            w1_draw_board_text(&board->frame, &font_sheet, 0, 69, 178, "Armies", 7);
        return;
    }
    if (showing_scores == W1_CITIES_CHART) {
        w1_draw_cities_report(&board->frame, &fantasy_font, &report_text, game.city_counts, 1);
        if (!have_report_text || !fantasy_font.height)
            w1_draw_board_text(&board->frame, &font_sheet, 0, 69, 178, "Cities", 7);
        return;
    }
    if (showing_scores == W1_GOLD_CHART) {
        w1_draw_gold_report(&board->frame, &fantasy_font, &report_text, game.player_records, 1);
        if (!have_report_text || !fantasy_font.height)
            w1_draw_board_text(&board->frame, &font_sheet, 0, 69, 178, "Gold", 7);
        return;
    }
    int16_t scores[8];
    w1_winning_scores(&game, scores);
    w1_draw_war_report(&board->frame,&fantasy_font,&report_text,scores,1);
    if (!have_report_text || !fantasy_font.height)
        w1_draw_board_text(&board->frame,&font_sheet,0,69,178,"Winning",7);
}

static const char *war_result_message(void)
{
    switch (turns.ending.outcome) {
    case W1_WAR_WON:
        snprintf(search_message, sizeof search_message, "Player %d won the war. You may inspect Illuria.",
                 turns.ending.winner + 1);
        return search_message;
    case W1_HUMANS_DEFEATED: return "The last human side has fallen.";
    case W1_DOMINATION_ACCEPTED: return "The other sides surrendered. You may inspect Illuria.";
    case W1_DEMO_LIMIT: return "The demo has ended at turn 40. You may inspect Illuria.";
    case W1_NO_SURVIVORS: return "No side remains in Illuria.";
    default: return game.war_over ? "The war is over. You may inspect Illuria." : NULL;
    }
}

static void draw_turn_panel(W1GameBoard *board)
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

static void focus_backing(W1Picture *frame, W1FocusMarker marker, int restore)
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

static void draw_focus_sprite(W1Picture *frame, W1FocusMarker marker)
{
    focus_backing(frame, marker, 0);
    w1_draw_focus_marker(&army_sheet, frame, marker.x, marker.y, 0);
    focus_drawn = 1;
}

static void present_focus_move(void *context, W1FocusMarker from, W1FocusMarker to)
{
    W1GameBoard *board = context;
    if (focus_drawn) focus_backing(&board->frame, from, 1);
    draw_focus_sprite(&board->frame, to);
    w1_present_focus_step(board);
}

static void draw_board(W1GameBoard *board)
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
        w1_draw_vector_review_map(&board->frame, &army_sheet, &game.production, vector_review.city);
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
}

static int open_board_report(W1GameBoard *board, int report)
{
    if (!report_background) report_background = malloc(4*32*80);
    if (!report_background) return 0;
    copy_war_panel(board, 0);
    showing_scores = report;
    draw_board(board);
    return 1;
}

static void present_observed_move(void *context)
{
    W1GameBoard *board = context;
    if (board->present) {
        draw_board(board);
        board->present(board, board->display);
    }
}

static void w1_show_timed_map_message(W1GameBoard *board, const char *caption, int16_t ticks)
{
    if (caption) {
        w1_draw_war_notice(&board->frame,&fantasy_font,&report_text,caption,1);
        board->present(board,board->display);
    }
    if (board->wait_message) board->wait_message(board,ticks);
}

static void present_battle_message(void *context, enum W1BattleMessage kind, int name_index)
{
    W1GameBoard *board = context;
    char caption[64];
    if (!board->present || !have_battle_text || !have_report_text || !fantasy_font.height) return;
    if (!w1_format_battle_message(caption,&game,advice_names.factions,battle_suffixes,kind,name_index)) return;
    /* The attack already set the target viewport. Slide from the displayed marker. */
    if (kind == W1_DEFENDER_ATTACKED)
        w1_center_board_focus(&game.view, &focus_marker, game.view.x, game.view.y, present_focus_move, board);
    draw_board(board);
    w1_show_timed_map_message(board,caption,30);
}

enum { COMBAT_LEFT = 48, COMBAT_TOP = 32, COMBAT_WIDTH = 272, COMBAT_HEIGHT = 106,
       COMBAT_ICON_X = COMBAT_LEFT + 8, COMBAT_ICON_Y = COMBAT_TOP + 18, COMBAT_INK = 3 };

static void battle_sound(void *context)
{
    (void)context;
    menu_alert = 1;
}

static void battle_wait(void *context, int16_t ticks)
{
    W1GameBoard *board = context;
    board->wait_message(board, ticks);
}

static void w1_flash_battle_casualty(void *context, W1BattlePoint point)
{
    W1GameBoard *board = context;
    unsigned x = COMBAT_ICON_X + point.x, y = COMBAT_ICON_Y + point.y;
    w1_draw_battle_flash(&board->frame, &army_sheet, x, y);
    board->present(board, board->display);
    battle_wait(board, 5);
    w1_fill_rectangle(&board->frame, x, y, 32, 14, COMBAT_INK);
    board->present(board, board->display);
}

static void w1_draw_battle_formations(W1GameBoard *board, const W1Battlefield *battle,
                                      int defenders, int neutral)
{
    draw_board(board);
    w1_fill_rectangle(&board->frame, COMBAT_LEFT, COMBAT_TOP, COMBAT_WIDTH, COMBAT_HEIGHT, COMBAT_INK);
    w1_draw_beveled_frame(&board->frame, COMBAT_LEFT, COMBAT_TOP, COMBAT_WIDTH, COMBAT_HEIGHT, 15, 8);
    w1_draw_board_text(&board->frame, &font_sheet, 0, COMBAT_ICON_X/8, COMBAT_TOP+3, "Battle", 6);
    for (int i = 0; i < defenders; ++i) {
        W1BattlePoint point = w1_battle_formation_point(0, defenders, i);
        int type = neutral ? 2 : battle->defenders[i]->type;
        int side = neutral ? 8 : battle->defenders[i]->owner;
        w1_draw_report_army_icon(&board->frame, &army_sheet, side, type,
                                 COMBAT_ICON_X+point.x, COMBAT_ICON_Y+point.y, 0);
    }
    for (int i = 0; i < battle->attack_count; ++i) {
        W1BattlePoint point = w1_battle_formation_point(1, battle->attack_count, i);
        const W1Army *unit = battle->attackers[i];
        w1_draw_report_army_icon(&board->frame, &army_sheet, unit->owner, unit->type,
                                 COMBAT_ICON_X+point.x, COMBAT_ICON_Y+point.y, 0);
    }
}

static void present_combat(void *context, const W1Battlefield *battle, int won)
{
    W1GameBoard *board = context;
    if (!board->present || !board->wait_message || !font_sheet.height) return;
    const W1BattleAnimation animation = {battle_sound, battle_wait, w1_flash_battle_casualty};
    int neutral = battle->defending_side == 15;
    int defenders = neutral ? game.production.cities[battle->city].defense : battle->defend_count;
    w1_draw_battle_formations(board, battle, defenders, neutral);
    board->present(board, board->display);
    w1_animate_battle_casualties(&battle->casualties, battle->attack_count, defenders,
                                neutral ? won : -1, sound_enabled, &animation, board);
}

static void open_board_orders(W1GameBoard *board)
{
    w1_open_player_orders(&orders, active_edition, &game, &player_rules, &random_state);
    orders.present_combat = present_combat;
    orders.display = board;
}

static int map_coordinate(int value, int limit)
{
    return value < 0 ? 0 : value >= limit ? limit - 1 : value;
}

static void sync_keyboard_focus(W1GameBoard *board)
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

static void after_order(W1GameBoard *board)
{
    cursor_phase = 0;
    /* Human orders update the viewport and can move its focus along the
     * route. Reapply the board redraw's original nine-by-eight clipping. */
    w1_center_board(board, game.view.x, game.view.y);
}

int w1_board_prompt_active(void)
{
    if (front_end.stage) return 1;
    return font_sheet.height && (turns.phase != W1_TURN_HUMAN || w1_board_menu_active());
}

int w1_board_menu_active(void)
{
    return w1_board_uses_dialog_focus() || disband != W1_DISBAND_IDLE || showing_heroes || showing_stack || showing_scores || war_notices.index<war_notices.count || watching_computers() || city_orders.mode != W1_CITY_CLOSED || item_menu != W1_ITEMS_CLOSED ||
           construction.action != W1_NO_CONSTRUCTION || showing_search_items || showing_library || ruin_choice_active() ||
           advice.mode != W1_ADVICE_CLOSED;
}

static void next_owned_city(int step)
{
    int index = highlighted_city;
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        index = (index + step + W1_CITY_COUNT) % W1_CITY_COUNT;
        if (game.production.cities[index].owner == game.production.player) {
            highlighted_city = index;
            return;
        }
    }
    highlighted_city = -1;
}

static int choose_city_at(int x, int y, int tactical_click)
{
    board_feedback = NULL;
    int16_t city = w1_owned_city_on_tile(&game.production, x, y);
    if (city < 0) {
        if (tactical_click && city_orders.mode == W1_PICK_CITY) {
            w1_close_city_orders(&city_orders);
            orders.blocked_move_alert = 1;
        }
        return 1;
    }
    highlighted_city = city;
    if (city_orders.mode == W1_PICK_CITY) {
        city_review_focus = W1_CITY_REVIEW_BUILD;
        return w1_open_city_orders(&city_orders, &game.production, city);
    }
    int origin = city_orders.city;
    enum W1CityOrderResult result = w1_send_selected_city_unit(&city_orders, active_edition, &game, x, y);
    switch (result) {
    case W1_CITY_ORDER_PLACED:
        if (have_city_text) {
            snprintf(city_result, sizeof city_result, "%s%.20s%s%.20s%s", city_text.transfer[0],
                     game.production.cities[origin].name, city_text.transfer[1],
                     game.production.cities[city].name, city_text.transfer[2]);
            board_feedback = city_result;
        }
        break;
    case W1_CITY_SAME_DESTINATION: board_feedback = "Choose a different city."; break;
    case W1_CITY_VECTOR_LIMIT: board_feedback = "Four cities are already sending units here."; break;
    case W1_CITY_TOO_EXPENSIVE: board_feedback = have_city_text ? city_text.gold : production_dialog.insufficient_gold; break;
    case W1_CITY_INVALID_VECTOR: board_feedback = "This unit slot cannot send production."; break;
    default: break;
    }
    return 1;
}

static int construction_key(W1GameBoard *board, unsigned key)
{
    if (key >= 'A' && key <= 'Z') key += 'a' - 'A';
    if (construction.action != W1_NO_CONSTRUCTION) {
        if (key == 'y') {
            if (construction.action == W1_RAZE_CITY || construction.action == W1_RAZE_TOWER)
                w1_raze_fortification(&construction, active_edition, &game);
            else w1_build_fortification(&construction, &game);
        } else if (key == 'n' || key == 27) construction.action = W1_NO_CONSTRUCTION;
        else return 0;
        board_feedback = NULL;
    } else {
        enum W1ConstructionRequest result = key == 'b' ?
            w1_offer_construction(&construction, &game, orders.selection.leader, player_rules.terrain, city_rules.defense_price) :
            w1_offer_razing(&construction, active_edition, &game, orders.selection.leader, player_rules.terrain);
        switch (result) {
        case W1_CONSTRUCTION_READY: board_feedback = NULL; break;
        case W1_SELECT_ARMY: board_feedback = "Select an army first."; break;
        case W1_FOREIGN_SITE: board_feedback = "This site belongs to another side."; break;
        case W1_TOWERS_REQUIRE_PLAINS: board_feedback = "Towers require plain terrain."; break;
        case W1_ONLY_RAZE_CITY_OR_TOWER: board_feedback = "Choose a city or a tower."; break;
        case W1_MAX_DEFENSE: board_feedback = "This city already has the strongest defences."; break;
        case W1_CONSTRUCTION_TOO_EXPENSIVE: board_feedback = "Your treasury cannot cover this order."; break;
        case W1_DEMO_RAZE_DISABLED: board_feedback = "Razing is unavailable in the demo."; break;
        }
    }
    draw_board(board);
    return 1;
}

static int hero_item_key(W1GameBoard *board, unsigned key)
{
    int count = game.inventory.list.count;
    if (key >= 'A' && key <= 'Z') key += 'a' - 'A';
    if (key == 'i' || key == 'g' || key == 'd') {
        W1HeroItemMenu request = key == 'i' ? W1_ITEMS_INSPECT : key == 'g' ? W1_ITEMS_PICK_UP : W1_ITEMS_DROP;
        if (!w1_open_hero_item_menu(&game.inventory, &item_menu, request, armies,
                                    game.production.high_water, orders.selection.leader, orders.hero))
            board_feedback = "Select a hero first.";
        else {
            highlighted_item = game.inventory.list.count ? 0 : -1;
            board_feedback = NULL;
        }
    } else if (key == 'x' || key == 27) {
        item_menu = W1_ITEMS_CLOSED;
    } else if (key == '[' || key == ']') {
        if (count) highlighted_item = (highlighted_item + count + (key == ']' ? 1 : -1)) % count;
    } else if (key == 13) {
        if (count)
            w1_choose_hero_item(&game.inventory, &item_menu, highlighted_item, armies,
                                game.production.high_water, orders.hero);
        else item_menu = W1_ITEMS_CLOSED;
    } else return 0;
    draw_board(board);
    return 1;
}

static int choosing_city_on_map(void)
{
    return city_orders.mode == W1_PICK_CITY || city_orders.mode == W1_PICK_VECTOR;
}

static int page_tactical_view(W1GameBoard *board, unsigned key)
{
    W1MapPage direction;
    switch (key) {
    case 0x147: direction = W1_PAGE_LEFT; break;  /* Home */
    case 0x149: direction = W1_PAGE_UP; break;    /* Page Up */
    case 0x14f: direction = W1_PAGE_RIGHT; break; /* End */
    case 0x151: direction = W1_PAGE_DOWN; break;  /* Page Down */
    default: return 0;
    }
    if (orders.selection.leader) return 0;
    w1_page_map(&game.view, direction);
    after_order(board);
    return 1;
}

static int city_key(W1GameBoard *board, unsigned key)
{
    int controls = city_review_controls_active();
    if (controls) {
        if (key == 9 || key == 0x14d || key == 0x10f || key == 0x14b ||
            key == 0x148 || key == 0x150) {
            if ((key == 9 || key == 0x14d) && city_review_focus < W1_CITY_REVIEW_EXIT) {
                ++city_review_focus;
                draw_board(board);
            } else if ((key == 0x10f || key == 0x14b) && city_review_focus > W1_CITY_REVIEW_BUILD) {
                --city_review_focus;
                draw_board(board);
            } else orders.blocked_move_alert = 1;
            return 1;
        }
        /* Bracket cycling also offers Enter on the highlighted destination. */
        if (key == 13 && !(city_orders.mode == W1_PICK_VECTOR &&
                           city_review_focus == W1_CITY_REVIEW_SEND &&
                           highlighted_city >= 0 && highlighted_city != city_orders.city)) {
            static const char shortcuts[] = "bvsx";
            if ((city_review_focus <= W1_CITY_REVIEW_SEND && city_orders.slot < 0) ||
                (city_review_focus == W1_CITY_REVIEW_SEND &&
                 (city_orders.mode == W1_PICK_VECTOR ||
                  city_orders.types[city_orders.slot] == W1_PORT_UNIT ||
                  game.city_counts[game.production.player] == 1))) {
                orders.blocked_move_alert = 1;
                return 1;
            }
            key = shortcuts[city_review_focus];
        }
    }
    if (city_orders.mode == W1_CITY_UNIT_INFO) {
        if (key != 13 && key != 27 && key != 'o' && key != 'O') return 0;
        w1_release_picture(&city_unit_art);
        city_orders.mode = W1_REVIEW_CITY;
    } else if (key == 'x' || key == 'X' || key == 27) {
        w1_close_city_orders(&city_orders);
        board_feedback = NULL;
    } else if ((city_orders.mode == W1_REVIEW_CITY && key >= '1' && key <= '6') ||
               (city_orders.mode != W1_PICK_CITY && key >= 0x13f && key <= 0x142)) {
        int slot = (int)(key >= 0x13f ? key-0x13f : key-'1');
        if (!w1_choose_city_unit(&city_orders, slot)) return 0;
        if (city_orders.mode == W1_CITY_UNIT_INFO && city_picture_path) {
            /* Other modal reports are closed. Reclaim their saved panel for the portrait. */
            free(report_background);
            report_background = NULL;
            w1_load_city_unit_art(&city_unit_art, active_edition, city_picture_path, city_orders.types[slot]);
        }
        board_feedback = NULL;
    } else if (controls && (key == 'b' || key == 'B')) {
        enum W1CityOrderResult result = w1_build_selected_city_unit(&city_orders, active_edition, &game);
        board_feedback = NULL;
        if (result == W1_CITY_TOO_EXPENSIVE)
            board_feedback = have_city_text ? city_text.gold : production_dialog.insufficient_gold;
        if (result == W1_CITY_NO_CHANGE) board_feedback = "Choose a unit first.";
    } else if (controls && (key == 'v' || key == 'V')) {
        board_feedback = NULL;
        if (city_orders.mode == W1_PICK_VECTOR) orders.blocked_move_alert = 1;
        else if (!w1_choose_city_vector(&city_orders, &game))
            board_feedback = "Sending requires a non-naval unit and at least two owned cities.";
        else {
            city_review_focus = W1_CITY_REVIEW_SEND;
            highlighted_city = city_orders.city;
        }
    } else if (controls && (key == 's' || key == 'S')) {
        w1_stop_city_order(&city_orders, &game.production);
        board_feedback = NULL;
    } else if (choosing_city_on_map()) {
        if (key == '[' || key == ']') {
            next_owned_city(key == '[' ? -1 : 1);
            board_feedback = NULL;
        } else if (key == 0x143 || key == '+') {
            choose_city_at(game.view.x, game.view.y, 0);
        } else if (page_tactical_view(board, key)) {
            return 1;
        } else if (key >= '1' && key <= '9' && key != '5') {
            static const uint8_t keypad[] = {5, 4, 3, 6, 8, 2, 7, 0, 1};
            w1_board_direction(board, keypad[key - '1']);
            return 1;
        } else if (key == 13 && highlighted_city >= 0) {
            W1ProductionCity *city = &game.production.cities[highlighted_city];
            choose_city_at(city->x, city->y, 0);
        } else return 0;
    } else return 0;
    draw_board(board);
    return 1;
}

static void run_computer_sides(int watching)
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

static void redraw_handoff(W1GameBoard *board)
{
    collect_war_notices(board);
    int side = game.production.player;
    if ((unsigned)side < 8 && game.diplomacy.human[side] == 1 &&
        (side != cycle_side || game.turn != cycle_turn)) {
        w1_set_cycle_origin(&cycle, (int16_t)side);
        cycle_side = side;
        cycle_turn = game.turn;
    }
    if (turns.phase != W1_TURN_SURRENDER) {
        open_board_orders(board);
        cursor_phase = 0;
    }
    sync_keyboard_focus(board);
    draw_board(board);
}

static int front_end_action(W1GameBoard *board, enum W1FrontEndAction action);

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

static int w1_search_selected_tile(void)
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
            w1_enter_hero_ruin(&orders,search.site,march_rules.guardian_strength,turns.heroes->templates,&ruin);
            describe_ruin();
        }
        break;
    }
    return result != W1_SEARCH_NO_ARMY && result != W1_SEARCH_EXHAUSTED;
}

static void show_tile_info(W1GameBoard *board, int x, int y)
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

static int open_campaign_picker(W1GameBoard *board, int saving, int original_shortcut);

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
        } else draw_board(board);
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
    w1_center_board_focus(&game.view, &focus_marker, x, y, present_focus_move, board);
    sync_keyboard_focus(board);
    draw_board(board);
    return 1;
}

int w1_board_click(W1GameBoard *board, int pixel_x, int pixel_y,
                   unsigned buttons, int alt_down, int inspect)
{
    if (front_end.stage)
        return front_end_action(board, w1_front_end_click(&front_end, &board->frame, &font_sheet,
                                                          pixel_x, pixel_y));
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
            w1_pick_report_hero(&orders, &hero_report, (pixel_x-411)/2, pixel_y-7)) {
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
    if (watching_computers()) {
        if (turns.phase==W1_TURN_OBSERVER_CONFIRM && have_notice_text) return w1_board_answer(board,13);
        if (pixel_y >= 188 && pixel_y < 199) {
            int confirming = turns.phase == W1_TURN_OBSERVER_CONFIRM;
            if (pixel_x >= 8 && pixel_x < 152) return w1_board_answer(board, confirming ? 27 : 13);
            if (pixel_x >= 160 && pixel_x < 312) return w1_board_answer(board, confirming ? 13 : 27);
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
        int16_t x, y;
        w1_city_order_pointer_tile(&orders, pixel_x, pixel_y, &x, &y);
        choose_city_at(x, y, 1);
        draw_board(board);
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
        if (w1_inspect_player_pixel(&orders, pixel_x, pixel_y, inspect, &x, &y)) {
            show_tile_info(board, x, y);
            return 1;
        }
        board->pick.alt_down = (int16_t)alt_down;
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

struct W1SlotPicker {
    W1SaveSlot slots[W1_SAVE_SLOT_COUNT];
    W1SaveControls controls;
    W1Rectangle client;
    int accepted, saving, editing, write_failed, campaign, original_shortcut;
    FILE *previous;
    uint8_t *background;
    W1TextEditor editor;

};

static int campaign_picker_open(const W1GameBoard *board)
{
    return board->picker && board->picker->campaign;
}

static void paint_picker(W1GameBoard *board)
{
    W1SlotPicker *picker = board->picker;
    W1Rectangle *client = &picker->client;
    if (fantasy_font.height) {
        w1_draw_save_button(&board->frame, &fantasy_font, report_text.glyph_width, 32, 1, 1, client->x, client->y);
        w1_draw_save_button(&board->frame, &fantasy_font, report_text.glyph_width, picker->saving ? 33 : 34,
                            picker->controls.selected >= 0, 1, client->x, client->y);
        for (unsigned i = 0; i < W1_SAVE_SLOT_COUNT; ++i)
            w1_draw_save_button(&board->frame, &fantasy_font, report_text.glyph_width, 36 + i,
                                picker->controls.enabled_rows & (1u << i), 1, client->x, client->y);
    }
    w1_draw_save_slot_rows(&board->frame, &font_sheet, picker->slots, picker->controls.selected,
                           1, client->x, client->y);
    if (picker->campaign) {
        const char *message = picker->write_failed ? (picker->saving ? "Save failed" : "Load failed") :
                              picker->editing ? "Name: type, then Enter" :
                              picker->saving ? "Choose slot, then Save" : "Choose slot, then Load";
        w1_draw_label_field(&board->frame, &font_sheet, 0, client->x + 98, client->y + 7, message, 207, 3);
        if (picker->editing) {
            int index = picker->controls.selected;
            unsigned x = client->x + (index < 4 ? 70 : 261), y = client->y + 28 + 20 * (index % 4);
            for (unsigned i = 0; i < 15; ++i) {
                char glyph[2] = {0};
                glyph[0] = picker->editor.text[i] ? picker->editor.text[i] : ' ';
                w1_draw_label_field(&board->frame, &font_sheet, i == picker->editor.cursor ? 0 : 1,
                                    x + 8*i, y, glyph, 9, 3);
            }
        }
    }
}

/* Save just the bytes touched by the dialog. A second 640x200 framebuffer
 * exhausts conventional memory while the DOS board and its artwork are live. */
static int transfer_picker_background(W1GameBoard *board, W1SlotPicker *picker, int restore)
{
    const W1Rectangle *r = &picker->client;
    unsigned first = (r->x - 14) / 8;
    unsigned bytes = (r->x + r->width + 14 + 7) / 8 - first;
    if (!restore) {
        picker->background = malloc(4u * bytes * (r->height + 14));
        if (!picker->background && !(picker->previous = tmpfile())) return 0;
    }
    uint8_t *cursor = picker->background;
    for (int p = 0; p < 4; ++p) {
        for (int y = r->y - 7; y < r->y + r->height + 7; ++y) {
            uint8_t *row = board->frame.planes[p] + y * board->frame.stride + first;
            if (cursor) {
                if (restore) memcpy(row, cursor, bytes);
                else memcpy(cursor, row, bytes);
                cursor += bytes;
                continue;
            }
            size_t count = restore ? fread(row, 1, bytes, picker->previous) :
                                     fwrite(row, 1, bytes, picker->previous);
            if (count != bytes) return 0;
        }
    }
    return 1;
}

static void close_save_picker(W1GameBoard *board)
{
    W1SlotPicker *picker = board->picker;
    if (!transfer_picker_background(board, picker, 1)) draw_board(board);
    if (picker->previous) fclose(picker->previous);
    free(picker->background);
    board->picker = NULL;
    free(picker);
}

int w1_picker_is_saving(const W1GameBoard *board)
{
    return board->picker && board->picker->saving;
}

static int open_campaign_picker(W1GameBoard *board, int saving, int original_shortcut)
{
    /* A negative shortcut is Load from the setup screen, before the first turn opens. */
    if (!font_sheet.height || (original_shortcut >= 0 &&
        (turns.phase != W1_TURN_HUMAN || w1_board_menu_active()))) return 0;
    W1SlotPicker *picker = calloc(1, sizeof *picker);
    if (!picker) return 0;
    w1_position_dialog(&picker->client, 640, 200, 402, 100, 0);
    if (!transfer_picker_background(board, picker, 0) ||
        (picker->previous && fseek(picker->previous, 0L, SEEK_SET))) {
        if (picker->previous) fclose(picker->previous);
        free(picker->background);
        free(picker);
        return 0;
    }
    board->picker = picker;
    picker->campaign = 1;
    picker->saving = saving;
    picker->original_shortcut = original_shortcut;
    picker->controls.selected = -1;
    w1_scan_saved_game_slots(active_edition, picker->slots);
    w1_refresh_save_controls(&picker->controls, active_edition, saving, picker->slots);
    w1_draw_dialog_border(&board->frame, &picker->client, 1);
    w1_fill_rectangle(&board->frame, picker->client.x, picker->client.y, 402, 100, 3);
    paint_picker(board);
    return 1;
}

static void pick_slot(W1GameBoard *board, int index)
{
    W1SlotPicker *picker = board->picker;
    if (!(picker->controls.enabled_rows & (1u << index))) return;
    if (picker->saving) {
        picker->controls.selected = index;
        picker->editing = 1;
        memset(&picker->editor, 0, sizeof picker->editor);
        picker->write_failed = 0;
        const char *label = picker->slots[index].occupied ? picker->slots[index].label : "Warlords game";
        size_t length = strlen(label);
        memcpy(picker->editor.text, label, length < 15 ? length : 15);
        paint_picker(board);
    } else if (!picker->campaign && picker->controls.selected == index) {
        picker->accepted = 1;
        board->finished = 1;
    } else {
        picker->controls.selected = index;
        paint_picker(board);
    }
}

static void reset_campaign_turn(W1GameBoard *board, const W1HeroRules *heroes, W1HumanProduction *production)
{
    memset(&war_notices, 0, sizeof war_notices);
    cycle.x = cycle.y = 0;
    cycle_side = game.production.player;
    cycle_turn = game.turn;
    open_board_orders(board);
    w1_open_turns(&turns, active_edition, &game, heroes, &random_state);
    turns.production = production;
    if (have_computer_rules) w1_open_computer_context(&computer_context, &computer_rules, &player_rules);
    memset(&city_supply, 0, sizeof city_supply);
    memset(&march_state, 0, sizeof march_state);
    march_state.observe_all = 1;
    march_state.present_move = present_observed_move;
    march_state.display = board;
    march_state.present_message = present_battle_message;
    march_state.initial_ally_city = march_state.last_followup_city = march_state.march.last_city = -1;
}

void w1_picker_key(W1GameBoard *board, unsigned key)
{
    W1SlotPicker *picker = board->picker;
    int index = picker->controls.selected;
    if (picker->saving && picker->editing) {
        unsigned exit_key = w1_edit_board_text(&picker->editor, 15, key);
        if (picker->editor.alert) orders.blocked_move_alert = 1;
        if (exit_key) {
            if (exit_key == 13) {
                const char *text = picker->editor.text;
                memcpy(picker->slots[index].label, text, strlen(text) + 1);
            } else if (!picker->slots[index].occupied) {
                picker->controls.selected = -1;
            }
            picker->editing = 0;
        }
        paint_picker(board);
        return;
    }
    if (picker->original_shortcut > 0 && key == 27) return;
    if (picker->campaign && (key == 27 || key == 'c' || key == 'C')) {
        close_save_picker(board);
        return;
    }
    if (picker->campaign && !picker->saving && key == 13 && index >= 0) {
        if (w1_load_campaign_slot(index, active_edition, &game) != W1_SAVE_OK) {
            picker->write_failed = 1;
            paint_picker(board);
            return;
        }
        close_save_picker(board);
        reset_campaign_turn(board, turns.heroes, turns.production);
        board_feedback = NULL;
        cursor_phase = 0;
        if (game.view.left < 0 || game.view.top < 0 || game.view.right >= W1_MAP_WIDTH ||
            game.view.bottom >= W1_MAP_HEIGHT || game.view.right - game.view.left != 8 ||
            game.view.bottom - game.view.top != 7) {
            w1_center_on_capital(board);
        } else {
            sync_keyboard_focus(board);
            draw_board(board);
        }
        return;
    }
    if (picker->saving && key == 13 && index >= 0) {
        char previous[16];
        memcpy(previous, game.name, sizeof previous);
        memcpy(game.name, picker->slots[index].label, sizeof game.name);
        if (w1_write_save_slot(index, active_edition, &game)) {
            close_save_picker(board);
        } else {
            memcpy(game.name, previous, sizeof previous);
            picker->write_failed = 1;
            paint_picker(board);
        }
        return;
    }
    if (key == 27) board->finished = 1;
    else if (key >= '1' && key <= '8') pick_slot(board, key - '1');
    else if (key == 13 && board->picker->controls.selected >= 0)
        pick_slot(board, board->picker->controls.selected);
}

void w1_picker_click(W1GameBoard *board, int x, int y)
{
    W1Rectangle *client = &board->picker->client;
    x -= client->x;
    y -= client->y;
    if (board->picker->editing) return;
    if (fantasy_font.height) {
        for (unsigned id = 32; id <= 43; ++id) {
            if (id == (board->picker->saving ? 34 : 33) || id == 35) continue;
            W1Rectangle r = w1_save_button_bounds(id, report_text.glyph_width);
            if (x < r.x || x >= r.x + r.width || y < r.y || y >= r.y + r.height) continue;
            if (id == 32) w1_picker_key(board, board->picker->campaign ? 'c' : 27);
            else if (id == 33 || id == 34) w1_picker_key(board, 13);
            else pick_slot(board, id - 36);
            return;
        }
    }
    for (int i = 0; i < W1_SAVE_SLOT_COUNT; ++i) {
        int left = i < 4 ? 67 : 258;
        int top = 26 + 20 * (i % 4);
        if (x >= left && x < left + 125 && y >= top && y < top + 11) {
            pick_slot(board, i);
            return;
        }
    }
}

static const char *open_slot_picker(W1GameBoard *board, W1Edition edition, const char *pictures,
                                    const W1PaletteTables *palettes)
{
    W1SlotPicker picker = {0};
    picker.controls.selected = -1;
    w1_scan_saved_game_slots(edition, picker.slots);
    w1_refresh_save_controls(&picker.controls, edition, 0, picker.slots);
    if (!load_sheet(&board->frame, edition, pictures, "MAIN") || board->frame.width != 640 ||
        board->frame.height != 200 || !load_sheet(&font_sheet, edition, pictures, "FONTS") ||
        font_sheet.width != 256 || font_sheet.height < 120) {
        w1_release_picture(&font_sheet);
        w1_release_picture(&board->frame);
        return NULL;
    }
    board->picker = &picker;
    w1_position_dialog(&picker.client, 640, 200, 402, 100, 0);
    w1_draw_dialog_border(&board->frame, &picker.client, 1);
    w1_fill_rectangle(&board->frame, picker.client.x, picker.client.y, 402, 100, 3);
    if (have_report_text && read_sheet(&fantasy_font, edition, pictures, "FANT", 0) &&
        (fantasy_font.width != 256 || fantasy_font.height != 54))
        w1_release_picture(&fantasy_font);
    if (!fantasy_font.height)
        w1_draw_label_field(&board->frame, &font_sheet, 0, picker.client.x + 8, picker.client.y + 7,
                        picker.controls.enabled_rows ? "Select slot 1-8. Enter to load. Esc to cancel."
                                                    : "No compatible saves. Esc to cancel.", 385, 3);
    paint_picker(board);
    w1_apply_game_palette(palettes, 0, 1, remember_color, board);
    int shown = w1_run_board_window(board);
    board->picker = NULL;
    board->finished = shown && !picker.accepted;
    board->present = NULL;
    board->display = NULL;
    board->wait_message = NULL;
    w1_release_picture(&font_sheet);
    w1_release_picture(&board->frame);
    w1_release_picture(&fantasy_font);
    return shown && picker.accepted ? w1_save_slot_filename(picker.controls.selected) : NULL;
}

static const char *choose_saved_game(W1Edition edition)
{
    W1SaveSlot slots[W1_SAVE_SLOT_COUNT] = {0};
    char line[32];
    W1SaveControls controls = {-1};
#ifdef __DOS__
    /* The board reads the remaining DOS input directly through getch(). */
    setvbuf(stdin, NULL, _IONBF, 0);
#endif
    w1_scan_saved_game_slots(edition, slots);
    w1_refresh_save_controls(&controls, edition, 0, slots);
    for (unsigned i = 0; i < W1_SAVE_SLOT_COUNT; ++i) {
        printf("%u. %s%s\n", i + 1, slots[i].label,
               slots[i].occupied && !slots[i].compatible ? " (incompatible)" : "");
    }
    while (controls.enabled_rows) {
        fputs("Load slot (1-8, Enter to cancel): ", stdout);
        fflush(stdout);
        if (!fgets(line, sizeof line, stdin) || line[0] == '\n')
            break;
        if (line[0] >= '1' && line[0] <= '8' && line[1] == '\n' &&
            (controls.enabled_rows & (1u << (line[0] - '1'))))
            return w1_save_slot_filename((unsigned)(line[0] - '1'));
    }
    return NULL;
}

static W1HeroRules hero_rules;
static W1PaletteTables palettes;
static int finish_opening(W1GameBoard *board, W1Edition edition, const char *pictures,
                          int have_reports, uint16_t session_seed, int reseed);
static int open_front_end(W1GameBoard *board, W1Edition edition, const char *pictures,
                          W1ScenarioSetup *setup, int have_reports, uint16_t seed);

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
    sound_enabled = 1;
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

static int finish_opening(W1GameBoard *board, W1Edition edition, const char *pictures,
                          int have_reports, uint16_t session_seed, int reseed)
{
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

static int open_front_end(W1GameBoard *board, W1Edition edition, const char *pictures,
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
    if (pending.edition == W1_DEMO_102) {
        for (int i = 0; i < 8; ++i) {
            game.diplomacy.human[i] = i == 4;
            game.difficulty[i] = 3;
        }
        game.difficulty[0] = game.difficulty[3] = 1;
        game.difficulty[1] = 0;
    }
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
    if (action == W1_FRONT_END_LOAD) open_campaign_picker(board, 0, -1);
    return 1;
}

static int front_end_action(W1GameBoard *board, enum W1FrontEndAction action)
{
    if (action == W1_FRONT_END_SHOW_SETUP) {
        w1_apply_game_palette(&palettes, 0, 1, remember_color, board);
        return 1;
    }
    if (action != W1_FRONT_END_START && action != W1_FRONT_END_LOAD) return action != W1_FRONT_END_NONE;
    w1_front_end_draw_leaving(&front_end, &board->frame, &font_sheet, action);
    if (board->present) board->present(board, board->display);
    /* The drumroll plays while the original loads the board pictures and the map. */
    if (action == W1_FRONT_END_START && board->wait_message && front_end.setup.height)
        board->wait_message(board, 36);
    return start_campaign(board, action);
}
