/* The save-slot picker and the console slot chooser. */
#include "board_internal.h"

int campaign_picker_open(const W1GameBoard *board)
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

void close_save_picker(W1GameBoard *board)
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

int open_campaign_picker(W1GameBoard *board, int saving, int original_shortcut)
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

void reset_campaign_turn(W1GameBoard *board, const W1HeroRules *heroes, W1HumanProduction *production)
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
    march_state.present_combat = present_computer_combat;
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

const char *open_slot_picker(W1GameBoard *board, W1Edition edition, const char *pictures,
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

const char *choose_saved_game(W1Edition edition)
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
