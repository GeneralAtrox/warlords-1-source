#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "block_words.h"
#include "hooks_r10a.h"
#include "hooks_r6_g3.h"
#include "ruin_encounter.h"

/* Block-form wrappers (lane 4B, retail 2.10) over the live ruin, site and hero functions. `hero` is the army
   record behind the far pointer ds:b2b6 (24 bytes, W1Army's layout); `rng` is the C run-time generator state at
   ds:8fa2h, which the live dice share with 1b90:0026; `tiles` is the map behind the segment word ds:939ah from
   offset 42h (109 words a row). Hero names are 20-byte rows at ds:cc88h indexed by the army's serial word. */

W1C_CALLEE_HOOK(int16_t, w1c_sprintf3_p3c, (uint16_t destination, uint16_t format, uint16_t first, uint16_t second,
                                            uint16_t third))

static uint32_t load_rng_p3c(const uint8_t *rng)
{
    return (uint32_t)w1b_word(rng, 0, 0) | (uint32_t)w1b_word(rng, 0, 2) << 16;
}

static void store_rng_p3c(uint8_t *rng, uint32_t state)
{
    w1b_put(rng, 0, 0, (uint16_t)state);
    w1b_put(rng, 0, 2, (uint16_t)(state >> 16));
}

static uint16_t hero_name_p3c(const W1Army *hero)
{
    return (uint16_t)(W1C_ADDR(0xcc88u, 0xbeb4u) + W1C_ADDR(0x14u, 0x12u) * (uint16_t)hero->serial);
}

static void mark_searched_p3c(uint8_t *tiles, const W1Army *hero)
{
    uint16_t at = (uint16_t)(0xda * (uint16_t)hero->y + 2 * (uint16_t)hero->x);

    w1b_put(tiles, 0, at, (uint16_t)(w1b_word(tiles, 0, at) | 0x8000u));
}

/* 307e:0911. The altar dialog's accept callback: the live answer, then the caption and the searched mark. */
void w1b_pray_at_altar(uint8_t *hero_bytes, uint8_t *tiles, uint8_t *rng)
{
    W1PlayerOrders orders;
    W1Army *hero = (W1Army *)(void *)hero_bytes;
    uint32_t state = load_rng_p3c(rng);

    memset(&orders, 0, sizeof orders);
    orders.edition = W1C_GAME_EDITION;
    orders.rng = &state;
    orders.hero = hero;
    if (w1_pray_at_altar(&orders))
        (void)W1C_CALL(w1c_sprintf2_g3)(W1C_ADDR(0xad0e, 0x9fac), W1C_ADDR(0x7902, 0x6dd4), hero_name_p3c(hero), (uint16_t)(int16_t)hero->strength);
    else
        (void)W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xad0e, 0x9fac), W1C_ADDR(0x7930, 0x6e02), hero_name_p3c(hero));
    store_rng_p3c(rng, state);
    mark_searched_p3c(tiles, hero);
    W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0xad0e, 0x9fac));
}

/* 307e:09d4. The throne dialog's accept callback; the caption names the direction from the word table ds:78feh
   ("decreases", "increases") and the new strength. */
void w1b_sit_on_throne(uint8_t *hero_bytes, uint8_t *tiles, uint8_t *rng, const uint8_t *ranks)
{
    W1PlayerOrders orders;
    int16_t change;
    W1Army *hero = (W1Army *)(void *)hero_bytes;
    uint32_t state = load_rng_p3c(rng);

    memset(&orders, 0, sizeof orders);
    orders.edition = W1C_GAME_EDITION;
    orders.rng = &state;
    orders.hero = hero;
    change = w1_sit_on_throne(&orders);
    if (change)
        (void)W1C_CALL(w1c_sprintf3_p3c)(W1C_ADDR(0xad0e, 0x9fac), W1C_ADDR(0x797c, 0x6e4e), hero_name_p3c(hero), w1b_word(ranks, 0, change > 0 ? 2 : 0),
                                         (uint16_t)(int16_t)hero->strength);
    else
        (void)W1C_CALL(w1c_sprintf0_g3)(W1C_ADDR(0xad0e, 0x9fac), W1C_ADDR(0x7944, 0x6e16));
    store_rng_p3c(rng, state);
    mark_searched_p3c(tiles, hero);
    W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0xad0e, 0x9fac));
}
