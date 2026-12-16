#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "block_io.h"
#include "block_words.h"
#include "hooks_r10a.h"
#include "hooks_r6_g3.h"
#include "player_search.h"
#include "seer_advice.h"

/* Block-form wrappers (lane 4B group A, retail 2.10) over the live Seer answers and the Library. Each original
   ends with 307e:153b(1, 4): the live w1_spend_search_movement on the hero (far pointer ds:b2b6h) with the group
   flag ds:377ch and group movement ds:b716h. Captions are formatted into ds:ad0eh. DGROUP strings and tables the
   C reads (declared as keep() globals) are reached with w1_near_pointer. */

W1C_CALLEE(int16_t, w1c_sprintf3_p3c, (uint16_t destination, uint16_t format, uint16_t first, uint16_t second,
                                       uint16_t third));

static uint16_t dgroup_word_p3c2(uint16_t address)
{
    const uint8_t *p = (const uint8_t *)w1_near_pointer(address);

    return p ? (uint16_t)(p[0] | (uint16_t)p[1] << 8) : 0;
}

static void spend_hero_p3c2(W1Army *hero, const uint8_t *group, uint8_t *group_moves, int16_t cost)
{
    W1Selection selection;

    memset(&selection, 0, sizeof selection);
    selection.group_active = (int16_t)w1b_word(group, 0, 0);
    selection.group_moves = (int16_t)w1b_word(group_moves, 0, 0);
    w1_spend_search_movement(&selection, hero, cost);
    w1b_put(group_moves, 0, 0, (uint16_t)selection.group_moves);
}

static void clear_advice_p3c2(W1SeerAdvice *advice)
{
    memset(advice, 0, sizeof *advice);
    advice->item = advice->site = advice->city = advice->side = -1;
    advice->contents = advice->location = -1;
}

/* 307e:0fa2. Seer answer for site `id` (28-byte records at ds:7ec6h, map behind ds:939ah): the live w1_reveal_site,
   then the guardian caption (names ds:242eh), the contents caption (texts ds:7c82h) and, for an artifact, its name
   (30-byte item records at ds:217eh). */
int16_t w1b_reveal_site(int16_t id, const uint8_t *sites, const uint8_t *tiles, uint8_t *hero, const uint8_t *group,
                        uint8_t *group_moves)
{
    static W1SavedGame game;
    W1SeerAdvice advice;

    memcpy(game.inventory.sites, sites, sizeof game.inventory.sites);
    game.production.tiles = (uint16_t *)(void *)tiles;
    clear_advice_p3c2(&advice);
    w1_reveal_site(&game, &advice, id);
    if (advice.guardian == 0) {
        (void)W1C_CALL(w1c_sprintf0_g3)(W1C_ADDR(0xad0e, 0x9fac), W1C_ADDR(0x7c94, 0x7166));
    } else if (advice.guardian == -1) {
        (void)W1C_CALL(w1c_sprintf0_g3)(W1C_ADDR(0xad0e, 0x9fac), W1C_ADDR(0x7cad, 0x717f));
    } else {
        (void)W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xad0e, 0x9fac), W1C_ADDR(0x7ccb, 0x719d), dgroup_word_p3c2((uint16_t)(W1C_ADDR(0x242e, 0x1b2a) + 2 * advice.guardian)));
    }
    W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0xad0e, 0x9fac));
    (void)W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xad0e, 0x9fac), W1C_ADDR(0x7ce4, 0x71b6), dgroup_word_p3c2((uint16_t)(W1C_ADDR(0x7c82, 0x7154) + 2 * advice.contents)));
    W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0xad0e, 0x9fac));
    if (advice.contents == 4) {
        (void)W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xad0e, 0x9fac), W1C_ADDR(0x7ce7, 0x71b9), (uint16_t)(W1C_ADDR(0x217e, 0x187a) + 30 * advice.item));
        W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0xad0e, 0x9fac));
    }
    spend_hero_p3c2((W1Army *)(void *)hero, group, group_moves, 4);
    W1C_CALL(w1c_redraw_panel_r10a)();
    return 1;
}

