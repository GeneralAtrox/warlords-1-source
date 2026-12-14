#ifndef WARLORDS1_BOARD_INTERNAL_H
#define WARLORDS1_BOARD_INTERNAL_H

/* What the board files share: the game board is split across several source files. */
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
#include "battle_backdrop.h"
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

enum { MENU_Y = 10 };

enum W1QuitChoice { W1_QUIT_CLOSED, W1_QUIT_EXIT, W1_QUIT_CANCEL };

enum W1CityReviewControl {
    W1_CITY_REVIEW_BUILD, W1_CITY_REVIEW_SEND, W1_CITY_REVIEW_STOP, W1_CITY_REVIEW_EXIT
};

enum { W1_NO_CHART, W1_WINNING_CHART, W1_GOLD_CHART, W1_CITIES_CHART, W1_ARMIES_CHART,
       W1_PRODUCTION_CHART, W1_HATREDS_REPORT, W1_FIND_HEROES, W1_ARMY_INFO_REPORT, W1_SPECIAL_LOCATIONS };

struct W1SlotPicker {
    W1SaveSlot slots[W1_SAVE_SLOT_COUNT];
    W1SaveControls controls;
    W1Rectangle client;
    int accepted, saving, editing, write_failed, campaign, original_shortcut;
    FILE *previous;
    uint8_t *background;
    W1TextEditor editor;

};

struct W1CityText { char gold[64], transfer[3][40]; };

/* Shared board state; each is defined once in board_state.c. */
extern W1SavedGame game;
extern W1Army armies[W1_ARMY_SLOTS];
extern uint16_t tiles[W1_MAP_WIDTH * W1_MAP_HEIGHT];
extern W1Picture scenery, army_sheet, cursor_sheet, font_sheet;
extern W1PlayerRules player_rules;
extern W1PlayerOrders orders;
extern int16_t sound_enabled;
extern int menu_alert;
extern W1VectorReview vector_review;
extern W1FrontEnd front_end;
extern W1ArmyCycle cycle;
extern W1StackReport stack_report;
extern int showing_stack, showing_heroes;
extern W1FactionOptions faction_options;
extern const W1BoardMenu board_menus[];
extern W1Picture menu_background, menu_bar_background;
extern int dragging_menu;
extern int menu_heading, menu_row, last_menu_heading, last_menu_row;
extern enum W1QuitChoice quit_choice;
extern int showing_about;
extern int have_about_text;
extern char about_lines[11][48];
extern W1Rectangle about_cancel;
extern W1HeroReport hero_report;
extern W1Picture minimap;
extern W1FocusMarker focus_marker;
extern int focus_drawn;
extern W1Disband disband;
extern W1TileLabels tile_labels;
extern W1FocusAction keyboard_focus;
extern char tile_heading[79], tile_detail[79];
extern int have_tile_labels;
extern int cycle_side, cycle_turn;
extern W1TurnController turns;
extern W1ProductionText production_text;
extern W1HumanProduction production_dialog;
extern W1CityOrders city_orders;
extern enum W1CityReviewControl city_review_focus;
extern W1Picture city_unit_art;
extern char *city_picture_path;
extern W1ConstructionOrder construction;
extern int highlighted_city;
extern W1HeroItemMenu item_menu;
extern int highlighted_item;
extern int showing_search_items;
extern W1RuinEncounter ruin;
extern W1LibraryText library_text;
extern int have_library_text, showing_library;
extern char library_clue[96];
extern W1SeerAdvice advice;
extern W1AdviceNames advice_names;
extern char search_message[79];
extern const char *board_feedback;
extern int showing_scores, have_report_text;
extern W1Picture fantasy_font;
extern W1WarReportText report_text;
extern W1WarNoticeText notice_text;
extern char battle_suffixes[4][40];
extern int have_battle_text;
extern W1WarNotices war_notices;
extern int have_notice_text;
extern unsigned notice_ticks;
extern uint8_t *report_background;
extern struct W1CityText city_text;
extern int have_city_text;
extern W1ComputerRules computer_rules;
extern W1ComputerContext computer_context;
extern int have_computer_rules;
extern W1MarchRules march_rules;
extern W1MarchState march_state;
extern int have_march_rules;
extern W1CityStrategyRules city_rules;
extern W1Reinforcements city_supply;
extern int have_city_rules;
extern W1OffensiveRules offensive_rules;
extern int have_offensive_rules;
extern W1TextEditor hero_editor;
extern int editing_hero;
extern uint32_t random_state;
extern W1Edition active_edition;
extern int allow_orders;
extern unsigned cursor_phase;
extern W1PaletteTables palettes;

