#ifndef WARLORDS1_ARMY_COMMANDS_H
#define WARLORDS1_ARMY_COMMANDS_H
#include "player_orders.h"

typedef enum { W1_DISBAND_IDLE, W1_DISBAND_CONFIRM, W1_DISBAND_HERO_ONLY } W1Disband;

W1Disband w1_request_disband(const W1PlayerOrders *orders);
void w1_disband_selected_armies(W1PlayerOrders *orders);
int w1_center_selected_army(W1Viewport *view, const W1Army *unit);
typedef enum { W1_PAGE_UP, W1_PAGE_DOWN, W1_PAGE_LEFT, W1_PAGE_RIGHT } W1MapPage;
void w1_page_map(W1Viewport *view, W1MapPage direction);
void w1_focus_player_capital(W1SavedGame *game);
#endif
