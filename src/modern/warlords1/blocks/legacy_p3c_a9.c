#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "battlefield.h"
#include "block_io.h"
#include "block_words.h"
#include "hooks_r10c.h"

/* Block-form wrappers (retail 2.10) over the live battlefield: the battle preparation 23cd:000c, its result
   2289:09c0, and the conversion the AI assault wrappers in legacy_p3c_a10.c share. Every global is reached by its
   DOS address (w1_dos_pointer), so a spec declares the whole set:
   DGROUP: group mode 377ch, terrain classes 3934h, city tile offsets 3dceh/3dd6h, city links 3f8ah, movement
   classes 4376h, cities 4632h, hero slots 65beh, human 7e86h, difficulty 7e96h, side 7ea6h, city counts 20aeh,
   upkeep 20beh, income 20ceh, player records 20deh, items 217eh, priorities a13ah, the object list a86ah, a97ah
   and ae34h, defenders a89eh, high water acc8h, group count ad5eh, battle city adcch, the view af00h af04h b712h
   b6f6h ad60h d1cah, slots b2bah, leader b2e2h, attackers b6d6h, group moves b716h, hostility b804h, heroes b8c4h.
   Segment 309dh: attacker battle hits 0000h, attacker owners 0010h, casualty count 0020h, defender alive flags
   0022h, the map 0042h, defender count 851ah, defending side 851ch, attacker types 851eh, tile count 852eh,
   defender strengths 8530h. Segment 38f4h: the armies (64 records), defender battle hits bb80h, empty battle
   bbc0h, tile words bbc2h, defender owners bbcah, attacker alive flags bc0ah, tile x bc16h, attacker count bc1eh,
   attacking side bc20h, tile y bc26h, casualty log bc30h, attacker strengths bc62h, defender types bc72h.
   Segment 3043h: defense bonus 0000h, hero bonus 0016h, unit terrain 002ah, side terrain 01aah. */

enum { FIELD_P3C9 = W1C_MAP_SEG, ARMY_P3C9 = W1C_ARMY_SEG, RULES_P3C9 = W1C_ADDR(0x3043, 0x2b12), POOL_P3C9 = 64, NO_LIST_P3C9 = -32768 };

static W1SavedGame game_p3c9;
static W1Selection selection_p3c9;
static W1BattleRules rules_p3c9;
static W1BattleState war_p3c9;
static W1Battlefield battle_p3c9;
static W1Army before_p3c9[POOL_P3C9];

static uint8_t *ds_p3c9(uint16_t offset)
{
    return (uint8_t *)w1_near_pointer(offset);
}

static uint8_t *far_p3c9(uint16_t segment, uint16_t offset)
{
    return (uint8_t *)w1_dos_pointer(segment, offset);
}

static int16_t get_p3c9(uint16_t segment, uint16_t offset)
{
    return (int16_t)w1b_word(far_p3c9(segment, offset), 0, 0);
}

static void put_p3c9(uint16_t segment, uint16_t offset, int value)
{
    w1b_put(far_p3c9(segment, offset), 0, 0, (uint16_t)value);
}

static void words_in_p3c9(int16_t *words, uint16_t offset, int count)
{
    memcpy(words, ds_p3c9(offset), sizeof *words * (size_t)count);
}

static void words_out_p3c9(uint16_t offset, const int16_t *words, int count)
{
    memcpy(ds_p3c9(offset), words, sizeof *words * (size_t)count);
}

/* The army a DGROUP far pointer cell holds (armies live in segment 38f4h), or NULL for 0000:0000. */
W1Army *w1b_army_p3c9(uint16_t cell)
{
    uint16_t offset = (uint16_t)get_p3c9(0, cell), segment = (uint16_t)get_p3c9(0, (uint16_t)(cell + 2));

    return offset || segment ? (W1Army *)w1_dos_pointer(segment, offset) : NULL;
}

static void put_army_p3c9(uint16_t cell, const W1Army *army)
{
    uint16_t offset = army ? (uint16_t)((const uint8_t *)army - far_p3c9(ARMY_P3C9, 0)) : 0;

    put_p3c9(0, cell, offset);
    put_p3c9(0, (uint16_t)(cell + 2), army ? ARMY_P3C9 : 0);
}

/* The live game, selection and rules over the DOS globals; the armies, the map and the rule tables are the
   blocks themselves. The armies are also kept as they were, for the battle's type and owner copies. */
