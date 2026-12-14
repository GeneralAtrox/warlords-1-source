#ifndef WARLORDS1_VECTOR_REVIEW_H
#define WARLORDS1_VECTOR_REVIEW_H

#include "city_orders.h"

enum W1ReviewControl {
    W1_REVIEW_OK = 0x5c, W1_REVIEW_PRODUCE, W1_REVIEW_LOCATE, W1_REVIEW_FORWARD,
    W1_REVIEW_BACKWARD, W1_REVIEW_CONFIRM, W1_REVIEW_STOP, W1_REVIEW_NEXT, W1_REVIEW_PREV,
    W1_REVIEW_INCOMING, W1_REVIEW_OUTGOING = W1_REVIEW_INCOMING + W1_INCOMING_ROUTES
};

enum W1RouteNotice { W1_ROUTE_READY, W1_ROUTE_FULL, W1_ROUTE_SELF };

typedef struct {
    int active, alert_pending;
    unsigned focus;
    enum W1RouteNotice notice;
    int16_t picked, city, target, displayed_destination, selected, last_invalid_slot, types[4], count;
    W1CityRoutes routes;
} W1VectorReview;

typedef struct { int x, y, width; const char *label; } W1ReviewButton;
extern const W1ReviewButton w1_review_buttons[];
int w1_review_button_visible(unsigned control, int choosing_destination);
unsigned w1_next_review_focus(unsigned current, unsigned key, int choosing_destination);

int w1_open_vector_review(W1VectorReview *panel, const W1Production *world, int16_t x, int16_t y);
void w1_select_vector_production_slot(W1VectorReview *panel, int slot);
int w1_review_control_enabled(const W1VectorReview *panel, const W1SavedGame *game, unsigned control);
void w1_apply_review_control(W1VectorReview *panel, W1SavedGame *game, unsigned control);
void w1_pick_vector_dialog_city(W1VectorReview *panel, W1SavedGame *game, int16_t x, int16_t y);
#endif
