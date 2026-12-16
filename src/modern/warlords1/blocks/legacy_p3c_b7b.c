#include <stdint.h>
#include "block_edition.h"
#include <stdio.h>
#include <string.h>

#include "block_hooks.h"
#include "block_words.h"
#include "hero_recruitment.h"
#include "hooks_r10c.h"
#include "hooks_r7_g5.h"
#include "hooks_r7_g8.h"
#include "hooks_r8b.h"

/* Block-form wrappers (lane 4B, retail 2.10) over the live hero recruitment (segment 2cad). The offer is the
   word block from ds:a344h (existing-hero flag, city, far pointer to the recruit, x, y); the army records (24
   bytes, W1Army) are in the segment 38f4h of the load image (Ghidra 48f4h) behind ds:9370h and the far pointers
   store; `tiles` is the map from offset 42h behind the literal segment 309dh (409dh in the listing). The
   retail dialogs and redraws that the live code leaves to its caller are placed by the live code's seam
   (hero_recruitment.h) in the original's order. */

#define ARMY_SEGMENT_P3C7 W1C_ARMY_SEG

W1C_CALLEE(void, w1c_notice_p3c7, (uint8_t *text));
W1C_CALLEE_HOOK(void, w1c_errand_p3c7, (uint16_t offset, uint16_t segment)) /* 1d88:1c60 */

static W1SavedGame hero_game_p3c7;
static W1HeroRules hero_rules_p3c7;
static W1HeroOffer hero_offer_p3c7;

#define HERO_BLOCKS_P3C7                                                                                         \
    uint8_t *side, const uint8_t *human, const uint8_t *turn, uint8_t *active, uint8_t *names, uint8_t *cities, \
        const uint8_t *corner, uint8_t *water, uint8_t *group, uint8_t *armies, uint8_t *tiles, uint8_t *offer, \
        uint8_t *price, uint8_t *supervisor, uint8_t *players, uint8_t *count, const uint8_t *entourage,         \
        const uint8_t *templates, uint8_t *upkeep, uint8_t *rng, const uint8_t *left, const uint8_t *right, const uint8_t *top, const uint8_t *bottom, \
        const uint8_t *strings

typedef struct {
    const uint8_t *side, *human, *left, *right, *top, *bottom;
    uint8_t *armies, *offer;
} HeroSeenP3c7;

static HeroSeenP3c7 seen_p3c7;
static const W1Army *const unseen_p3c7 = (const W1Army *)(uintptr_t)1;

static uint32_t load_rng_p3c7(const uint8_t *rng)
{
    return (uint32_t)w1b_word(rng, 0, 0) | (uint32_t)w1b_word(rng, 0, 2) << 16;
}

static void store_rng_p3c7(uint8_t *rng, uint32_t state)
{
    w1b_put(rng, 0, 0, (uint16_t)state);
    w1b_put(rng, 0, 2, (uint16_t)(state >> 16));
}

static int human_p3c7(const uint8_t *human, const uint8_t *side)
{
    return (int16_t)w1b_word(human, 0, (uint16_t)(2 * w1b_word(side, 0, 0))) == 1;
}