W1BattleState *w1b_load_war_p3c9(void)
{
    W1SavedGame *g = &game_p3c9;
    W1Production *w = &g->production;
    W1Inventory *inventory = &g->inventory;

    memcpy(w->cities, ds_p3c9(W1C_ADDR(0x4632, 0x3a90)), sizeof w->cities);
    words_in_p3c9(w->upkeep, W1C_ADDR(0x20be, 0x17ba), 8);
    words_in_p3c9(w->city_tile_dx, W1C_ADDR(0x3dce, 0x32ae), 4);
    words_in_p3c9(w->city_tile_dy, W1C_ADDR(0x3dd6, 0x32b6), 4);
    words_in_p3c9(g->city_counts, W1C_ADDR(0x20ae, 0x17aa), 8);
    words_in_p3c9(g->income, W1C_ADDR(0x20ce, 0x17ca), 8);
    words_in_p3c9(g->diplomacy.human, W1C_ADDR(0x7e86, 0x7358), 8);
    words_in_p3c9(g->difficulty, W1C_ADDR(0x7e96, 0x7368), 8);
    words_in_p3c9(&g->diplomacy.hostility[0][0], W1C_ADDR(0xb804, 0xaa2e), 64);
    memcpy(g->player_records, ds_p3c9(W1C_ADDR(0x20de, 0x17da)), sizeof g->player_records);
    memcpy(inventory->items, ds_p3c9(W1C_ADDR(0x217e, 0x187a)), sizeof inventory->items);
    memcpy(inventory->hero_active, ds_p3c9(W1C_ADDR(0x65be, 0x5a28)), sizeof inventory->hero_active);
    inventory->hero_count = get_p3c9(0, W1C_ADDR(0xb8c4, 0xaaf0));
    inventory->list.count = NO_LIST_P3C9;
    for (int i = 0; i < W1_OBJECT_LIST_CAPACITY; ++i)
        inventory->list.names[i] = NULL;
    w->armies = (W1Army *)(void *)far_p3c9(ARMY_P3C9, 0);
    w->tiles = (uint16_t *)(void *)far_p3c9(FIELD_P3C9, 0x42);
    w->high_water = get_p3c9(0, W1C_ADDR(0xacc8, 0x9f6a));
    w->player = get_p3c9(0, W1C_ADDR(0x7ea6, 0x7378));
    memcpy(before_p3c9, w->armies, sizeof before_p3c9);
    g->group_count = get_p3c9(0, W1C_ADDR(0xad5e, 0x9ffc));
    g->group_moves = get_p3c9(0, W1C_ADDR(0xb716, 0xa944));
    g->view.x = get_p3c9(0, W1C_ADDR(0xaf00, 0xa194));
    g->view.y = get_p3c9(0, W1C_ADDR(0xaf04, 0xa198));
    g->view.left = get_p3c9(0, W1C_ADDR(0xb712, 0xa940));
    g->view.right = get_p3c9(0, W1C_ADDR(0xb6f6, 0xa920));
    g->view.top = get_p3c9(0, W1C_ADDR(0xad60, 0x9ffe));
    g->view.bottom = get_p3c9(0, W1C_ADDR(0xd1ca, 0xc3a8));
    selection_p3c9.leader = w1b_army_p3c9(W1C_ADDR(0xb2e2, 0xa56a));
    for (int i = 0; i < 8; ++i)
        selection_p3c9.slot[i] = w1b_army_p3c9((uint16_t)(W1C_ADDR(0xb2ba, 0xa54a) + 4 * i));
    selection_p3c9.group_active = get_p3c9(0, W1C_ADDR(0x377c, 0x2e0e));
    selection_p3c9.group_moves = g->group_moves;
    rules_p3c9.terrain_classes = (const int16_t *)(const void *)ds_p3c9(W1C_ADDR(0x3934, 0x2fc6));
    rules_p3c9.movement_classes = (const int16_t *)(const void *)ds_p3c9(W1C_ADDR(0x4376, 0x3842));
    rules_p3c9.defense_bonus = (const int16_t *)(const void *)far_p3c9(RULES_P3C9, 0);
    rules_p3c9.hero_bonus = (const int16_t *)(const void *)far_p3c9(RULES_P3C9, 0x16);
    rules_p3c9.unit_terrain = (const int16_t (*)[12])(const void *)far_p3c9(RULES_P3C9, 0x2a);
    rules_p3c9.side_terrain = (const int16_t (*)[12])(const void *)far_p3c9(RULES_P3C9, 0x1aa);
    rules_p3c9.city_links = (const int16_t (*)[W1_CITY_LINKS])(const void *)ds_p3c9(W1C_ADDR(0x3f8a, 0x3456));
    memset(&war_p3c9, 0, sizeof war_p3c9);
    war_p3c9.edition = W1C_GAME_EDITION;
    war_p3c9.game = g;
    war_p3c9.selection = &selection_p3c9;
    war_p3c9.rules = &rules_p3c9;
    if (war_p3c9.edition == W1_RETAIL_210)
        war_p3c9.retail_city_priorities = (int16_t *)(void *)ds_p3c9(0xa13a);
    return &war_p3c9;
}

