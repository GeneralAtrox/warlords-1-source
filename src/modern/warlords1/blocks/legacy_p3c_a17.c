#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "block_hooks.h"
#include "block_words.h"
#include "production.h"

/* Block-form wrappers (retail 2.10) over the live city production pass (production.c). The city records at
   ds:4632h (100 bytes) match W1ProductionCity, the army records (24 bytes, segment 48f4h) match W1Army; the map
   words start at offset 42h of segment 409dh. Other DGROUP blocks: the side ds:7ea6h, the army high-water mark
   ds:acc8h, the city/type serials ds:6cc0h (80 x 10 words), the side upkeep ds:20beh, the city square offsets
   ds:4356h (x) and ds:435eh (y), the port offsets (x at +0, y at +1ah of the segments in ds:935ah and ds:935ch),
   the find-army group table ds:af36h (8 far pointers) and the arrival notice flag ds:434ah. */

#define ARMY_SEGMENT_P3C17 W1C_ARMY_SEG

_Static_assert(sizeof(W1ProductionCity) == 100, "city record");
_Static_assert(sizeof(W1Army) == 24, "army record");

/* The arrival notice: map redraw, both city markers, the name line and the Stop/Continue buttons. */
W1C_CALLEE_HOOK(void, w1c_redraw_map_p3c17, (int16_t first, int16_t second))
W1C_CALLEE_HOOK(void, w1c_marker_p3c17, (uint16_t city, uint16_t kind))
W1C_CALLEE_HOOK(uint16_t, w1c_city_footprint_p3c17, (int16_t x, int16_t y, int16_t kind))
W1C_CALLEE_HOOK(void, w1c_present_map_p3c17, (void))
W1C_CALLEE_HOOK(uint16_t, w1c_army_name_p3c17, (int16_t serial, int16_t city, int16_t type, uint8_t *text))
W1C_CALLEE_HOOK(void, w1c_clear_caption_p3c17, (void))
W1C_CALLEE_HOOK(void, w1c_set_font_p3c17, (uint16_t font))
W1C_CALLEE_HOOK(void, w1c_measure_text_p3c17, (uint8_t *text, int16_t *width, int16_t *height))
W1C_CALLEE_HOOK(void, w1c_draw_text_p3c17, (int16_t x, int16_t y, uint8_t *text))
W1C_CALLEE_HOOK(void, w1c_arrival_button_p3c17, (int16_t button, int16_t pressed))
W1C_CALLEE_HOOK(int16_t, w1c_poll_arrival_p3c17, (void))

typedef struct {
    uint8_t *cities, *high_water, *armies, *tiles, *serials, *upkeep, *group, *notice;
    const uint8_t *side, *port_x, *port_y, *offsets;
} W1ProductionBlocksP3c17;

static W1Production world_p3c17;
static W1Army unseen_p3c17;

static void load_world_p3c17(const W1ProductionBlocksP3c17 *b)
{
    W1Production *w = &world_p3c17;
    int i;

    memcpy(w->cities, b->cities, sizeof w->cities);
    if (b->serials)
        memcpy(w->serials, b->serials, sizeof w->serials);
    for (i = 0; i < 8; ++i)
        w->upkeep[i] = (int16_t)w1b_word(b->upkeep, 0, (uint16_t)(2 * i));
    for (i = 0; b->port_x && i < W1_PORT_OFFSETS; ++i) {
        w->port_dx[i] = (int16_t)w1b_word(b->port_x, 0, (uint16_t)(2 * i));
        w->port_dy[i] = (int16_t)w1b_word(b->port_y, 0, (uint16_t)(0x1a + 2 * i));
    }
    for (i = 0; i < 4; ++i) {
        w->city_tile_dx[i] = (int16_t)w1b_word(b->offsets, 0, (uint16_t)(2 * i));
        w->city_tile_dy[i] = (int16_t)w1b_word(b->offsets, 0, (uint16_t)(8 + 2 * i));
    }
    w->armies = (W1Army *)(void *)b->armies;
    w->tiles = (uint16_t *)(void *)(b->tiles + 0x42);
    /* A group table no find-army call wrote keeps the block's bytes. */
    for (i = 0; i < 8; ++i)
        w->found_group[i] = &unseen_p3c17;
    w->high_water = (int16_t)w1b_word(b->high_water, 0, 0);
    w->player = (int16_t)w1b_word(b->side, 0, 0);
    w->arrival_dialog = (int16_t)w1b_word(b->notice, 0, 0);
}

