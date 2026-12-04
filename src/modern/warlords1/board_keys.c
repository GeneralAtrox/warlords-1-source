/* City, construction and item keys. */
#include "board_internal.h"

static char city_result[160];

void next_owned_city(int step)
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

int choose_city_at(int x, int y, int tactical_click)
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

int construction_key(W1GameBoard *board, unsigned key)
{
    if (key >= 'A' && key <= 'Z') key += 'a' - 'A';
    if (construction.action != W1_NO_CONSTRUCTION) {
        if (key == 'y') {
            if (construction.action == W1_RAZE_CITY || construction.action == W1_RAZE_TOWER) {
                w1_raze_fortification(&construction, active_edition, &game);
                board_play_sound(W1_SOUND_WAR); /* 3043:0181 */
            }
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

int hero_item_key(W1GameBoard *board, unsigned key)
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

int choosing_city_on_map(void)
{
    return city_orders.mode == W1_PICK_CITY || city_orders.mode == W1_PICK_VECTOR;
}

int page_tactical_view(W1GameBoard *board, unsigned key)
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

int city_key(W1GameBoard *board, unsigned key)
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
