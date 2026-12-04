/* The board menu bar: drawing, opening, closing and pointer handling. */
#include "board_internal.h"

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

void invert_menu_rectangle(W1Picture *frame, int x, int y, int width, int height, unsigned color)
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

void draw_board_menu(W1GameBoard *board)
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

int open_board_menu(W1GameBoard *board, int heading, int row)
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

void hide_board_menu(W1GameBoard *board)
{
    put_picture(&menu_bar_background, &board->frame, 0, 0);
    w1_release_picture(&menu_bar_background);
    put_picture(&menu_background, &board->frame, menu_x(), MENU_Y);
    w1_release_picture(&menu_background);
}

int close_board_menu(W1GameBoard *board, int accept, int remember)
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
