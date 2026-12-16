#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "block_io.h"
#include "hooks_r10a.h"
#include "hooks_r10c.h"
#include "hooks_r6_g3.h"
#include "hooks_r7_g7.h"
#include "player_search.h"
#include "ruin_encounter.h"
#include "seer_advice.h"

/* Block-form wrappers (lane 4B group A, retail 2.10) over the live Search entry and ruin encounter. The game state
   is the original's DGROUP globals, reached with w1_near_pointer, and the far data they name: armies in segment
   38f4h (24-byte records, W1Army's layout), the map behind the segment word ds:939ah (words from offset 42h),
   ally templates behind ds:939eh. The wrappers load a W1SavedGame from them, run the live functions, store back
   what the original writes and make the original's display calls (pinned) in its order. */

W1C_CALLEE(int16_t, w1c_sprintf3_p3c, (uint16_t destination, uint16_t format, uint16_t first, uint16_t second,
                                       uint16_t third));
W1C_CALLEE_HOOK(void, w1c_ruin_overlay_p3c2, (int16_t x, int16_t y, int16_t flag))
W1C_CALLEE_HOOK(void, w1c_deselect_p3c2, (int16_t redraw_tile, int16_t erase_marker, int16_t redraw_panel))

int16_t w1b_library_core_p3c2(W1PlayerOrders *orders);
void w1b_bless_captions_p3c2(int16_t blessed);

#define ARMIES_P3C2B W1C_ARMY_SEG

static W1SavedGame game_p3c2b;
static W1PlayerRules rules_p3c2b;

static uint16_t word_p3c2b(uint16_t address)
{
    const uint8_t *p = (const uint8_t *)w1_near_pointer(address);

    return p ? (uint16_t)(p[0] | (uint16_t)p[1] << 8) : 0;
}

static void put_p3c2b(uint16_t address, uint16_t value)
{
    uint8_t *p = (uint8_t *)w1_near_pointer(address);

    if (p) {
        p[0] = (uint8_t)value;
        p[1] = (uint8_t)(value >> 8);
    }
}

/* Copies between a DGROUP block and C memory; a global the spec does not declare is left alone. */
static void copy_in_p3c2b(void *out, uint16_t address, size_t size)
{
    const void *p = w1_near_pointer(address);

    if (p) {
        memcpy(out, p, size);
    }
}

static void copy_out_p3c2b(uint16_t address, const void *in, size_t size)
{
    void *p = w1_near_pointer(address);

    if (p) {
        memcpy(p, in, size);
    }
}

static W1Army *far_army_p3c2b(uint16_t cell)
{
    uint16_t offset = word_p3c2b(cell), segment = word_p3c2b((uint16_t)(cell + 2));

    return offset || segment ? (W1Army *)w1_dos_pointer(segment, offset) : NULL;
}

/* The game state of the Search entry: map, armies, high water ds:acc8h, side ds:7ea6h, upkeep ds:20beh, gold
   (20-byte side records from ds:20deh), items ds:217eh, sites ds:7ec6h, hero registrations ds:65beh and count
   ds:b8c4h, Seer and Oracle flags ds:2478h/247ah, view focus ds:af00h/af04h, terrain classes ds:3934h, the
   selection (leader ds:b2e2h, slots ds:b2bah, group flag ds:377ch, group movement ds:b716h), hero ds:b2b6h and
   the run-time generator ds:8fa2h. The ruin alone (search 0) reads neither the terrain, the flags, the view nor
   the slots. */