static void store_world_p3c17(const W1ProductionBlocksP3c17 *b)
{
    const W1Production *w = &world_p3c17;
    int i;

    memcpy(b->cities, w->cities, sizeof w->cities);
    if (b->serials)
        memcpy(b->serials, w->serials, sizeof w->serials);
    for (i = 0; i < 8; ++i)
        w1b_put(b->upkeep, 0, (uint16_t)(2 * i), (uint16_t)w->upkeep[i]);
    w1b_put(b->high_water, 0, 0, (uint16_t)w->high_water);
    w1b_put(b->notice, 0, 0, (uint16_t)w->arrival_dialog);
    if (w->found_group[0] == &unseen_p3c17)
        return;
    for (i = 0; i < 8; ++i) {
        const W1Army *army = w->found_group[i];
        w1b_put(b->group, 0, (uint16_t)(4 * i), (uint16_t)(army ? (army - w->armies) * 24 : 0));
        w1b_put(b->group, 0, (uint16_t)(4 * i + 2), army ? ARMY_SEGMENT_P3C17 : 0);
    }
}

/* 277d:0010. The silent arrivals pass, then each of the side's 80 cities counts down or produces. */
uint16_t w1b_advance_city_production(uint8_t *cities, const uint8_t *side, uint8_t *high_water, uint8_t *armies,
                                     uint8_t *tiles, uint8_t *serials, uint8_t *upkeep, const uint8_t *port_x,
                                     const uint8_t *port_y, const uint8_t *offsets, uint8_t *group, uint8_t *notice)
{
    W1ProductionBlocksP3c17 b = {cities, high_water, armies, tiles, serials, upkeep, group, notice,
                                 side, port_x, port_y, offsets};
    int16_t result;

    load_world_p3c17(&b);
    result = w1_advance_city_production(&world_p3c17);
    store_world_p3c17(&b);
    return (uint16_t)result;
}

/* The notice the original draws for one arrival before it marks the army's square, with the poll loop. */
static void show_arrival_p3c17(const W1Production *w, const W1DeliveryPass *pass, const uint8_t *font,
                               const uint8_t *notice)
{
    const W1Army *unit = &w->armies[pass->pending_army];
    const char *suffix = (const char *)notice + 2;
    uint8_t text[80];
    int16_t width = 0, height = 0, choice;
    uint16_t place;

    W1C_CALL(w1c_redraw_map_p3c17)(0, 0);
    W1C_CALL(w1c_marker_p3c17)((uint16_t)(unit->home_city * 100 + W1C_ADDR(0x4632, 0x3a90)), 1);
    place = W1C_CALL(w1c_city_footprint_p3c17)(unit->x, unit->y, 0);
    W1C_CALL(w1c_marker_p3c17)(place, 0);
    W1C_CALL(w1c_present_map_p3c17)();
    memset(text, 0, sizeof text);
    W1C_CALL(w1c_army_name_p3c17)(unit->serial, unit->home_city, unit->type, text);
    text[sizeof text - 1] = 0;
    strncat((char *)text, suffix, sizeof text - 1 - strlen((char *)text));
    strncat((char *)text, w->cities[pass->city].name, sizeof text - 1 - strlen((char *)text));
    W1C_CALL(w1c_clear_caption_p3c17)();
    W1C_CALL(w1c_set_font_p3c17)(w1b_word(font, 0, 0));
    W1C_CALL(w1c_measure_text_p3c17)(text, &width, &height);
    W1C_CALL(w1c_draw_text_p3c17)((int16_t)(0x140 - width / 2), 0xac, text);
    W1C_CALL(w1c_arrival_button_p3c17)(1, 0);
    W1C_CALL(w1c_arrival_button_p3c17)(0, 0);
    do {
        choice = W1C_CALL(w1c_poll_arrival_p3c17)();
    } while (choice != 0 && choice != 1);
}

/* 277d:0286. `silent` nonzero places every arrival without a notice; otherwise each placed arrival shows the
   notice until the reader picks Stop (the poll leaves 0 in ds:434ah). The original's result is the viewport test
   of the last arrival, left unset when none is in view; its callers never read it, so it is not compared. The
   block `notice` runs from ds:434ah: the flag word, then the " reaches " text at ds:434ch. */
void w1b_continue_vector_deliveries(int16_t silent, uint8_t *cities, const uint8_t *side, uint8_t *high_water,
                                    uint8_t *armies, uint8_t *tiles, uint8_t *upkeep, const uint8_t *offsets,
                                    uint8_t *group, uint8_t *notice, const uint8_t *font)
{
    W1ProductionBlocksP3c17 b = {cities, high_water, armies, tiles, NULL, upkeep, group, notice,
                                 side, NULL, NULL, offsets};
    W1Production *w = &world_p3c17;
    W1DeliveryPass pass;
    int show = silent == 0;

    load_world_p3c17(&b);
    pass.next_army = w->high_water;
    pass.pending_army = -1;
    pass.city = 0;
    while (w1_continue_vector_deliveries(w, &pass, show)) {
        w1b_put(notice, 0, 0, (uint16_t)w->arrival_dialog);
        show_arrival_p3c17(w, &pass, font, notice);
        show = w1b_word(notice, 0, 0) != 0;
    }
    store_world_p3c17(&b);
}
