/* War reports, notices, charts and the battle presentation. */
#include "board_internal.h"

enum { COMBAT_LEFT = 48, COMBAT_TOP = 32, COMBAT_WIDTH = 272, COMBAT_HEIGHT = 106,
       COMBAT_ICON_X = COMBAT_LEFT + 8, COMBAT_ICON_Y = COMBAT_TOP + 18, COMBAT_INK = 3 };

int watching_computers(void)
{
    return turns.ending.observe_computers &&
           (turns.phase == W1_TURN_COMPUTER || turns.phase == W1_TURN_OBSERVER_CONFIRM);
}

int can_show_scores(void)
{
    return font_sheet.height && war_notices.index>=war_notices.count && turns.phase != W1_TURN_OBSERVER_CONFIRM &&
           (turns.phase == W1_TURN_FINISHED || watching_computers() ||
                                 (turns.phase == W1_TURN_HUMAN && !w1_board_menu_active()));
}

void copy_war_panel(W1GameBoard *board, int restore)
{
    for (unsigned p=0;p<4;++p) {
        uint8_t *panel=board->frame.planes[p]+167*board->frame.stride;
        uint8_t *backup=report_background+p*32*80;
        if (restore) memcpy(panel,backup,32*80);
        else memcpy(backup,panel,32*80);
    }
}

/* 1b90:039C plays the horn just before the won-the-war pages, after any eliminations. */
static int horn_page = -1;

void play_notice_page_sound(void)
{
    if (horn_page == war_notices.index) {
        horn_page = -1;
        board_play_sound(W1_SOUND_HORN);
    }
}

void collect_war_notices(W1GameBoard *board)
{
    if (!have_notice_text || war_notices.index<war_notices.count ||
        (!turns.ending.eliminated && !turns.ending.show_demo_limit && !turns.ending.round_notice)) return;
    if (!report_background) report_background=malloc(4*32*80);
    if (!report_background) return;
    int won = turns.ending.round_notice == W1_WAR_WON;
    /* 1B90:0116 times a computer side's elimination line (29B2:0A6A, 100 ticks) when the show
     * flag left by the last side is set: observe-all (0x2086, the Observe option) or side 7's. */
    if (active_edition == W1_RETAIL_210 && march_state.observe_all) turns.ending.timed_eliminations = 1;
    w1_collect_war_notices(&war_notices,&turns.ending,&notice_text,advice_names.factions);
    notice_ticks=0;
    horn_page = won && war_notices.count >= 3 ? war_notices.count-3 : -1;
    if (war_notices.count) copy_war_panel(board,0);
    play_notice_page_sound();
}

/* 1a12:007E: each human side's turn opens with "%s: Click when ready!" (DS:0x32FA, kept in
 * W1ENDTXT line 13, which retail leaves unused), then the hero offer. On turn one 1312:226A
 * opens the capital's production review by itself once that is done. */
static int capital_review_pending;

static char *next_notice_line(W1GameBoard *board)
{
    if (!have_notice_text || war_notices.count >= 15) return NULL;
    if (!report_background) report_background=malloc(4*32*80);
    if (!report_background) return NULL;
    if (war_notices.index>=war_notices.count) {
        memset(&war_notices,0,sizeof war_notices);
        copy_war_panel(board,0);
    }
    notice_ticks=0;
    return war_notices.messages[war_notices.count++];
}

void post_board_notice(W1GameBoard *board, const char *text)
{
    char *dest = next_notice_line(board);
    if (dest) {
        snprintf(dest, sizeof war_notices.messages[0], "%s", text);
    } else {
        snprintf(search_message, sizeof search_message, "%s", text);
        board_feedback = search_message;
    }
}

void begin_human_side_notice(W1GameBoard *board, int side)
{
    static const char fallback[] = "%s: Click when ready!";
    static int warned;
    if ((unsigned)side >= 8) return;
    char *dest = next_notice_line(board);
    if (!dest) return;
    const char *format = notice_text.line[13][0] ? notice_text.line[13] : fallback;
    size_t used = 0;
    for (; *format && used < 99; ++format) {
        if (format[0]=='%' && format[1]=='s') {
            for (const char *name=advice_names.factions[side]; *name && used<99 && name<advice_names.factions[side]+20; ++name)
                dest[used++]=*name;
            ++format;
        } else dest[used++]=*format;
    }
    dest[used]='\0';
    capital_review_pending = game.turn == 1;
    /* Once per game, after the first notice: the t and l switches (DS:3310, DS:333A). */
    if (!warned) {
        warned = 1;
        if (w1_launch_switches.extra_tough) post_board_notice(board, "Warning: Computer is in extra tough mode!");
        if (w1_launch_switches.low_memory) post_board_notice(board, "Warning: The computer is in low memory mode.");
    }
}

