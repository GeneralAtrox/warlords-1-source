#include <stdint.h>
#include <string.h>

#include "block_words.h"
#include "hooks_r10a.h"
#include "hooks_r5_g2.h"
#include "hooks_r5g1.h"
#include "hooks_r6_g2.h"
#include "hooks_r6g1.h"
#include "hooks_r7_g7.h"
#include "hooks_group2.h"
#include "vector_review.h"
#include "war_report.h"

/* Block-form wrappers (retail 2.10) over the live vector-review dialog and the strategic map reports. The city
   records at ds:4632h match W1ProductionCity and the site records at ds:7ec6h match W1SiteRecord. */

W1C_CALLEE_HOOK(void, w1c_city_marker_p3a, (uint16_t city, uint16_t kind))

static W1SavedGame report_game_p3a;

static void load_review_p3a(W1VectorReview *panel, const uint8_t *cities, const uint8_t *side,
                            const uint8_t *players, const uint8_t *reviewed, const uint8_t *selected,
                            const uint8_t *types)
{
    W1Production *world = &report_game_p3a.production;
    int owner = side[0] & 7;

    memcpy(world->cities, cities, sizeof world->cities);
    world->player = (int8_t)side[0];
    report_game_p3a.player_records[owner].gold = (int16_t)w1b_word(players, 0, (uint16_t)(20 * owner));
    memset(panel, 0, sizeof *panel);
    panel->active = 1;
    panel->city = (int16_t)w1b_word(reviewed, 0, 0);
    panel->selected = (int16_t)w1b_word(selected, 0, 0);
    for (int i = 0; i < 4; ++i)
        panel->types[i] = (int16_t)w1b_word(types, 0, (uint16_t)(2 * i));
}

static void slot_frame_p3a(const uint8_t *x, const uint8_t *y, int slot, uint16_t light, uint16_t dark)
{
    uint64_t rectangle = 0;

    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, (uint16_t)(w1b_word(x, 0, (uint16_t)(2 * slot)) - 1),
                                                (uint16_t)(w1b_word(y, 0, (uint16_t)(2 * slot)) - 1), 0x22, 0x10);
    W1C_CALL(w1c_draw_beveled_frame_g7)(&rectangle, (int16_t)light, (int16_t)dark);
}

/* 200c:1072. */
void w1b_select_vector_production_slot(int16_t slot, const uint8_t *video, const uint8_t *count, uint8_t *last,
                                       uint8_t *selected, uint8_t *choosing, const uint8_t *x, const uint8_t *y,
                                       const uint8_t *cities, const uint8_t *side, const uint8_t *players,
                                       const uint8_t *reviewed, const uint8_t *types)
{
    W1VectorReview panel;
    int vga = w1b_word(video, 0, 0) != 0;

    load_review_p3a(&panel, cities, side, players, reviewed, selected, types);
    panel.count = (int16_t)w1b_word(count, 0, 0);
    panel.last_invalid_slot = (int16_t)w1b_word(last, 0, 0);
    w1_select_vector_production_slot(&panel, slot);
    if (panel.alert_pending) W1C_CALL(w1c_play_feedback_tone_g1)();
    w1b_put(last, 0, 0, (uint16_t)panel.last_invalid_slot);
    if (panel.target != -1) return; /* Not applied: the live code leaves target as loaded (0). */
    w1b_put(selected, 0, 0, (uint16_t)panel.selected);
    for (int i = 0; i < 4; ++i)
        slot_frame_p3a(x, y, i, vga ? 3 : 7, vga ? 3 : 7);
    if (slot != -1) slot_frame_p3a(x, y, slot, vga ? 2 : 15, vga ? 5 : 8);
    w1b_put(choosing, 0, 0, 0);
    for (unsigned i = 0; i < 3; ++i) {
        static const uint16_t buttons[] = {W1_REVIEW_PRODUCE, W1_REVIEW_LOCATE, W1_REVIEW_STOP};
        W1C_CALL(w1c_button_state_g2)((int16_t)buttons[i],
            w1_review_control_enabled(&panel, &report_game_p3a, buttons[i]) ? 1 : 2);
    }
}

static void route_notice_p3a(uint16_t source_y)
{
    uint64_t rectangle = 0;

    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 600, source_y, 0x22, 0x10);
    W1C_CALL(w1c_copy_picture_to_window_g2)(0x528, &rectangle, 5, 2);
}