void w1b_store_war_p3c9(void)
{
    const W1SavedGame *g = &game_p3c9;
    const W1Inventory *inventory = &g->inventory;

    memcpy(ds_p3c9(W1C_ADDR(0x4632, 0x3a90)), g->production.cities, sizeof g->production.cities);
    words_out_p3c9(W1C_ADDR(0x20be, 0x17ba), g->production.upkeep, 8);
    words_out_p3c9(W1C_ADDR(0x20ae, 0x17aa), g->city_counts, 8);
    words_out_p3c9(W1C_ADDR(0x20ce, 0x17ca), g->income, 8);
    words_out_p3c9(W1C_ADDR(0xb804, 0xaa2e), &g->diplomacy.hostility[0][0], 64);
    memcpy(ds_p3c9(W1C_ADDR(0x20de, 0x17da)), g->player_records, sizeof g->player_records);
    memcpy(ds_p3c9(W1C_ADDR(0x217e, 0x187a)), inventory->items, sizeof inventory->items);
    memcpy(ds_p3c9(W1C_ADDR(0x65be, 0x5a28)), inventory->hero_active, sizeof inventory->hero_active);
    put_p3c9(0, W1C_ADDR(0xb8c4, 0xaaf0), inventory->hero_count);
    /* Every entry any list build wrote (an item name, never NULL), also past the last build's count. */
    for (int i = 0; i < W1_OBJECT_LIST_CAPACITY; ++i) {
        if (inventory->list.names[i]) {
            put_p3c9(0, (uint16_t)(W1C_ADDR(0xa97a, 0x9c6c) + 2 * i), inventory->list.ids[i]);
            put_p3c9(0, (uint16_t)(W1C_ADDR(0xae34, 0xa0cc) + 2 * i), W1C_ADDR(0x217e, 0x187a) + (int)(inventory->list.names[i] - inventory->items[0].name));
        }
    }
    if (inventory->list.count != NO_LIST_P3C9)
        put_p3c9(0, W1C_ADDR(0xa86a, 0x9b5a), inventory->list.count);
    put_p3c9(0, W1C_ADDR(0xad5e, 0x9ffc), g->group_count);
    put_p3c9(0, W1C_ADDR(0xb716, 0xa944), g->group_moves);
    put_p3c9(0, W1C_ADDR(0xaf00, 0xa194), g->view.x);
    put_p3c9(0, W1C_ADDR(0xaf04, 0xa198), g->view.y);
    put_p3c9(0, W1C_ADDR(0xb712, 0xa940), g->view.left);
    put_p3c9(0, W1C_ADDR(0xb6f6, 0xa920), g->view.right);
    put_p3c9(0, W1C_ADDR(0xad60, 0x9ffe), g->view.top);
    put_p3c9(0, W1C_ADDR(0xd1ca, 0xc3a8), g->view.bottom);
    put_army_p3c9(W1C_ADDR(0xb2e2, 0xa56a), selection_p3c9.leader);
    for (int i = 0; i < 8; ++i)
        put_army_p3c9((uint16_t)(W1C_ADDR(0xb2ba, 0xa54a) + 4 * i), selection_p3c9.slot[i]);
}