/* 307e:10c8. Seer answer for item `id`: the live w1_locate_magic_item finds the nearest of the 80 cities (ds:4632h)
   to the item or its carrier (armies behind ds:939ch), or the site that holds it; the captions name the city,
   the side (texts ds:7each) or the site. */
int16_t w1b_locate_magic_item(int16_t id, const uint8_t *items, const uint8_t *sites, const uint8_t *cities,
                              uint8_t *armies, const uint8_t *count, uint8_t *hero, const uint8_t *group,
                              uint8_t *group_moves)
{
    static W1SavedGame game;
    W1SeerAdvice advice;
    uint16_t city;

    memcpy(game.inventory.items, items, sizeof game.inventory.items);
    memcpy(game.inventory.sites, sites, sizeof game.inventory.sites);
    memcpy(game.production.cities, cities, sizeof game.production.cities);
    game.production.armies = (W1Army *)(void *)armies;
    game.production.high_water = (int16_t)w1b_word(count, 0, 0);
    clear_advice_p3c2(&advice);
    w1_locate_magic_item(&game, &advice, id);
    city = (uint16_t)(W1C_ADDR(0x4636, 0x3a94) + 100 * advice.city);
    (void)W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xad0e, 0x9fac), W1C_ADDR(0x7cef, 0x71c1), (uint16_t)(W1C_ADDR(0x217e, 0x187a) + 30 * id));
    W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0xad0e, 0x9fac));
    switch (advice.location) {
    case 0:
        (void)W1C_CALL(w1c_sprintf0_g3)(W1C_ADDR(0xad0e, 0x9fac), W1C_ADDR(0x7d07, 0x71d9));
        break;
    case 1:
        (void)W1C_CALL(w1c_sprintf2_g3)(W1C_ADDR(0xad0e, 0x9fac), W1C_ADDR(0x7d4e, 0x7220), dgroup_word_p3c2((uint16_t)(W1C_ADDR(0x7eac, 0x737e) + 2 * advice.side)), city);
        W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0xad0e, 0x9fac));
        break;
    case 2:
        /* Not found, the original names the record after the 40th. */
        (void)W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xad0e, 0x9fac), W1C_ADDR(0x7d77, 0x7249), (uint16_t)(W1C_ADDR(0x7eca, 0x739c) + 28 * (advice.site < 0 ? 40 : advice.site)));
        W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0xad0e, 0x9fac));
        break;
    case 3:
        (void)W1C_CALL(w1c_sprintf2_g3)(W1C_ADDR(0xad0e, 0x9fac), W1C_ADDR(0x7d2c, 0x71fe), city, dgroup_word_p3c2((uint16_t)(W1C_ADDR(0x7eac, 0x737e) + 2 * advice.side)));
        W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0xad0e, 0x9fac));
        break;
    default:
        W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0x7d82, 0x7254));
        break;
    }
    spend_hero_p3c2((W1Army *)(void *)hero, group, group_moves, 4);
    W1C_CALL(w1c_redraw_panel_r10a)();
    return 1;
}

/* A DGROUP string into a fixed field of the live Library text. */
static void copy_text_p3c2(char *out, size_t size, uint16_t address)
{
    const char *text = (const char *)w1_near_pointer(address);
    size_t n = 0;

    while (text && n + 1 < size && text[n]) {
        out[n] = text[n];
        ++n;
    }
    out[n] = 0;
}

/* The Library texts the live function formats, read from the original's DGROUP: the six captions from 7acah,
   the twelve sayings (ds:781ah), the eight regions (ds:68a4h) and the ten guardian names (ds:242eh). */