/* 1312:226A, in the input loop after the notice and the hero offer. */
void open_capital_review(void)
{
    if (!capital_review_pending || turns.phase != W1_TURN_HUMAN || war_notices.index<war_notices.count ||
        city_orders.mode != W1_CITY_CLOSED) return;
    capital_review_pending = 0;
    const W1SavedPlayer *record = &game.player_records[game.production.player];
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        const W1ProductionCity *city = &game.production.cities[i];
        if (city->x == record->capital_x && city->y == record->capital_y) {
            highlighted_city = i;
            city_review_focus = W1_CITY_REVIEW_BUILD;
            w1_open_city_orders(&city_orders, &game.production, (int16_t)i);
            return;
        }
    }
}

void draw_report_chart(W1GameBoard *board)
{
    if (showing_scores == W1_HATREDS_REPORT || showing_scores == W1_FIND_HEROES ||
        showing_scores == W1_ARMY_INFO_REPORT || showing_scores == W1_SPECIAL_LOCATIONS) {
        const char *prompt;
        if (showing_scores == W1_HATREDS_REPORT) {
            w1_draw_hatreds_report(&board->frame, &fantasy_font, &font_sheet, &army_sheet, &scenery,
                                   &report_text, &game, advice_names.factions, active_edition, 1);
            prompt = "How the other leaders view you";
        } else if (showing_scores == W1_SPECIAL_LOCATIONS) {
            prompt = w1_paint_special_location_map(&board->frame, &army_sheet, &game);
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

const char *war_result_message(void)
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

int open_board_report(W1GameBoard *board, int report)
{
    if (!report_background) report_background = malloc(4*32*80);
    if (!report_background) return 0;
    copy_war_panel(board, 0);
    showing_scores = report;
    draw_board(board);
    return 1;
}

void present_observed_move(void *context)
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

void present_battle_message(void *context, enum W1BattleMessage kind, int name_index)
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

typedef struct { W1GameBoard *board; const W1Battlefield *battle; } W1FormationPaint;

static void paint_formation_icon(void *context, W1BattlePoint point, int generic)
{
    W1FormationPaint *paint = context;
    int type = 2, side = 8;
    if (!generic) {
        const W1Army *unit = point.attacking ? paint->battle->attackers[point.index]
                                             : paint->battle->defenders[point.index];
        type = unit->type;
        side = unit->owner;
    }
    w1_draw_report_army_icon(&paint->board->frame, &army_sheet, side, type,
                             COMBAT_ICON_X+point.x, COMBAT_ICON_Y+point.y, 0);
}

static void open_battle_formations(W1GameBoard *board, const W1Battlefield *battle,
                                   int defenders, int neutral)
{
    W1FormationPaint paint = {board, battle};
    draw_board(board);
    w1_fill_rectangle(&board->frame, COMBAT_LEFT, COMBAT_TOP, COMBAT_WIDTH, COMBAT_HEIGHT, COMBAT_INK);
    w1_draw_beveled_frame(&board->frame, COMBAT_LEFT, COMBAT_TOP, COMBAT_WIDTH, COMBAT_HEIGHT, 15, 8);
    w1_draw_board_text(&board->frame, &font_sheet, 0, COMBAT_ICON_X/8, COMBAT_TOP+3, "Battle", 6);
    w1_draw_battle_formations(battle->attack_count, defenders, neutral, paint_formation_icon, &paint);
}

void present_combat(void *context, const W1Battlefield *battle, int won)
{
    W1GameBoard *board = context;
    if (!board->present || !board->wait_message || !font_sheet.height) return;
    board_play_sound(W1_SOUND_WAR); /* 1a12:0C4C */
    const W1BattleAnimation animation = {battle_sound, battle_wait, w1_flash_battle_casualty};
    int neutral = battle->defending_side == 15;
    int defenders = neutral ? game.production.cities[battle->city].defense : battle->defend_count;
    open_battle_formations(board, battle, defenders, neutral);
    if (active_edition == W1_RETAIL_210) show_battle_backdrop(board, battle); /* 1AE7:04D2 */
    board->present(board, board->display);
    w1_animate_battle_casualties(&battle->casualties, battle->attack_count, defenders,
                                neutral ? won : -1, sound_enabled, &animation, board);
}

/* 2289:119E, a computer side's battle while the show flag is set or the defender is human: after
 * the "attacked" line, 1AE7:021C(0) opens the window with both stacks, 1C65:01BF waits 10 ticks,
 * 1AE7:0084(0) flashes the casualties with a tone each and 1888:0FCA closes it. Unlike the human
 * attack (2289:0004) there is no explosion or WAR sample (2289:0653) and no battle scene. */
void present_computer_combat(void *context, const W1Battlefield *battle, int won)
{
    W1GameBoard *board = context;
    (void)won;
    if (!board->present || !board->wait_message || !font_sheet.height) return;
    const W1BattleAnimation animation = {battle_sound, battle_wait, w1_flash_battle_casualty};
    open_battle_formations(board, battle, battle->defend_count, 0);
    board->present(board, board->display);
    battle_wait(board, 10);
    w1_animate_battle_casualties(&battle->casualties, battle->attack_count, battle->defend_count,
                                -1, sound_enabled, &animation, board);
    draw_board(board);
}