static void load_p3c2b(W1PlayerOrders *orders, uint32_t *state, int search)
{
    W1SavedGame *game = &game_p3c2b;
    W1Production *world = &game->production;

    memset(game, 0, sizeof *game);
    memset(orders, 0, sizeof *orders);
    world->armies = (W1Army *)w1_dos_pointer(ARMIES_P3C2B, 0);
    world->tiles = (uint16_t *)w1_dos_pointer(word_p3c2b(W1C_ADDR(0x939a, 0x8860)), 0x42);
    world->high_water = (int16_t)word_p3c2b(W1C_ADDR(0xacc8, 0x9f6a));
    world->player = (int16_t)word_p3c2b(W1C_ADDR(0x7ea6, 0x7378));
    for (int i = 0; i < 8; ++i) {
        world->upkeep[i] = (int16_t)word_p3c2b((uint16_t)(W1C_ADDR(0x20be, 0x17ba) + 2 * i));
        game->player_records[i].gold = (int16_t)word_p3c2b((uint16_t)(W1C_ADDR(0x20e0, 0x17dc) + 20 * i));
    }
    copy_in_p3c2b(game->inventory.items, W1C_ADDR(0x217e, 0x187a), sizeof game->inventory.items);
    copy_in_p3c2b(game->inventory.sites, W1C_ADDR(0x7ec6, 0x7398), sizeof game->inventory.sites);
    copy_in_p3c2b(game->inventory.hero_active, W1C_ADDR(0x65be, 0x5a28), sizeof game->inventory.hero_active);
    game->inventory.hero_count = (int16_t)word_p3c2b(W1C_ADDR(0xb8c4, 0xaaf0));
    if (search) {
        game->seer_used = (int16_t)word_p3c2b(W1C_ADDR(0x2478, 0x1b72));
        game->oracle_used = (int16_t)word_p3c2b(W1C_ADDR(0x247a, 0x1b74));
        game->view.x = (int16_t)word_p3c2b(W1C_ADDR(0xaf00, 0xa194));
        game->view.y = (int16_t)word_p3c2b(W1C_ADDR(0xaf04, 0xa198));
        for (int i = 0; i < 128; ++i) {
            rules_p3c2b.terrain[i] = (int16_t)word_p3c2b((uint16_t)(W1C_ADDR(0x3934, 0x2fc6) + 2 * i));
        }
        for (int i = 0; i < 8; ++i) {
            orders->selection.slot[i] = far_army_p3c2b((uint16_t)(W1C_ADDR(0xb2ba, 0xa54a) + 4 * i));
        }
    }
    *state = (uint32_t)word_p3c2b(W1C_ADDR(0x8fa2, 0x8478)) | (uint32_t)word_p3c2b(W1C_ADDR(0x8fa4, 0x847a)) << 16;
    orders->edition = W1C_GAME_EDITION;
    orders->game = game;
    orders->rules = &rules_p3c2b;
    orders->rng = state;
    orders->selection.leader = far_army_p3c2b(W1C_ADDR(0xb2e2, 0xa56a));
    orders->selection.group_active = (int16_t)word_p3c2b(W1C_ADDR(0x377c, 0x2e0e));
    orders->selection.group_moves = (int16_t)word_p3c2b(W1C_ADDR(0xb716, 0xa944));
    orders->hero = far_army_p3c2b(W1C_ADDR(0xb2b6, 0xa546));
}

/* Stores what the live functions changed; the object list (ds:a86ah count, ids ds:a97ah, name pointers ds:ae34h)
   when one was built and the find_army group table ds:af36h after allies were placed. */
static void store_p3c2b(const W1PlayerOrders *orders, uint32_t state, int search, int list_built, int group_built)
{
    const W1SavedGame *game = &game_p3c2b;
    const W1Production *world = &game->production;
    const W1ObjectList *list = &game->inventory.list;

    put_p3c2b(W1C_ADDR(0xacc8, 0x9f6a), (uint16_t)world->high_water);
    for (int i = 0; i < 8; ++i) {
        put_p3c2b((uint16_t)(W1C_ADDR(0x20be, 0x17ba) + 2 * i), (uint16_t)world->upkeep[i]);
        put_p3c2b((uint16_t)(W1C_ADDR(0x20e0, 0x17dc) + 20 * i), (uint16_t)game->player_records[i].gold);
    }
    copy_out_p3c2b(W1C_ADDR(0x217e, 0x187a), game->inventory.items, sizeof game->inventory.items);
    copy_out_p3c2b(W1C_ADDR(0x7ec6, 0x7398), game->inventory.sites, sizeof game->inventory.sites);
    copy_out_p3c2b(W1C_ADDR(0x65be, 0x5a28), game->inventory.hero_active, sizeof game->inventory.hero_active);
    put_p3c2b(W1C_ADDR(0xb8c4, 0xaaf0), (uint16_t)game->inventory.hero_count);
    if (search) {
        put_p3c2b(W1C_ADDR(0x2478, 0x1b72), (uint16_t)game->seer_used);
        put_p3c2b(W1C_ADDR(0x247a, 0x1b74), (uint16_t)game->oracle_used);
    }
    put_p3c2b(W1C_ADDR(0xb716, 0xa944), (uint16_t)orders->selection.group_moves);
    put_p3c2b(W1C_ADDR(0x8fa2, 0x8478), (uint16_t)state);
    put_p3c2b(W1C_ADDR(0x8fa4, 0x847a), (uint16_t)(state >> 16));
    if (list_built) {
        for (int i = 0; i < list->count; ++i) {
            put_p3c2b((uint16_t)(W1C_ADDR(0xa97a, 0x9c6c) + 2 * i), (uint16_t)list->ids[i]);
            put_p3c2b((uint16_t)(W1C_ADDR(0xae34, 0xa0cc) + 2 * i), (uint16_t)(W1C_ADDR(0x217e, 0x187a) + 30 * list->ids[i]));
        }
        put_p3c2b(W1C_ADDR(0xa86a, 0x9b5a), (uint16_t)list->count);
    }
    for (int i = 0; group_built && i < 8; ++i) {
        const W1Army *found = world->found_group[i];

        put_p3c2b((uint16_t)(W1C_ADDR(0xaf36, 0xa1ca) + 4 * i), (uint16_t)(found ? (found - world->armies) * 24 : 0));
        put_p3c2b((uint16_t)(W1C_ADDR(0xaf38, 0xa1cc) + 4 * i), (uint16_t)(found ? ARMIES_P3C2B : 0));
    }
}

