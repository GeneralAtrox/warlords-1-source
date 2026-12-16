#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "block_words.h"
#include "hooks_l2h.h"
#include "hooks_r10a.h"
#include "hooks_r5g1.h"
#include "hooks_r7_g5.h"
#include "inventory.h"

/* Legacy list 2h (retail 2.10): hero items and construction. The 14 item records at ds:217eh (30 bytes) match
   W1ItemRecord; army records live in segment 38f4h as emulated (48f4h in the listing), 24 bytes each. */

static W1Army item_pool[W1_ARMY_SLOTS];

/* The army record a far pointer (offset, segment) names, or NULL when it is not a record of the army segment. */
static const W1Army *pool_army(uint16_t offset, uint16_t segment)
{
    if (segment != W1C_ARMY_SEG || offset % 24u != 0) {
        return NULL;
    }
    return &item_pool[offset / 24u];
}

/* 2e03:0000. Wrapper over modern w1_build_object_list: query 0 clears the 50 ids (ds:a97ah) and name pointers
   (ds:ae34h), 2 lists the items carried by the army record (offset, segment) among the first `count` (ds:acc8h),
   3 the items lying at (x, y), 4 the 40 sites (the names at ds:7ecah of the 28-byte records at ds:7ec6h), 5 the 14
   items; the count goes to ds:a86ah. */
int16_t w1b_build_object_list_l2h(int16_t query, int16_t x, int16_t y, uint16_t offset, uint16_t segment,
                                  const uint8_t *count, const uint8_t *items, uint8_t *list_count, uint8_t *ids,
                                  uint8_t *names)
{
    static W1Inventory world;
    int16_t result;
    int16_t written;

    memcpy(world.items, items, sizeof world.items);
    result = w1_build_object_list(&world, query, x, y, item_pool, (int16_t)w1b_word(count, 0, 0),
                                  pool_army(offset, segment));
    written = query == W1_CLEAR_OBJECT_LIST ? W1_OBJECT_LIST_CAPACITY : world.list.count;
    for (int i = 0; i < written; ++i) {
        const char *name = world.list.names[i];
        uint16_t at = 0;

        if (name != NULL && query == W1_ALL_SITES) {
            at = (uint16_t)(W1C_ADDR(0x7eca, 0x739c) + (uint16_t)(name - world.sites[0].name));
        } else if (name != NULL) {
            at = (uint16_t)(W1C_ADDR(0x217e, 0x187a) + (uint16_t)(name - world.items[0].name));
        }
        w1b_put(ids, 0, (uint16_t)(2 * i), (uint16_t)world.list.ids[i]);
        w1b_put(names, 0, (uint16_t)(2 * i), at);
    }
    w1b_put(list_count, 0, 0, (uint16_t)world.list.count);
    return result;
}

/* 2cad:06bc. Take: with no selection (far pointer ds:b2e2h) or no hero (far pointer ds:b2b6h) notice 664ch and the
   panel redraw, 0. Otherwise the item dialog 2e03:0000(3, hero x, hero y, 0, 0), status 6672h, dialog mode
   ds:b32ch = 3 and board dialog 5: 1. `present` says whether the hero pointer is set, `hero` is what it points at. */
int16_t w1_open_take_menu_l2h(const uint8_t *view, int16_t present, const uint8_t *hero, uint8_t *mode)
{
    if ((w1b_word(view, 0, 0) | w1b_word(view, 0, 2)) == 0 || !present) {
        W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0x664c, 0x5ab6));
        W1C_CALL(w1c_redraw_panel_r10a)();
        return 0;
    }
    W1C_CALL(w1c_open_item_dialog_r10a)(3, (int16_t)w1b_word(hero, 0, 0), (int16_t)w1b_word(hero, 0, 2), 0, 0);
    W1C_CALL(w1c_status_word_r10a)(W1C_ADDR(0x6672, 0x5adc));
    w1b_put(mode, 0, 0, 3);
    W1C_CALL(w1c_open_dialog_r10a)(5);
    return 1;
}

/* 2cad:0734. Wrapper over modern w1_pick_up_listed_item: list row `row` (ids at ds:a97ah) names the item; the hero
   is the far pointer at ds:b2b6h, matched against the first `count` army records. The tile under the item is then
   redrawn (1a12:0412) and the panel (2d3c:00b8). */
void w1b_pick_up_listed_item_l2h(int16_t row, const uint8_t *ids, uint8_t *items, const uint8_t *count,
                                 const uint8_t *hero)
{
    uint16_t id = w1b_word(ids, 0, (uint16_t)(2 * row));
    W1ItemRecord item;

    memcpy(&item, items + 30u * id, sizeof item);
    w1_pick_up_listed_item(&item, item_pool, (int16_t)w1b_word(count, 0, 0),
                           pool_army(w1b_word(hero, 0, 0), w1b_word(hero, 0, 2)));
    memcpy(items + 30u * id, &item, sizeof item);
    W1C_CALL(w1c_redraw_visible_tile_g1)((uint16_t)item.x, (uint16_t)item.y);
    W1C_CALL(w1c_redraw_panel_r10a)();
}

