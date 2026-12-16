#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r10a.h"
#include "hooks_r10c.h"
#include "hooks_r5_g2.h"
#include "hooks_r6g1.h"
#include "hooks_r7_g4.h"
#include "hooks_r7_g8.h"
#include "hooks_r9e.h"
#include "turns.h"

/* Block-form wrappers (retail 2.10) over the live surrender offer and answer of the turn controller. The live
   code decides and changes the game; its presenter events (W1TurnPresenter) are routed to the original's
   drawing callees, in the order the original calls them. */

/* The two side panels of the board window cleared in ink 0. */
static void clear_side_panels_p3c3(uint64_t *rectangle)
{
    (void)W1C_CALL(w1c_set_active_drawing_ink_g2)(0);
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(rectangle, 8, 5, 0x168, 0xa0);
    W1C_CALL(w1c_fill_context_rectangle_g2)(rectangle);
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(rectangle, 0x198, 5, 0xe0, 0xa0);
    W1C_CALL(w1c_fill_context_rectangle_g2)(rectangle);
}

static void present_p3c3(void *context, enum W1TurnEvent event, int side)
{
    uint64_t rectangle = 0;

    (void)context;
    (void)side;
    switch (event) {
    case W1_EVENT_WAR_CONTINUES:
        W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0x361f, 0x2cfc));
        W1C_CALL(w1c_war_notice_r10a)(0x363b);
        break;
    case W1_EVENT_SURRENDER_OFFERED:
        /* "Please wait ...", disk 2, the BEG picture (11a6:067c id 2) over both panels in palette 1, the two
           notices and the scroll dialog 0eh. */
        W1C_CALL(w1c_hide_pointer_g2)();
        W1C_CALL(w1c_status_word_r10a)(0x364b);
        W1C_CALL(w1c_wait_for_resource_disk_g1)(2);
        if (W1C_CALL(w1c_load_retail_dialog_picture_r9e)(2) != 0) {
            clear_side_panels_p3c3(&rectangle);
            W1C_CALL(w1c_flush_screen_g8)(1);
            (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0, 0, 0x15e, 0x9c);
            W1C_CALL(w1c_copy_picture_to_window_g2)(0x2ee, &rectangle, 0xd, 7);
            (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0x160, 0, 0xdb, 0x9c);
            W1C_CALL(w1c_copy_picture_to_window_g2)(0x2ee, &rectangle, 0x199, 7);
            (void)W1C_CALL(w1c_release_planes_word_g4)(0x2ee);
        }
        W1C_CALL(w1c_restore_pointer_g2)();
        W1C_CALL(w1c_war_notice_r10a)(0x365b);
        W1C_CALL(w1c_war_notice_r10a)(0x3689);
        W1C_CALL(w1c_open_dialog_r10a)(0xe);
        break;
    case W1_EVENT_SURRENDER_ACCEPTED:
        /* Both panels cleared in palette 0, the board redrawn, three notices, the command panel. */
        W1C_CALL(w1c_hide_pointer_g2)();
        clear_side_panels_p3c3(&rectangle);
        W1C_CALL(w1c_flush_screen_g8)(0);
        W1C_CALL(w1c_prepare_review_r10a)(1, 1);
        W1C_CALL(w1c_redraw_board_r10c)();
        W1C_CALL(w1c_restore_pointer_g2)();
        W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0x36bb, 0x2d3a));
        W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0x36db, 0x2d5a));
        W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0x3704, 0x2d83));
        W1C_CALL(w1c_redraw_panel_r10a)();
        break;
    default:
        break;
    }
}

static W1SavedGame game_p3c3;

static void open_turns_p3c3(W1TurnController *turns, enum W1TurnPhase phase)
{
    memset(&game_p3c3, 0, sizeof game_p3c3);
    memset(turns, 0, sizeof *turns);
    turns->edition = W1C_GAME_EDITION;
    turns->game = &game_p3c3;
    turns->phase = phase;
    turns->ending.winner = -1;
    turns->ending.present = present_p3c3;
}

static void load_words_p3c3(int16_t *to, const uint8_t *from, int count)
{
    for (int i = 0; i < count; ++i)
        to[i] = (int16_t)w1b_word(from, 0, (uint16_t)(2 * i));
}

static void store_words_p3c3(uint8_t *to, const int16_t *from, int count)
{
    for (int i = 0; i < count; ++i)
        w1b_put(to, 0, (uint16_t)(2 * i), (uint16_t)from[i]);
}

/* 1b90:0666 accept_surrender: the accept answer of the scroll. The war is over (ds:2476 = 1) and every side
   becomes human (ds:7e86), then the panels are cleared, the board redrawn and the three closing notices shown. */
void w1b_answer_surrender(uint8_t *war_over, uint8_t *human)
{
    W1TurnController turns;

    open_turns_p3c3(&turns, W1_TURN_SURRENDER);
    game_p3c3.war_over = (int16_t)w1b_word(war_over, 0, 0);
    load_words_p3c3(game_p3c3.diplomacy.human, human, 8);
    (void)w1_answer_surrender(&turns, 1);
    w1b_put(war_over, 0, 0, (uint16_t)game_p3c3.war_over);
    store_words_p3c3(human, game_p3c3.diplomacy.human, 8);
}

/* 1b90:0434 offer_surrender. Offered once (ds:2474): the cities are counted (1b90:03f0, ds:20ae from the owner
   bytes of the 80 records at ds:4632); no living human (ds:2322, ds:7e86 = 1) shows "And so the war
   continues..."; a lone living human with more than 40 cities and more than 15 above the best living computer
   side (ds:7e86 = 0) is offered the scroll: ds:2474 = 1, 1. */
uint16_t w1b_offer_surrender(uint8_t *offered, uint8_t *counts, const uint8_t *alive, const uint8_t *human,
                             const uint8_t *cities)
{
    W1TurnController turns;
    int16_t result;

    open_turns_p3c3(&turns, W1_TURN_HUMAN);
    game_p3c3.surrender_offered = (int16_t)w1b_word(offered, 0, 0);
    load_words_p3c3(game_p3c3.city_counts, counts, 8);
    load_words_p3c3(game_p3c3.alive, alive, 8);
    load_words_p3c3(game_p3c3.diplomacy.human, human, 8);
    memcpy(game_p3c3.production.cities, cities, sizeof game_p3c3.production.cities);
    result = (int16_t)w1_offer_surrender(&turns);
    w1b_put(offered, 0, 0, (uint16_t)game_p3c3.surrender_offered);
    store_words_p3c3(counts, game_p3c3.city_counts, 8);
    return (uint16_t)result;
}