static uint16_t guardian_name_p3c2b(int16_t guardian)
{
    return word_p3c2b((uint16_t)(W1C_ADDR(0x242e, 0x1b2a) + 2 * guardian));
}

/* 307e:038b on loaded state: the marker, overlay and drama, the live w1_enter_hero_ruin (twenty movement, the
   guardian, then the artifact, altar, throne, gold or allies; strengths ds:2442h), and the captions: hero names
   are 20-byte rows at ds:cc88h by serial, guardian names ds:242eh. */
static void ruin_core_p3c2b(W1PlayerOrders *orders, int16_t index, int *list_built, int *group_built)
{
    W1SavedGame *game = orders->game;
    W1Army *hero = orders->hero;
    int kind = game->inventory.sites[index].type;
    int16_t x = hero->x, y = hero->y;
    uint16_t name = (uint16_t)(W1C_ADDR(0xcc88, 0xbeb4) + W1C_ADDR(20, 18) * hero->serial);
    const W1Army *templates = (const W1Army *)w1_dos_pointer(word_p3c2b(W1C_ADDR(0x939e, 0x8864)), 0);
    W1RuinEncounter ruin;
    enum W1RuinOutcome outcome;

    W1C_CALL(w1c_clear_marker_r10a)();
    W1C_CALL(w1c_hide_pointer_r10a)();
    W1C_CALL(w1c_ruin_overlay_p3c2)(x, y, 0);
    W1C_CALL(w1c_dispatch_sound_g7)(2);
    W1C_CALL(w1c_restore_pointer_r10a)();
    outcome = w1_enter_hero_ruin(orders, index, (const int16_t *)w1_near_pointer(W1C_ADDR(0x2442, 0x1b3e)), templates, &ruin);
    if (kind != 8 && !ruin.guardian) {
        W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0x7846, 0x6d18));
    } else if (kind != 8) {
        *list_built = 1;
        (void)W1C_CALL(w1c_sprintf2_g3)(W1C_ADDR(0xad0e, 0x9fac), W1C_ADDR(0x7864, 0x6d36), name, guardian_name_p3c2b(ruin.guardian));
        W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0xad0e, 0x9fac));
        if (outcome == W1_RUIN_HERO_SLAIN) {
            W1C_CALL(w1c_ruin_overlay_p3c2)(x, y, 1);
            W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0x7878, 0x6d4a));
            W1C_CALL(w1c_deselect_p3c2)(1, 1, 1);
            W1C_CALL(w1c_redraw_board_r10c)();
            return;
        }
        W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0x788f, 0x6d61));
        W1C_CALL(w1c_redraw_board_r10c)();
    }
    switch (kind) {
    case 4:
        (void)W1C_CALL(w1c_sprintf2_g3)(W1C_ADDR(0xad0e, 0x9fac), W1C_ADDR(0x78a5, 0x6d77), name, (uint16_t)(W1C_ADDR(0x217e, 0x187a) + 30 * ruin.amount));
        break;
    case 5:
    case 6:
        W1C_CALL(w1c_open_dialog_r10a)((int16_t)(kind - 4));
        return;
    case 7:
        (void)W1C_CALL(w1c_sprintf2_g3)(W1C_ADDR(0xad0e, 0x9fac), W1C_ADDR(0x78ba, 0x6d8c), name, (uint16_t)ruin.amount);
        break;
    case 8:
        /* Every ally the d3 asked for was placed: the original has no path for a refused one. */
        *group_built = 1;
        if (ruin.amount > 1) {
            (void)W1C_CALL(w1c_sprintf3_p3c)(W1C_ADDR(0xad0e, 0x9fac), W1C_ADDR(0x78ce, 0x6da0), (uint16_t)ruin.amount, guardian_name_p3c2b(ruin.guardian),
                                             name);
        } else {
            (void)W1C_CALL(w1c_sprintf2_g3)(W1C_ADDR(0xad0e, 0x9fac), W1C_ADDR(0x78e6, 0x6db8), guardian_name_p3c2b(ruin.guardian), name);
        }
        break;
    default:
        return;
    }
    W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0xad0e, 0x9fac));
    W1C_CALL(w1c_deselect_p3c2)(1, 1, 1);
    W1C_CALL(w1c_redraw_board_r10c)();
}