/* Board functions shared between the board files. */
/* board_state.c */
char *sheet_path(W1Edition edition, const char *folder, const char *name);
int read_sheet(W1Picture *picture, W1Edition edition, const char *folder, const char *name, int required);
int load_sheet(W1Picture *picture, W1Edition edition, const char *folder, const char *name);
void put_picture(const W1Picture *source, W1Picture *frame, int x, int y);
void remember_color(void *context, unsigned index, W1VgaColor color);
void draw_selection(W1GameBoard *board);
void clear_order_list(W1GameBoard *board);
int city_review_controls_active(void);
/* board_menu.c */
void invert_menu_rectangle(W1Picture *frame, int x, int y, int width, int height, unsigned color);
void draw_board_menu(W1GameBoard *board);
int open_board_menu(W1GameBoard *board, int heading, int row);
void hide_board_menu(W1GameBoard *board);
int close_board_menu(W1GameBoard *board, int accept, int remember);
/* board_dialogs.c */
W1Rectangle quit_button(enum W1QuitChoice choice);
void draw_quit_dialog(W1GameBoard *board);
void draw_about_dialog(W1GameBoard *board);
void draw_stack_report(W1GameBoard *board);
void draw_hero_report(W1GameBoard *board);
void draw_hero_items(W1GameBoard *board);
void draw_city_orders(W1GameBoard *board);
void draw_vector_review(W1GameBoard *board);
void vector_review_click(int x, int y);
int ruin_choice_active(void);
void describe_ruin(void);
/* board_war.c */
int watching_computers(void);
int can_show_scores(void);
void copy_war_panel(W1GameBoard *board, int restore);
void collect_war_notices(W1GameBoard *board);
void play_notice_page_sound(void);
void begin_human_side_notice(W1GameBoard *board, int side);
void open_capital_review(void);
void draw_report_chart(W1GameBoard *board);
const char *war_result_message(void);
int open_board_report(W1GameBoard *board, int report);
void present_observed_move(void *context);
void present_battle_message(void *context, enum W1BattleMessage kind, int name_index);
void present_combat(void *context, const W1Battlefield *battle, int won);
void present_computer_combat(void *context, const W1Battlefield *battle, int won);
/* board_no_quarter.c */
void show_no_quarter(W1GameBoard *board);
/* board_pictures.c: the retail dialog pictures; each is skipped when its file is missing. */
int load_picts_file(W1Picture *picture, const char *name);
void paint_surrender_scroll(W1GameBoard *board);
void raze_site(W1GameBoard *board);
void show_battle_backdrop(W1GameBoard *board, const W1Battlefield *battle);
/* A war-notice page (1312:2016), or the status line when notices are unavailable. */
void post_board_notice(W1GameBoard *board, const char *text);
/* board_panel.c */
void draw_turn_panel(W1GameBoard *board);
/* board_draw.c */
void focus_backing(W1Picture *frame, W1FocusMarker marker, int restore);
void draw_focus_sprite(W1Picture *frame, W1FocusMarker marker);
void present_focus_move(void *context, W1FocusMarker from, W1FocusMarker to);
void draw_board(W1GameBoard *board);
void open_board_orders(W1GameBoard *board);
int map_coordinate(int value, int limit);
void sync_keyboard_focus(W1GameBoard *board);
void after_order(W1GameBoard *board);
/* board_keys.c */
void next_owned_city(int step);
int choose_city_at(int x, int y, int tactical_click);
int construction_key(W1GameBoard *board, unsigned key);
int hero_item_key(W1GameBoard *board, unsigned key);
int choosing_city_on_map(void);
int page_tactical_view(W1GameBoard *board, unsigned key);
int city_key(W1GameBoard *board, unsigned key);
/* board_computer.c */
void run_computer_sides(int watching);
int poll_computer_turn_keys(unsigned key);
int show_computer_turn_banner(W1GameBoard *board);
void answer_computer_stop(W1GameBoard *board, int stop);
void redraw_handoff(W1GameBoard *board);
int w1_search_selected_tile(void);
void show_tile_info(W1GameBoard *board, int x, int y);
/* save_picker.c */
int campaign_picker_open(const W1GameBoard *board);
void close_save_picker(W1GameBoard *board);
int open_campaign_picker(W1GameBoard *board, int saving, int original_shortcut);
void reset_campaign_turn(W1GameBoard *board, const W1HeroRules *heroes, W1HumanProduction *production);
const char *open_slot_picker(W1GameBoard *board, W1Edition edition, const char *pictures,
                             const W1PaletteTables *palettes);
const char *choose_saved_game(W1Edition edition);
/* board_open.c */
int finish_opening(W1GameBoard *board, W1Edition edition, const char *pictures,
                   int have_reports, uint16_t session_seed, int reseed);
/* board_front_end.c */
int open_front_end(W1GameBoard *board, W1Edition edition, const char *pictures,
                   W1ScenarioSetup *setup, int have_reports, uint16_t seed);
int front_end_action(W1GameBoard *board, enum W1FrontEndAction action);

#include "sampled_sound.h"
void board_play_sound(W1Sound sound);
void set_board_sound_folder(const char *pictures);
#endif