/* The battle the DOS arrays hold, as 2289:09c0 reads it (the battle city from ds:adcch). */
W1Battlefield *w1b_load_field_p3c9(void)
{
    W1Battlefield *b = &battle_p3c9;
    const uint8_t *attack_alive = far_p3c9(ARMY_P3C9, 0xbc0a), *defend_alive = far_p3c9(FIELD_P3C9, 0x22);

    memset(b, 0, sizeof *b);
    b->attacking_side = get_p3c9(ARMY_P3C9, 0xbc20);
    b->defending_side = get_p3c9(FIELD_P3C9, 0x851c);
    b->tile_count = get_p3c9(FIELD_P3C9, 0x852e);
    b->city = (int16_t)((get_p3c9(0, W1C_ADDR(0xadcc, 0xa066)) - W1C_ADDR(0x4632, 0x3a90)) / 100);
    for (int j = 0; j < 4; ++j) {
        b->tile_x[j] = get_p3c9(ARMY_P3C9, (uint16_t)(0xbc16 + 2 * j));
        b->tile_y[j] = get_p3c9(ARMY_P3C9, (uint16_t)(0xbc26 + 2 * j));
        b->tile_word[j] = (uint16_t)get_p3c9(ARMY_P3C9, (uint16_t)(0xbbc2 + 2 * j));
    }
    b->attack_count = get_p3c9(ARMY_P3C9, 0xbc1e);
    b->defend_count = get_p3c9(FIELD_P3C9, 0x851a);
    for (int i = 0; i < b->attack_count && i < 8; ++i) {
        b->attackers[i] = w1b_army_p3c9((uint16_t)(W1C_ADDR(0xb6d6, 0xa900) + 4 * i));
        b->attack[i].strength = get_p3c9(ARMY_P3C9, (uint16_t)(0xbc62 + 2 * i));
        b->attack[i].battle_hp = get_p3c9(FIELD_P3C9, (uint16_t)(2 * i));
        b->attack[i].army_hp = b->attackers[i] ? b->attackers[i]->hp : 0;
        b->attack[i].alive = attack_alive[i];
    }
    for (int i = 0; i < b->defend_count && i < 32; ++i) {
        b->defenders[i] = w1b_army_p3c9((uint16_t)(W1C_ADDR(0xa89e, 0x9b90) + 4 * i));
        b->defend[i].strength = get_p3c9(FIELD_P3C9, (uint16_t)(0x8530 + 2 * i));
        b->defend[i].battle_hp = get_p3c9(ARMY_P3C9, (uint16_t)(0xbb80 + 2 * i));
        b->defend[i].army_hp = b->defenders[i] ? b->defenders[i]->hp : 0;
        b->defend[i].alive = defend_alive[i];
    }
    return b;
}

/* The prepared battle into the DOS arrays; the type and owner copies are the armies' as they were before the call.
   `fought` adds what 2289:067a leaves: the casualty count, the empty-battle flag and the casualty log, written last
   (its 26th word on is the attacker strengths, its 34th on the defender types, as in the original). */