static void load_library_text_p3c2(W1LibraryText *text)
{
    static const uint16_t captions[6] = {W1C_ADDR(0x7aca, 0x6f9c), W1C_ADDR(0x7ae7, 0x6fb9), W1C_ADDR(0x7afe, 0x6fd0), W1C_ADDR(0x7b13, 0x6fe5), W1C_ADDR(0x7b2e, 0x7000), W1C_ADDR(0x7b40, 0x7012)};

    memset(text, 0, sizeof *text);
    copy_text_p3c2(text->intro[0], sizeof text->intro[0], W1C_ADDR(0x7a84, 0x6f56));
    copy_text_p3c2(text->intro[1], sizeof text->intro[1], W1C_ADDR(0x7aa1, 0x6f73));
    for (int i = 0; i < 6; ++i) {
        copy_text_p3c2(text->messages[i], sizeof text->messages[i], captions[i]);
    }
    for (int i = 0; i < 12; ++i) {
        copy_text_p3c2(text->sayings[i], sizeof text->sayings[i], dgroup_word_p3c2((uint16_t)(W1C_ADDR(0x781a, 0x6cec) + 2 * i)));
    }
    for (int i = 0; i < 8; ++i) {
        copy_text_p3c2(text->regions[i], sizeof text->regions[i], dgroup_word_p3c2((uint16_t)(W1C_ADDR(0x68a4, 0x5d0e) + 2 * i)));
    }
    for (int i = 0; i < 10; ++i) {
        copy_text_p3c2(text->guardians[i], sizeof text->guardians[i], dgroup_word_p3c2((uint16_t)(W1C_ADDR(0x242e, 0x1b2a) + 2 * i)));
    }
}

/* 307e:0ce0 on prepared orders (also the Search dispatcher's Library): the two introductions, the live
   w1_search_library_clue (d3: a saying, an item's whereabouts or a site's guardian; then four movement), and the
   clue: a saying is shown from its own text, the others from the live caption copied into ds:ad0eh. */
int16_t w1b_library_core_p3c2(W1PlayerOrders *orders)
{
    static W1LibraryText text;
    char message[96];
    int16_t clue[2];
    uint8_t *caption = (uint8_t *)w1_near_pointer(W1C_ADDR(0xad0e, 0x9fac));

    load_library_text_p3c2(&text);
    W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0x7a84, 0x6f56));
    W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0x7aa1, 0x6f73));
    (void)w1_search_library_clue(orders, &text, message, clue);
    if (clue[0] == 1) {
        W1C_CALL(w1c_war_notice_r10a)(dgroup_word_p3c2((uint16_t)(W1C_ADDR(0x781a, 0x6cec) + 2 * clue[1])));
    } else {
        /* An item in no known place leaves the caption as it was. */
        if (message[0] && caption) {
            memcpy(caption, message, strlen(message) + 1);
        }
        W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0xad0e, 0x9fac));
    }
    W1C_CALL(w1c_redraw_panel_r10a)();
    return 1;
}

/* 307e:0ce0. The Library for the hero (far pointer ds:b2b6h): items ds:217eh, sites ds:7ec6h, the view focus
   x ds:af00h and y ds:af04h for an item's region. */
int16_t w1b_search_library(uint8_t *hero, const uint8_t *items, const uint8_t *sites, const uint8_t *view_x,
                           const uint8_t *view_y, const uint8_t *group, uint8_t *group_moves, uint8_t *rng)
{
    static W1SavedGame game;
    W1PlayerOrders orders;
    uint32_t state = (uint32_t)w1b_word(rng, 0, 0) | (uint32_t)w1b_word(rng, 0, 2) << 16;

    memset(&orders, 0, sizeof orders);
    memcpy(game.inventory.items, items, sizeof game.inventory.items);
    memcpy(game.inventory.sites, sites, sizeof game.inventory.sites);
    game.view.x = (int16_t)w1b_word(view_x, 0, 0);
    game.view.y = (int16_t)w1b_word(view_y, 0, 0);
    orders.edition = W1C_GAME_EDITION;
    orders.game = &game;
    orders.rng = &state;
    orders.hero = (W1Army *)(void *)hero;
    orders.selection.group_active = (int16_t)w1b_word(group, 0, 0);
    orders.selection.group_moves = (int16_t)w1b_word(group_moves, 0, 0);
    (void)w1b_library_core_p3c2(&orders);
    w1b_put(group_moves, 0, 0, (uint16_t)orders.selection.group_moves);
    w1b_put(rng, 0, 0, (uint16_t)state);
    w1b_put(rng, 0, 2, (uint16_t)(state >> 16));
    return 1;
}
