#include "player_orders.h"
#include "player_search.h"
#include <string.h>

static W1SavedGame game;
static W1PlayerRules rules;
static W1Army army[W1_ARMY_SLOTS];
static uint16_t tiles[W1_MAP_WIDTH * W1_MAP_HEIGHT];

int main(void)
{
    for (int edition = 0; edition < 2; ++edition) {
        W1PlayerOrders orders;
        uint32_t rng = 71;
        W1Production *w = &game.production;
        memset(army, 0, sizeof(army));
        memset(tiles, 0, sizeof(tiles));
        memset(&game, 0, sizeof(game));
        w->armies = army;
        w->tiles = tiles;
        w->high_water = 4;
        w->player = 2;
        game.diplomacy.human[2] = 1;
        for (int i = 0; i < 16; ++i) {
            rules.priorities[i] = (int8_t)i;
            for (int j = 0; j < 12; ++j) rules.costs[i][j] = 2;
        }
        rules.terrain[1] = 9;
        for (int i = 0; i < 4; ++i) {
            army[i].owner = 2;
            army[i].x = 30;
            army[i].y = 27;
            army[i].moves = 9;
            army[i].strength = 5;
            army[i].hp = 1;
            army[i].type = (int8_t)i;
        }
        army[2].type = 15;
        army[3].x = 32;
        army[3].owner = 1;
        army[3].hp = 0;
        army[3].strength = 1;
        tiles[27*109+30] = 0x0900;
        tiles[27*109+32] = 0x0880;
        tiles[28*109+31] = 1 | (1<<7);
        game.view.x = 30;
        game.view.y = 27;
        game.view.left = 26;
        game.view.top = 23;
        game.view.right = 34;
        game.view.bottom = 30;
        w1_open_player_orders(&orders,(W1Edition)edition,&game,&rules,&rng);
        if (!w1_order_player_tile(&orders,30,27,1) || orders.selection.leader != &army[2] ||
            orders.hero != &army[2] || game.group_count != 3 || !orders.selection.group_active) return 1;
        if (!w1_order_player_pixel(&orders,8+5*40+12,5+4*20+5,0) ||
            game.group_moves != 7 || (tiles[27*109+30] & 0x800) || !(tiles[27*109+31] & 0x800) ||
            (tiles[28*109+31]&0x7ff) != (4 | (1<<7))) return 2;
        for (int i = 0; i < 3; ++i)
            if (army[i].x != 31 || army[i].y != 27 || army[i].moves != 7) return 3;
        if (!w1_order_player_tile(&orders,32,27,0) || game.group_moves != 5 ||
            army[3].owner != -1 || !(tiles[27*109+32]&0x800) || (tiles[27*109+31]&0x800)) return 4;
        w1_deselect_player_army(&orders);
        if (orders.selection.leader || game.selected_army_offset || w1_order_player_tile(&orders,31,27,0)) return 5;
        if (!w1_select_player_tile(&orders,32,27,0) || !orders.selection.leader) return 6;
        orders.selection.leader->moves=1;
        if (w1_step_player_army(&orders,0) || orders.selection.leader) return 7;
        W1PlayerSearch search;
        if (w1_search_player_tile(&orders, &search) != W1_SEARCH_NO_ARMY) return 8;
        for (int i = 0; i < 3; ++i) {
            army[i].x = 32;
            army[i].y = 27;
            army[i].flags = 0;
            army[i].moves = 7;
        }
        army[0].strength = 9;
        rules.terrain[17] = 11;
        tiles[27*109+32] = 17 | 0x8000;
        game.inventory.sites[2].x = 32;
        game.inventory.sites[2].y = 27;
        game.inventory.sites[2].type = 3;
        if (!w1_select_player_tile(&orders, 32, 27, 1)) return 9;
        if (w1_search_player_tile(&orders, &search) != W1_SEARCH_TEMPLE ||
            search.newly_blessed != 3 || army[0].strength != 9 || !(army[0].flags & 4)) return 10;
        if (w1_search_player_tile(&orders, &search) != W1_SEARCH_TEMPLE || search.newly_blessed) return 11;
        tiles[27*109+32] = 0;
        if (w1_search_player_tile(&orders, &search) != W1_SEARCH_GROUND ||
            game.group_moves != 3 || army[2].moves != 3 || army[0].moves != 7) return 12;
    }
    return 0;
}
