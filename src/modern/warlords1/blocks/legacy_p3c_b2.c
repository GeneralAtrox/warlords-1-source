#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "block_io.h"
#include "block_words.h"
#include "hooks_r10a.h"
#include "hooks_r6_g3.h"
#include "player_search.h"
#include "site_orders.h"

/* Block-form wrappers (lane 4B group A, retail 2.10) over the live guardian, ally and temple functions. Army
   records are 24 bytes (W1Army's layout) in segment 38f4h (48f4h in the listing); far pointers to them, such as
   the hero ds:b2b6h, the leader ds:b2e2h and the eight group slots ds:b2bah, are followed with w1_dos_pointer.
   `rng` is the C run-time generator state at ds:8fa2h that the live dice share with 1b90:0026. */

#define ARMY_SEGMENT_P3C2 W1C_ARMY_SEG

_Static_assert(sizeof(W1Army) == 24, "army record");
_Static_assert(sizeof(W1ItemRecord) == 30, "item record");
_Static_assert(sizeof(W1SiteRecord) == 28, "site record");

static uint32_t load_rng_p3c2(const uint8_t *rng)
{
    return (uint32_t)w1b_word(rng, 0, 0) | (uint32_t)w1b_word(rng, 0, 2) << 16;
}

static void store_rng_p3c2(uint8_t *rng, uint32_t state)
{
    w1b_put(rng, 0, 0, (uint16_t)state);
    w1b_put(rng, 0, 2, (uint16_t)(state >> 16));
}

/* The army record a 4-byte far pointer cell names (offset, segment), or NULL for 0:0. */
static W1Army *far_army_p3c2(const uint8_t *cell)
{
    uint16_t offset = w1b_word(cell, 0, 0), segment = w1b_word(cell, 0, 2);

    if (offset == 0 && segment == 0) {
        return NULL;
    }
    return (W1Army *)w1_dos_pointer(segment, offset);
}

/* 307e:07d6. The guardian's attack on the hero (far pointer ds:b2b6h) at the near site record `site`: the live
   w1_guardian_kills_hero lists the hero's items (2e03:0000's query 2 on the 14 items at ds:217eh among the first
   ds:acc8h armies), counts the armies on the hero's tile and rolls 1d100 against the guardian strength table
   ds:2442h. The carried list goes back to its globals: count ds:a86ah, ids ds:a97ah, name pointers ds:ae34h. */
int16_t w1b_guardian_kills_hero(const uint8_t *site, const uint8_t *hero_cell, const uint8_t *items,
                                const uint8_t *count, uint8_t *armies, const uint8_t *strengths, uint8_t *rng,
                                uint8_t *list_count, uint8_t *ids, uint8_t *names)
{
    static W1SavedGame game;
    W1BattleState war;
    W1SiteSearch search;
    W1SiteRecord record;
    int16_t killed;
    uint32_t state = load_rng_p3c2(rng);
    const W1ObjectList *list = &game.inventory.list;

    memset(&war, 0, sizeof war);
    memset(&search, 0, sizeof search);
    memcpy(game.inventory.items, items, sizeof game.inventory.items);
    memcpy(&record, site, sizeof record);
    game.production.armies = (W1Army *)(void *)armies;
    game.production.high_water = (int16_t)w1b_word(count, 0, 0);
    war.edition = W1C_GAME_EDITION;
    war.game = &game;
    search.hero = far_army_p3c2(hero_cell);
    search.guardian_strengths = (const int16_t *)(const void *)strengths;
    killed = w1_guardian_kills_hero(&war, &search, &record, &state);
    store_rng_p3c2(rng, state);
    for (int i = 0; i < list->count; ++i) {
        w1b_put(ids, 0, (uint16_t)(2 * i), (uint16_t)list->ids[i]);
        w1b_put(names, 0, (uint16_t)(2 * i), (uint16_t)(W1C_ADDR(0x217e, 0x187a) + 30 * list->ids[i]));
    }
    w1b_put(list_count, 0, 0, (uint16_t)list->count);
    return killed;
}