/* The game's state as the blocks hold it. */
static void load_hero_p3c7(HERO_BLOCKS_P3C7)
{
    W1SavedGame *game = &hero_game_p3c7;
    W1HeroOffer *live = &hero_offer_p3c7;
    int i;

    (void)group;
    (void)rng;

    game->production.player = (int16_t)w1b_word(side, 0, 0);
    for (i = 0; i < 8; ++i) {
        game->diplomacy.human[i] = (int16_t)w1b_word(human, 0, (uint16_t)(2 * i));
    }
    game->turn = (int16_t)w1b_word(turn, 0, 0);
    memcpy(game->inventory.hero_active, active, sizeof game->inventory.hero_active);
    memcpy(game->hero_name_bytes, names, sizeof game->hero_name_bytes);
    memcpy(game->production.cities, cities, sizeof game->production.cities);
    for (i = 0; i < 4; ++i) {
        game->production.city_tile_dx[i] = (int16_t)w1b_word(corner, 0, (uint16_t)(2 * i));
        game->production.city_tile_dy[i] = (int16_t)w1b_word(corner, 0, (uint16_t)(8 + 2 * i));
    }
    game->production.armies = (W1Army *)(void *)armies;
    game->production.high_water = (int16_t)w1b_word(water, 0, 0);
    for (i = 0; i < 8; ++i) {
        game->production.found_group[i] = unseen_p3c7;
    }
    game->production.tiles = (uint16_t *)(void *)tiles;
    memcpy(game->player_records, players, sizeof game->player_records);
    game->inventory.hero_count = (int16_t)w1b_word(count, 0, 0);
    for (i = 0; i < 8; ++i) {
        game->production.upkeep[i] = (int16_t)w1b_word(upkeep, 0, (uint16_t)(2 * i));
        hero_rules_p3c7.entourage_counts[i] = (int16_t)w1b_word(entourage, 0, (uint16_t)(2 * i));
    }
    memcpy(hero_rules_p3c7.templates, templates, sizeof hero_rules_p3c7.templates);
    live->existing_hero = (int16_t)w1b_word(offer, 0, 0);
    live->city = (int16_t)w1b_word(offer, 0, 2);
    live->recruit = (W1Army *)(void *)(armies + w1b_word(offer, 0, 4));
    live->x = (int16_t)w1b_word(offer, 0, 8);
    live->y = (int16_t)w1b_word(offer, 0, 10);
    live->price = (int16_t)w1b_word(price, 0, 0);
    live->supervisor = (int16_t)w1b_word(supervisor, 0, 0);
    seen_p3c7.side = side;
    seen_p3c7.human = human;
    seen_p3c7.left = left;
    seen_p3c7.right = right;
    seen_p3c7.top = top;
    seen_p3c7.bottom = bottom;
    seen_p3c7.armies = armies;
    seen_p3c7.offer = offer;
    (void)strings;
}

/* What the live code changed, written back. */
static void store_hero_p3c7(uint8_t *active, uint8_t *names, uint8_t *water, uint8_t *group, uint8_t *armies,
                            uint8_t *offer, uint8_t *price, uint8_t *supervisor, uint8_t *players, uint8_t *count,
                            uint8_t *upkeep)
{
    W1SavedGame *game = &hero_game_p3c7;
    W1HeroOffer *live = &hero_offer_p3c7;
    int i;

    memcpy(active, game->inventory.hero_active, sizeof game->inventory.hero_active);
    memcpy(names, game->hero_name_bytes, sizeof game->hero_name_bytes);
    w1b_put(water, 0, 0, (uint16_t)game->production.high_water);
    if (game->production.found_group[0] != unseen_p3c7) {
        for (i = 0; i < 8; ++i) {
            const W1Army *found = game->production.found_group[i];

            w1b_put(group, 0, (uint16_t)(4 * i), (uint16_t)(found ? (const uint8_t *)found - armies : 0));
            w1b_put(group, 0, (uint16_t)(4 * i + 2), found ? ARMY_SEGMENT_P3C7 : 0);
        }
    }
    memcpy(players, game->player_records, sizeof game->player_records);
    w1b_put(count, 0, 0, (uint16_t)game->inventory.hero_count);
    for (i = 0; i < 8; ++i) {
        w1b_put(upkeep, 0, (uint16_t)(2 * i), (uint16_t)game->production.upkeep[i]);
    }
    w1b_put(offer, 0, 0, (uint16_t)live->existing_hero);
    w1b_put(offer, 0, 2, (uint16_t)live->city);
    if ((const uint8_t *)live->recruit != armies + w1b_word(offer, 0, 4)) {
        w1b_put(offer, 0, 4, (uint16_t)((const uint8_t *)live->recruit - armies));
        w1b_put(offer, 0, 6, ARMY_SEGMENT_P3C7);
    }
    w1b_put(offer, 0, 8, (uint16_t)live->x);
    w1b_put(offer, 0, 10, (uint16_t)live->y);
    w1b_put(price, 0, 0, (uint16_t)live->price);
    w1b_put(supervisor, 0, 0, (uint16_t)live->supervisor);
}

/* Settlement begins: the review is prepared (16c7:0150 with 1, 0). */
static void settling_p3c7(void *context)
{
    (void)context;
    W1C_CALL(w1c_prepare_review_g8)(1, 0);
}