void w1b_store_field_p3c9(const W1Battlefield *b, int fought)
{
    const W1Army *pool = (const W1Army *)(const void *)far_p3c9(ARMY_P3C9, 0);
    uint8_t *attack_alive = far_p3c9(ARMY_P3C9, 0xbc0a), *defend_alive = far_p3c9(FIELD_P3C9, 0x22);

    put_p3c9(ARMY_P3C9, 0xbc20, b->attacking_side);
    put_p3c9(FIELD_P3C9, 0x851c, b->defending_side);
    put_p3c9(FIELD_P3C9, 0x852e, b->tile_count);
    for (int j = 0; j < b->tile_count && j < 4; ++j) {
        put_p3c9(ARMY_P3C9, (uint16_t)(0xbbc2 + 2 * j), b->tile_word[j]);
        put_p3c9(ARMY_P3C9, (uint16_t)(0xbc16 + 2 * j), b->tile_x[j]);
        put_p3c9(ARMY_P3C9, (uint16_t)(0xbc26 + 2 * j), b->tile_y[j]);
    }
    if (b->tile_count == 4)
        put_p3c9(0, W1C_ADDR(0xadcc, 0xa066), W1C_ADDR(0x4632, 0x3a90) + 100 * b->city);
    put_p3c9(ARMY_P3C9, 0xbc1e, b->attack_count);
    put_p3c9(FIELD_P3C9, 0x851a, b->defend_count);
    for (int i = 0; i < b->attack_count; ++i) {
        const W1Army *was = &before_p3c9[b->attackers[i] - pool];

        put_army_p3c9((uint16_t)(W1C_ADDR(0xb6d6, 0xa900) + 4 * i), b->attackers[i]);
        attack_alive[i] = b->attack[i].alive;
        put_p3c9(FIELD_P3C9, (uint16_t)(2 * i), b->attack[i].battle_hp);
        put_p3c9(FIELD_P3C9, (uint16_t)(0x851e + 2 * i), was->type);
        put_p3c9(FIELD_P3C9, (uint16_t)(0x10 + 2 * i), was->owner);
        put_p3c9(ARMY_P3C9, (uint16_t)(0xbc62 + 2 * i), b->attack[i].strength);
    }
    for (int i = 0; i < b->defend_count; ++i) {
        const W1Army *was = &before_p3c9[b->defenders[i] - pool];

        put_army_p3c9((uint16_t)(W1C_ADDR(0xa89e, 0x9b90) + 4 * i), b->defenders[i]);
        defend_alive[i] = b->defend[i].alive;
        put_p3c9(ARMY_P3C9, (uint16_t)(0xbb80 + 2 * i), b->defend[i].battle_hp);
        put_p3c9(ARMY_P3C9, (uint16_t)(0xbc72 + 2 * i), was->type);
        put_p3c9(ARMY_P3C9, (uint16_t)(0xbbca + 2 * i), was->owner);
        put_p3c9(FIELD_P3C9, (uint16_t)(0x8530 + 2 * i), b->defend[i].strength);
    }
    if (!fought)
        return;
    put_p3c9(FIELD_P3C9, 0x20, b->casualties.casualty_count);
    put_p3c9(ARMY_P3C9, 0xbbc0, b->casualties.empty_battle);
    for (int i = 0; i < b->casualties.casualty_count; ++i)
        put_p3c9(ARMY_P3C9, (uint16_t)(0xbc30 + 2 * i), b->casualties.casualty_order[i]);
}

W1Battlefield *w1b_battle_p3c9(void)
{
    memset(&battle_p3c9, 0, sizeof battle_p3c9);
    return &battle_p3c9;
}

/* 23cd:000c. The attacked tile (a city's four), the attacking stack (the leader, or the group's slots) and the
   defenders on those tiles (other sides' armies, newest first per tile) in fight order: ships last and, on
   terrain 2, 3 or 6, each side's first flyer next to last; then both sides' bonuses (hero, allies, specials, magic
   items, terrain, tower, city defense) and strengths capped at 9. The hero item lists (23cd:0bdc, 2e03:0000) run as
   original code against the live w1_build_object_list. */
int16_t w1b_prepare_battle(int16_t x, int16_t y)
{
    W1BattleState *war = w1b_load_war_p3c9();
    W1Battlefield *b = w1b_battle_p3c9();
    int16_t result = w1_prepare_battle(war, x, y, b);

    w1b_store_field_p3c9(b, 0);
    w1b_store_war_p3c9();
    return result;
}

/* 2289:09c0's notice to a human side that took a city: "Your armies pillage %d gp!" (3d55h) at ds:a0eah in Retail, SS:BP-50h in Demo. */
void w1b_present_loot_p3c9(void *context, int gold)
{
    (void)context;
#ifdef W1C_DEMO_102
    uint8_t text[80] = {0};
#else
    uint8_t *text = ds_p3c9(0xa0ea);
#endif
    (void)W1C_CALL(w1c_sprintf_r10c)(text, W1C_ADDR(0x3d55, 0x324c), (uint16_t)gold);
    W1C_CALL(w1c_notice_r10c)(text);
}

/* 2289:09c0. The survivors become the selection; fallen heroes drop their items (2289:139e) and the fallen are
   released (2b32:0318); the tile, tower or city changes hands: gold, hostility, income, city counts, the capital
   (2289:1075), fortifications, incoming vectors and the conquest priorities (24ef:1a46), all live. */
int16_t w1b_apply_battle_result(int16_t won, int16_t x, int16_t y)
{
    W1BattleState *war = w1b_load_war_p3c9();
    W1Battlefield *b = w1b_load_field_p3c9();
    int16_t result;

    war->present_loot = w1b_present_loot_p3c9;
    result = w1_apply_battle_result(war, b, won, x, y);
    w1b_store_war_p3c9();
    return result;
}