/* 200c:0ed8. */
void w1b_pick_vector_dialog_city(int16_t x, int16_t y, const uint8_t *choosing, uint8_t *reviewed,
                                 const uint8_t *cities, const uint8_t *side, const uint8_t *players,
                                 const uint8_t *selected, const uint8_t *types)
{
    W1VectorReview panel;
    int destination = w1b_word(choosing, 0, 0) != 0;

    load_review_p3a(&panel, cities, side, players, reviewed, selected, types);
    panel.target = destination ? 0 : -1;
    panel.picked = -1;
    w1_pick_vector_dialog_city(&panel, &report_game_p3a, x, y);
    if (panel.picked < 0) return;
    if (!destination) {
        w1b_put(reviewed, 0, 0, (uint16_t)panel.city);
    } else if (panel.notice == W1_ROUTE_READY) {
        W1C_CALL(w1c_set_production_order_g7)((uint16_t)panel.picked);
        route_notice_p3a(0);
    } else {
        route_notice_p3a(panel.notice == W1_ROUTE_FULL ? 0xa5 : 0xb5);
        W1C_CALL(w1c_play_feedback_tone_g1)();
    }
    W1C_CALL(w1c_collect_vector_review_routes_g7)();
    (void)W1C_CALL(w1c_draw_vector_review_details_g7)();
}

static void vector_border_p3a(void *context, int incoming, unsigned x, unsigned y)
{
    (void)context;
    W1C_CALL(w1c_pin_blit8_g1)(0x3fc, 400, incoming ? 117 : 112, 8, 5, 0x50a, (int16_t)x, (int16_t)y);
}

static void vector_marker_p3a(void *context, int city, int kind)
{
    (void)context;
    W1C_CALL(w1c_city_marker_p3a)((uint16_t)(0x4632 + 100 * city), (uint16_t)kind); /* Near pointer. */
}

/* 200c:0be4. */
void w1b_draw_vector_review_map(const uint8_t *cities, const uint8_t *side, const uint8_t *reviewed)
{
    static const W1VectorMapPainter painter = {vector_border_p3a, vector_marker_p3a};
    W1Production *world = &report_game_p3a.production;

    memcpy(world->cities, cities, sizeof world->cities);
    world->player = (int8_t)side[0];
    W1C_CALL(w1c_pin_blit8_g1)(0x32a, 0, 0, 0xe0, 0xa0, 0x50a, 0, 0);
    w1_draw_vector_review_map(world, (int16_t)w1b_word(reviewed, 0, 0), &painter, 0);
}

typedef struct {
    const uint8_t *cell, *cells_y, *sites;
} W1SiteBlocks;

static void site_marker_p3a(void *context, int site, int kind)
{
    const W1SiteBlocks *blocks = context;
    uint16_t at = (uint16_t)(28 * site);

    W1C_CALL(w1c_pin_blit8_g1)(0x3fc, (int16_t)w1b_word(blocks->cell, 0, 0),
                               (int16_t)w1b_word(blocks->cells_y, 0, (uint16_t)(2 * kind)), 6, 3, 0x50a,
                               (int16_t)(w1b_word(blocks->sites, 0, at) * 2 + 2),
                               (int16_t)(w1b_word(blocks->sites, 0, (uint16_t)(at + 2)) + 2));
}

/* 200c:22b6. */
uint16_t w1b_show_special_location_status_map(const uint8_t *sites, const uint8_t *seer, const uint8_t *oracle,
                                              const uint8_t *tiles, const uint8_t *cell, const uint8_t *cells_y)
{
    W1SiteBlocks blocks = {cell, cells_y, sites};

    memcpy(report_game_p3a.inventory.sites, sites, sizeof report_game_p3a.inventory.sites);
    report_game_p3a.production.tiles = (uint16_t *)(uintptr_t)tiles;
    report_game_p3a.seer_used = (int16_t)w1b_word(seer, 0, 0);
    report_game_p3a.oracle_used = (int16_t)w1b_word(oracle, 0, 0);
    W1C_CALL(w1c_hide_pointer_g2)();
    W1C_CALL(w1c_pin_blit8_g1)(0x32a, 0, 0, 0xe0, 0xa0, 0x50a, 0, 0);
    W1C_CALL(w1c_clear_caption_r10a)();
    w1_show_special_location_status_map(&report_game_p3a, site_marker_p3a, &blocks);
    W1C_CALL(w1c_pin_blit8_g1)(0x50a, 0, 0, 0xe0, 0xa0, 0x880e, 0x198, 5);
    W1C_CALL(w1c_restore_pointer_g2)();
    W1C_CALL(w1c_war_notice_r10a)(0x3ca8);
    W1C_CALL(w1c_redraw_panel_r10a)();
    W1C_CALL(w1c_prepare_review_r10a)(1, 1);
    return 1;
}
