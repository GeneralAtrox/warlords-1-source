/* Board dialogs: about, quit, stack, heroes, items, city orders, vector review, ruins. */
#include "board_internal.h"

static const char *const quit_labels[] = {"", " Exit ", "Cancel"};

W1Rectangle quit_button(enum W1QuitChoice choice)
{
    W1Rectangle rect = {76, 97, 4, 13};
    if (choice == W1_QUIT_CANCEL) rect.x = 256;
    for (const char *s = quit_labels[choice]; *s; ++s)
        rect.width += fantasy_font.height ? report_text.glyph_width[(unsigned char)*s-32] : 8;
    return rect;
}

void draw_quit_dialog(W1GameBoard *board)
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

void draw_about_dialog(W1GameBoard *board)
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

void draw_stack_report(W1GameBoard *board)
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

void draw_hero_report(W1GameBoard *board)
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

void draw_hero_items(W1GameBoard *board)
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

void draw_city_orders(W1GameBoard *board)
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

void draw_vector_review(W1GameBoard *board)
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

void vector_review_click(int x, int y)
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

int ruin_choice_active(void)
{
    return ruin.outcome == W1_RUIN_ALTAR || ruin.outcome == W1_RUIN_THRONE;
}

void describe_ruin(void)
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
