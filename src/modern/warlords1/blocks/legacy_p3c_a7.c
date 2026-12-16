#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "army.h"
#include "block_words.h"
#include "gameplay.h"

/* Block-form wrappers (retail 2.10) over the live battle resolution and the attacking stack's move.
   Army records live in segment 38f4h as emulated (24 bytes, W1Army); `pool` is the block from 38f4:0000. */

static W1Army *far_army_p3c7(const uint8_t *table, uint16_t at, uint8_t *pool)
{
    uint16_t offset = w1b_word(table, 0, at), segment = w1b_word(table, 0, (uint16_t)(at + 2));

    if (!offset && !segment)
        return NULL;
    return (W1Army *)(void *)(pool + 16 * ((int32_t)segment - W1C_ARMY_SEG) + offset);
}

/* 2289:067a. The battle's arrays sit in two far segments, reached through the segment words at ds:9302h..9316h:
   309d:0000 attacker battle hits (8 words), 309d:0020 casualty count, 309d:0022 defender alive flags (32 bytes),
   309d:8530 defender strengths (32 words), 309d:bc1e attacker count; 38f4:851a defender count, and the tail block
   from 38f4:bb80: defender battle hits (32 words), bbc0 empty-battle flag, bc0a attacker alive flags, bc30 the
   casualty log (words) and bc62 attacker strengths, which the log's 26th word reaches. The army records the hits
   wear are behind the far pointer tables ds:b6d6h (8 attackers) and ds:a89eh (32 defenders). */
int16_t w1b_resolve_battle(uint8_t *rng, const uint8_t *intense, uint8_t *low, const uint8_t *attack_count,
                           const uint8_t *defend_count, const uint8_t *defend_strength, uint8_t *tail,
                           const uint8_t *attackers, const uint8_t *defenders, uint8_t *pool)
{
    W1Combatant attack[8], defend[32];
    W1Army *attack_army[8] = {0}, *defend_army[32] = {0};
    W1BattleReport report;
    uint32_t state;
    int16_t na = (int16_t)w1b_word(attack_count, 0, 0), nd = (int16_t)w1b_word(defend_count, 0, 0);
    int16_t won;

    memset(attack, 0, sizeof attack);
    memset(defend, 0, sizeof defend);
    memset(&report, 0, sizeof report);
    report.casualty_count = (int16_t)w1b_word(low, 0, 0x20);
    memcpy(&state, rng, sizeof state);
    for (int i = 0; i < na && i < 8; ++i) {
        attack_army[i] = far_army_p3c7(attackers, (uint16_t)(4 * i), pool);
        attack[i].strength = (int16_t)w1b_word(tail, 0xbb80, (uint16_t)(0xbc62 + 2 * i));
        attack[i].battle_hp = (int16_t)w1b_word(low, 0, (uint16_t)(2 * i));
        attack[i].army_hp = attack_army[i]->hp;
        attack[i].alive = tail[0xbc0a - 0xbb80 + i];
    }
    for (int i = 0; i < nd && i < 32; ++i) {
        defend_army[i] = far_army_p3c7(defenders, (uint16_t)(4 * i), pool);
        defend[i].strength = (int16_t)w1b_word(defend_strength, 0, (uint16_t)(2 * i));
        defend[i].battle_hp = (int16_t)w1b_word(tail, 0xbb80, (uint16_t)(0xbb80 + 2 * i));
        defend[i].army_hp = defend_army[i]->hp;
        defend[i].alive = low[0x22 + i];
    }
    won = w1_resolve_battle(W1C_GAME_EDITION, &state, w1b_word(intense, 0, 0) != 0, attack, na, defend, nd, &report);
    memcpy(rng, &state, sizeof state);
    for (int i = 0; i < na && i < 8; ++i) {
        w1b_put(tail, 0xbb80, (uint16_t)(0xbc62 + 2 * i), (uint16_t)attack[i].strength);
        w1b_put(low, 0, (uint16_t)(2 * i), (uint16_t)attack[i].battle_hp);
        attack_army[i]->hp = attack[i].army_hp;
        tail[0xbc0a - 0xbb80 + i] = attack[i].alive;
    }
    for (int i = 0; i < nd && i < 32; ++i) {
        w1b_put(tail, 0xbb80, (uint16_t)(0xbb80 + 2 * i), (uint16_t)defend[i].battle_hp);
        defend_army[i]->hp = defend[i].army_hp;
        low[0x22 + i] = defend[i].alive;
    }
    /* The log is written last: its words from the 26th on are the attacker strengths the original overwrote. */
    for (int i = 0; i < report.casualty_count; ++i)
        w1b_put(tail, 0xbb80, (uint16_t)(0xbc30 + 2 * i), report.casualty_order[i]);
    w1b_put(low, 0, 0x20, (uint16_t)report.casualty_count);
    w1b_put(tail, 0xbb80, 0xbbc0, (uint16_t)report.empty_battle);
    return won;
}

/* 2289:0466. The selection is the leader far pointer ds:b2e2h, the eight slot far pointers ds:b2bah, group mode
   ds:377ch and group moves ds:b716h; the view is x ds:af00h, y ds:af04h, left ds:b712h, right ds:b6f6h, top
   ds:ad60h and bottom ds:d1cah. */
int16_t w1b_move_attacking_stack(int16_t x, int16_t y, int16_t anchor_x, int16_t anchor_y, uint8_t *pool,
                                 uint8_t *slots, uint8_t *leader, const uint8_t *group, uint8_t *group_moves,
                                 uint8_t *view_x, uint8_t *view_y, uint8_t *left, uint8_t *right, uint8_t *top,
                                 uint8_t *bottom)
{
    W1Selection selection;
    W1Viewport view;
    int16_t result;

    memset(&selection, 0, sizeof selection);
    selection.leader = far_army_p3c7(leader, 0, pool);
    for (int i = 0; i < 8; ++i)
        selection.slot[i] = far_army_p3c7(slots, (uint16_t)(4 * i), pool);
    selection.group_active = (int16_t)w1b_word(group, 0, 0);
    selection.group_moves = (int16_t)w1b_word(group_moves, 0, 0);
    view.x = (int16_t)w1b_word(view_x, 0, 0);
    view.y = (int16_t)w1b_word(view_y, 0, 0);
    view.left = (int16_t)w1b_word(left, 0, 0);
    view.right = (int16_t)w1b_word(right, 0, 0);
    view.top = (int16_t)w1b_word(top, 0, 0);
    view.bottom = (int16_t)w1b_word(bottom, 0, 0);
    result = w1_move_attacking_stack(&selection, &view, x, y, anchor_x, anchor_y);
    w1b_put(group_moves, 0, 0, (uint16_t)selection.group_moves);
    w1b_put(view_x, 0, 0, (uint16_t)view.x);
    w1b_put(view_y, 0, 0, (uint16_t)view.y);
    w1b_put(left, 0, 0, (uint16_t)view.left);
    w1b_put(right, 0, 0, (uint16_t)view.right);
    w1b_put(top, 0, 0, (uint16_t)view.top);
    w1b_put(bottom, 0, 0, (uint16_t)view.bottom);
    return result;
}