/* The companions rolled: a human side's notice names the count (the format at ds:65e8h, formatted here). */
static void entourage_p3c7(void *context, int16_t count)
{
    uint8_t text[80];

    (void)context;
    if (!human_p3c7(seen_p3c7.human, seen_p3c7.side)) {
        return;
    }
    memset(text, 0, sizeof text);
    (void)snprintf((char *)text, sizeof text, "And the hero brings %d allies!", count);
    W1C_CALL(w1c_notice_p3c7)(text);
}

/* A computer hero with companions goes on its errand (1d88:1c60 with the recruit's far pointer). */
static void errand_p3c7(void *context, W1Army *hero)
{
    (void)context;
    W1C_CALL(w1c_errand_p3c7)((uint16_t)((const uint8_t *)hero - seen_p3c7.armies),
                              w1b_word(seen_p3c7.offer, 0, 6));
}

/* The recruit stands in its city: a human side's view is redrawn when the square is inside the bounds
   (words ds:b712h, b6f6h, ad60h, d1cah: left, right, top, bottom). */
static void placed_p3c7(void *context, const W1HeroOffer *offer)
{
    (void)context;
    if (human_p3c7(seen_p3c7.human, seen_p3c7.side) && (int16_t)w1b_word(seen_p3c7.left, 0, 0) < offer->x &&
        offer->x < (int16_t)w1b_word(seen_p3c7.right, 0, 0) && (int16_t)w1b_word(seen_p3c7.top, 0, 0) < offer->y &&
        offer->y < (int16_t)w1b_word(seen_p3c7.bottom, 0, 0)) {
        (void)W1C_CALL(w1c_redraw_tactical_view_g5)();
    }
}

static const W1HeroSeam seam_p3c7 = {0, placed_p3c7, settling_p3c7, entourage_p3c7, errand_p3c7, NULL, NULL};

W1C_CALLEE_HOOK(void, w1c_paid_offer_p3c7, (int16_t city, int16_t price))
W1C_CALLEE_HOOK(void, w1c_register_hero_p3c7, (uint16_t name))

static void present_offer_p3c7(void *context, const W1HeroOffer *offer)
{
    uint16_t record = (uint16_t)(W1C_ADDR(0x4632, 0x3a90) + 100 * offer->city);
    uint8_t text[50] = {0};
    (void)context;
    W1C_CALL(w1c_prepare_review_g8)(0, 0);
    W1C_CALL(w1c_draw_strategic_map_g8)(record, 0);
    W1C_CALL(w1c_finish_review_g8)();
    if (offer->decision == W1_HERO_NAME) {
        W1C_CALL(w1c_sprintf_r10c)(text, W1C_ADDR(0x65a6, 0x5a04), (uint16_t)(record + 4));
        W1C_CALL(w1c_notice_r10c)(text);
        W1C_CALL(w1c_prepare_review_g8)(1, 1);
        W1C_CALL(w1c_redraw_panel_r10a)();
    } else {
        W1C_CALL(w1c_paid_offer_p3c7)(offer->city, offer->price);
    }
}

/* Retail rolls a name after selecting a city. Demo uses the name at
   5a1b for a computer recruit and goes straight to the human dialog. */
static void name_recruit_p3c7(void *context, int human, uint32_t *state)
{
    uint8_t *rng = context;
    store_rng_p3c7(rng, *state);
    if (human) W1C_CALL(w1c_open_dialog_r10a)(7);
    else {
#ifdef W1C_DEMO_102
        W1C_CALL(w1c_register_hero_p3c7)(0x5a1b);
#else
        W1C_CALL(w1c_generate_hero_name_r8b)();
        W1C_CALL(w1c_register_hero_p3c7)(0xa880);
#endif
    }
    *state = load_rng_p3c7(rng);
}

/* 2cad:0006. Live offer through the decision to open a prompt or register a hero.
   Registration itself is a separate comparison at 2cad:0438. */