/* 307e:038b. A hero enters the ruin at the near site record `site` (the leader's tile x, y, which the hero shares;
   the live function reads them from the hero and the site). */
int16_t w1b_enter_hero_ruin(const uint8_t *site, int16_t x, int16_t y)
{
    W1PlayerOrders orders;
    uint32_t state;
    int list_built = 0, group_built = 0;
    const uint8_t *sites = (const uint8_t *)w1_near_pointer(W1C_ADDR(0x7ec6, 0x7398));

    (void)x;
    (void)y;
    load_p3c2b(&orders, &state, 0);
    ruin_core_p3c2b(&orders, (int16_t)((site - sites) / 28), &list_built, &group_built);
    store_p3c2b(&orders, state, 0, list_built, group_built);
    return 1;
}

/* 307e:000c's Seer or Oracle: the live w1_visit_seer gives the first visit's gem, then the question dialog 3. */
static void visit_seer_p3c2b(W1PlayerOrders *orders, int16_t site)
{
    W1SeerAdvice advice;

    memset(&advice, 0, sizeof advice);
    (void)w1_visit_seer(orders, &advice, site);
    if (advice.gift) {
        (void)W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xad0e, 0x9fac), W1C_ADDR(0x77d1, 0x6ca3), (uint16_t)advice.gift);
        W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0x77e0, 0x6cb2));
        W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0x77fa, 0x6ccc));
        W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0xad0e, 0x9fac));
    }
    W1C_CALL(w1c_open_dialog_r10a)(3);
}

/* 307e:000c. Search: the live w1_search_player_tile (no leader or no movement: 0; a temple blesses; ground lists
   the items there, the hero paying when it stands on an unsearched tile), then for a hero at an unsearched site
   the Library, the Seer or Oracle, or the ruin. The ground captions name each item found. */
int16_t w1b_search_selected_tile(void)
{
    W1PlayerOrders orders;
    W1PlayerSearch search;
    uint32_t state;
    int list_built = 0, group_built = 0, hero_pays = 0;
    int16_t done = 1;
    const W1Army *leader;

    load_p3c2b(&orders, &state, 1);
    leader = orders.selection.leader;
    if (leader && orders.hero && game_p3c2b.production.tiles && (unsigned)leader->x < W1_MAP_WIDTH &&
        (unsigned)leader->y < W1_MAP_HEIGHT) {
        hero_pays = !(game_p3c2b.production.tiles[leader->y * W1_MAP_WIDTH + leader->x] & 0x8000u);
    }
    switch (w1_search_player_tile(&orders, &search)) {
    case W1_SEARCH_TEMPLE:
        w1b_bless_captions_p3c2(search.newly_blessed);
        if (!hero_pays) {
            W1C_CALL(w1c_redraw_panel_r10a)();
        }
        break;
    case W1_SEARCH_GROUND: {
        const W1ObjectList *list = &game_p3c2b.inventory.list;

        list_built = 1;
        if (!list->count) {
            W1C_CALL(w1c_war_notice_r10a)(hero_pays ? W1C_ADDR(0x77a6, 0x6c78) : W1C_ADDR(0x777b, 0x6c4d));
        }
        for (int i = 0; i < list->count; ++i) {
            (void)W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xad0e, 0x9fac), hero_pays ? W1C_ADDR(0x77be, 0x6c90) : W1C_ADDR(0x7793, 0x6c65), (uint16_t)(W1C_ADDR(0x217e, 0x187a) + 30 * list->ids[i]));
            W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0xad0e, 0x9fac));
        }
        W1C_CALL(w1c_redraw_panel_r10a)();
        break;
    }
    case W1_SEARCH_HERO_ENCOUNTER: {
        int kind = game_p3c2b.inventory.sites[search.site].type;

        if (kind == 1) {
            (void)w1b_library_core_p3c2(&orders);
        } else if (kind == 2) {
            visit_seer_p3c2b(&orders, search.site);
        } else {
            ruin_core_p3c2b(&orders, search.site, &list_built, &group_built);
        }
        break;
    }
    default:
        done = 0;
        break;
    }
    store_p3c2b(&orders, state, 1, list_built, group_built);
    return done;
}