/* 2c41:0002. Build: the selected army (far pointer ds:b2e2h, set when `present`; `leader` its record) gives the
   tile (x ds:a33eh, y ds:a340h) whose terrain class (table ds:3934h, tile map segment ds:9378h) goes to ds:a33ch.
   A city (class 10) is the first of the 80 whose 2x2 footprint covers the tile (else city 79): its number
   (ds:a33ah), defense (ds:a342h) and the next level's price (segment ds:937ah) are quoted (ds:a338h); a foreign
   city refuses silently, defense 10 and up with notice 45b2h. A tower (class 7) costs 100; other ground notice
   4592h. Too little gold (ds:20e0h + 20 * side) notice 45d7h; else the confirmation 1312:2322 decides. */
int16_t w1_offer_construction_l2h(int16_t present, const uint8_t *leader, uint8_t *quote, const uint8_t *tiles,
                                  const uint8_t *terrain, const uint8_t *cities, const uint8_t *prices,
                                  const uint8_t *players, const uint8_t *side)
{
    int16_t x, y, kind, price;
    uint16_t notice;

    if (!present) {
        return 1;
    }
    x = (int16_t)w1b_word(leader, 0, 0);
    y = (int16_t)w1b_word(leader, 0, 2);
    w1b_put(quote, 0, 6, (uint16_t)x);
    w1b_put(quote, 0, 8, (uint16_t)y);
    kind = (int16_t)w1b_word(terrain, 0,
                             (uint16_t)(2 * (w1b_word(tiles, 0, (uint16_t)(0xda * y + 2 * x + 0x42)) & 0x7f)));
    w1b_put(quote, 0, 4, (uint16_t)kind);
    if (kind != 10 && kind != 7) {
        notice = W1C_ADDR(0x4592, 0x39f0);
        goto refuse;
    }
    if (kind == 10) {
        int found = 0;
        int16_t i = 0;
        const uint8_t *city;
        int16_t defense;

        while (i < 80) {
            int16_t cx = (int16_t)w1b_word(cities, 0, (uint16_t)(100 * i));
            int16_t cy = (int16_t)w1b_word(cities, 0, (uint16_t)(100 * i + 2));

            if ((cx == x || cx == (int16_t)(x - 1)) && (cy == y || cy == (int16_t)(y - 1))) {
                found = 1;
            }
            ++i;
            if (found) {
                break;
            }
        }
        w1b_put(quote, 0, 2, (uint16_t)(i - 1));
        city = cities + 100 * (i - 1);
        defense = (int8_t)city[0x18];
        w1b_put(quote, 0, 10, (uint16_t)defense);
        w1b_put(quote, 0, 0, w1b_word(prices, 0, (uint16_t)(2 * defense + 2)));
        if ((int8_t)city[0x19] != (int8_t)side[0]) {
            return 0;
        }
        if (defense >= 10) {
            notice = W1C_ADDR(0x45b2, 0x3a10);
            goto refuse;
        }
    } else {
        w1b_put(quote, 0, 0, 100);
    }
    price = (int16_t)w1b_word(quote, 0, 0);
    if ((int16_t)w1b_word(players, 0, (uint16_t)(20 * (int16_t)w1b_word(side, 0, 0))) < price) {
        notice = W1C_ADDR(0x45d7, 0x3a35);
        goto refuse;
    }
    return W1C_CALL(w1c_confirm_build_l2h)(kind, (int16_t)w1b_word(quote, 0, 10), price);
refuse:
    W1C_CALL(w1c_war_notice_r10a)(notice);
    W1C_CALL(w1c_redraw_panel_r10a)();
    return 0;
}

/* 2c41:0144. Build confirmed: a city quote (ds:a33ch = 10) raises city ds:a33ah's defense byte (notice 45f8h);
   otherwise the quoted tile (map segment 409dh in the listing) becomes the side's tower (low seven bits side + 2),
   the view is redrawn (1a12:0214) and notice 4619h shows. The quoted price ds:a338h leaves the side's gold. */
void w1_build_fortification_l2h(const uint8_t *quote, uint8_t *cities, uint8_t *tiles, uint8_t *players,
                                const uint8_t *side)
{
    uint16_t notice;
    uint16_t who = w1b_word(side, 0, 0);
    uint16_t gold_at = (uint16_t)(20 * who);

    if (w1b_word(quote, 0, 4) == 10) {
        ++cities[(uint16_t)(100 * w1b_word(quote, 0, 2)) + 0x18];
        notice = W1C_ADDR(0x45f8, 0x3a56);
    } else {
        uint16_t at = (uint16_t)(0xda * w1b_word(quote, 0, 8) + 2 * w1b_word(quote, 0, 6) + 0x42);

        w1b_put(tiles, 0, at, (uint16_t)((w1b_word(tiles, 0, at) & 0xff80) | (uint16_t)(who + 2)));
        W1C_CALL(w1c_redraw_tactical_view_g5)();
        notice = W1C_ADDR(0x4619, 0x3a77);
    }
    W1C_CALL(w1c_war_notice_r10a)(notice);
    w1b_put(players, 0, gold_at, (uint16_t)(w1b_word(players, 0, gold_at) - w1b_word(quote, 0, 0)));
    W1C_CALL(w1c_redraw_panel_r10a)();
}