int16_t w1b_offer_hero(const uint8_t *side, const uint8_t *human, const uint8_t *difficulty,
                       const uint8_t *turn, const uint8_t *surrender, const uint8_t *counts,
                       const uint8_t *cities, const uint8_t *players, const uint8_t *classes,
                       const uint8_t *water, uint8_t *armies, uint8_t *offer, uint8_t *price,
                       uint8_t *count, uint8_t *rng)
{
    W1SavedGame *game = &hero_game_p3c7;
    W1HeroOffer live = {0};
    W1HeroSeam seam = {rng, NULL, NULL, NULL, NULL, present_offer_p3c7, name_recruit_p3c7};
    uint32_t state = load_rng_p3c7(rng);
    int16_t result;

    game->production.player = (int16_t)w1b_word(side, 0, 0);
    game->turn = (int16_t)w1b_word(turn, 0, 0);
    game->surrender_offered = (int16_t)w1b_word(surrender, 0, 0);
    game->production.high_water = (int16_t)w1b_word(water, 0, 0);
    game->production.armies = (W1Army *)(void *)armies;
    game->inventory.hero_count = (int16_t)w1b_word(count, 0, 0);
    memcpy(game->diplomacy.human, human, sizeof game->diplomacy.human);
    memcpy(game->difficulty, difficulty, sizeof game->difficulty);
    memcpy(game->city_counts, counts, sizeof game->city_counts);
    memcpy(game->production.cities, cities, sizeof game->production.cities);
    memcpy(game->player_records, players, sizeof game->player_records);
    memcpy(hero_rules_p3c7.movement_classes, classes, sizeof hero_rules_p3c7.movement_classes);
    live.existing_hero = (int16_t)w1b_word(offer, 0, 0);
    live.city = (int16_t)w1b_word(offer, 0, 2);
    live.price = (int16_t)w1b_word(price, 0, 0);
    w1_hero_seam = &seam;
    result = w1_offer_hero(W1C_GAME_EDITION, game, &hero_rules_p3c7, &live, NULL, &state);
    w1_hero_seam = NULL;
    w1b_put(offer, 0, 0, (uint16_t)live.existing_hero);
    w1b_put(offer, 0, 2, (uint16_t)live.city);
    w1b_put(price, 0, 0, (uint16_t)live.price);
    w1b_put(count, 0, 0, (uint16_t)game->inventory.hero_count);
    store_rng_p3c7(rng, state);
    return result;
}

/* 2cad:030e. Settles a paid hire for the recruit the offer names: the price leaves the side's gold, the hero
   count grows, and an existing hero may bring companions. The live answer, with the review preparation first,
   the count notice for a human side and the computer hero's errand as the original orders them. */
void w1b_settle_hero_hire(HERO_BLOCKS_P3C7)
{
    uint32_t state = load_rng_p3c7(rng);

    load_hero_p3c7(side, human, turn, active, names, cities, corner, water, group, armies, tiles, offer, price,
                   supervisor, players, count, entourage, templates, upkeep, rng, left, right, top, bottom, strings);
    w1_hero_seam = &seam_p3c7;
    w1_settle_hero_hire(W1C_GAME_EDITION, &hero_game_p3c7, &hero_rules_p3c7, &hero_offer_p3c7, NULL, &state);
    w1_hero_seam = NULL;
    store_hero_p3c7(active, names, water, group, armies, offer, price, supervisor, players, count, upkeep);
    store_rng_p3c7(rng, state);
}

/* 2cad:0438. Registers the hero `name` and stands the recruit in the offered city: the live answer. The notice
   6624h shows first for the special name (ds:2080h is set by the live code). */
void w1b_create_named_hero(const uint8_t *name, HERO_BLOCKS_P3C7)
{
    uint32_t state = load_rng_p3c7(rng);

    load_hero_p3c7(side, human, turn, active, names, cities, corner, water, group, armies, tiles, offer, price,
                   supervisor, players, count, entourage, templates, upkeep, rng, left, right, top, bottom, strings);
    if (strcmp((const char *)name, "SUPERVISOR") == 0) {
        W1C_CALL(w1c_notice_p3c7)((uint8_t *)strings);
    }
    w1_hero_seam = &seam_p3c7;
    w1_create_named_hero(W1C_GAME_EDITION, &hero_game_p3c7, &hero_rules_p3c7, &hero_offer_p3c7, (const char *)name,
                         NULL, &state);
    w1_hero_seam = NULL;
    store_hero_p3c7(active, names, water, group, armies, offer, price, supervisor, players, count, upkeep);
    store_rng_p3c7(rng, state);
}