/* 307e:1320. Places an ally of template `type` (24-byte records behind the segment word ds:939eh) at or near
   (x, y) for the side ds:7ea6h: the live w1_place_site_ally runs find_army (group table ds:af36h), the tile
   owner bits of the map behind ds:939ah, allocate_army_slot (high water ds:acc8h), the side's upkeep (ds:20beh)
   and the occupied and owner bits. Returns the new army's far pointer, 0:0 after ten rejected tiles. */
uint32_t w1b_place_site_ally(int16_t type, int16_t x, int16_t y, uint8_t *tiles, uint8_t *armies, uint8_t *count,
                             uint8_t *group, const uint8_t *side, uint8_t *upkeep, const uint8_t *templates,
                             uint8_t *rng)
{
    static W1Production world;
    W1Army *pool = (W1Army *)(void *)armies;
    W1Army *ally;
    uint32_t state = load_rng_p3c2(rng);

    memset(&world, 0, sizeof world);
    world.armies = pool;
    world.tiles = (uint16_t *)(void *)tiles;
    world.high_water = (int16_t)w1b_word(count, 0, 0);
    world.player = (int16_t)w1b_word(side, 0, 0);
    for (int i = 0; i < 8; ++i) {
        world.upkeep[i] = (int16_t)w1b_word(upkeep, 0, (uint16_t)(2 * i));
    }
    ally = w1_place_site_ally(&world, (const W1Army *)(const void *)templates, type, x, y, &state);
    store_rng_p3c2(rng, state);
    for (int i = 0; i < 8; ++i) {
        w1b_put(upkeep, 0, (uint16_t)(2 * i), (uint16_t)world.upkeep[i]);
    }
    for (int i = 0; i < 8; ++i) {
        const W1Army *found = world.found_group[i];

        w1b_put(group, 0, (uint16_t)(4 * i), (uint16_t)(found ? (found - pool) * 24 : 0));
        w1b_put(group, 0, (uint16_t)(4 * i + 2), (uint16_t)(found ? ARMY_SEGMENT_P3C2 : 0));
    }
    w1b_put(count, 0, 0, (uint16_t)world.high_water);
    if (!ally) {
        return 0;
    }
    return (uint32_t)ARMY_SEGMENT_P3C2 << 16 | (uint16_t)((ally - pool) * 24);
}

/* 307e:0ad5's display: notice 7994h, the caption for the number of armies newly blessed, then the panel. Also the
   temple of the Search dispatcher 307e:000c. */
void w1b_bless_captions_p3c2(int16_t blessed)
{
    W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0x7994, 0x6e66));
    if (blessed == 0) {
        (void)W1C_CALL(w1c_sprintf0_g3)(W1C_ADDR(0xad0e, 0x9fac), W1C_ADDR(0x79ca, 0x6e9c));
    } else if (blessed == 1) {
        (void)W1C_CALL(w1c_sprintf0_g3)(W1C_ADDR(0xad0e, 0x9fac), W1C_ADDR(0x7a06, 0x6ed8));
    } else {
        (void)W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xad0e, 0x9fac), W1C_ADDR(0x7a42, 0x6f14), (uint16_t)blessed);
    }
    W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0xad0e, 0x9fac));
    W1C_CALL(w1c_redraw_panel_r10a)();
}

/* 307e:0ad5. The temple: the live w1_bless_selected_armies on the leader (ds:b2e2h) or, with a group (ds:377ch),
   the eight slots ds:b2bah, with the temple's notices. */
int16_t w1b_bless_selected_armies(int16_t site, const uint8_t *leader, const uint8_t *slots, const uint8_t *group)
{
    W1Selection selection;

    memset(&selection, 0, sizeof selection);
    selection.leader = far_army_p3c2(leader);
    for (int i = 0; i < 8; ++i) {
        selection.slot[i] = far_army_p3c2(slots + 4 * i);
    }
    selection.group_active = (int16_t)w1b_word(group, 0, 0);
    w1b_bless_captions_p3c2(w1_bless_selected_armies(&selection, site));
    return 1;
}
