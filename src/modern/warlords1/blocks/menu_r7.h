#ifndef WARLORDS1_MENU_R7_H
#define WARLORDS1_MENU_R7_H
#include <stdint.h>

#include "block_words.h"

/* The board pull-down menu's data (segment 1583), as the board start-up leaves it (1583:10cc on the descriptor at
   1f50h). Near addresses fall in separate DGROUP blocks, so every word is reached through its address:
     ptrs     9e78..9e7d  [9e78] the navigation state address, [9e7a] the descriptor address
     nav      from 9e7e   the navigation state (it doubles as the saved-background picture descriptor): mode +24,
                          stored heading +26, keyboard row +28, entered heading +2a and row +2c, shown row +2e and
                          +30, 31 row-top words from +32
     desc     1f50..1f59  the descriptor: heading table, action table, heading count, action count, state address
     table    1d6e..1e77  heading records of 0x26 bytes: id, hot key +2, rectangle +6.., row left +0e, top +10,
                          availability +12 and tick mask +18 (32-bit), drawn +16, text list +1c, size +1e, +20, +22
     actions  1e78..1f4f  action records of 8 bytes: id, heading +2, row +4, result +6
     text     1ab8..1d6d  the tick-mark string and the menu texts (+ their pointer lists)
     nul      0000..0001  the byte at DS:0 that a null text address reads */
typedef struct W1Menu {
    uint8_t *ptrs, *nav, *desc, *table, *actions, *text, *nul;
} W1Menu;

#define W1M_RANGE(m, a, field, base, size) \
    if ((a) >= (base) && (a) < (base) + (size)) return (m)->field + ((a) - (base))

static inline uint8_t *w1m_at(const W1Menu *m, uint16_t a)
{
#ifdef W1C_DEMO_102
    /* 1000:470c binds a six-heading, 22-action bar. The layout cases
       also pass explicit caller-owned records at the addresses below. */
    W1M_RANGE(m, a, nav, 0x933au, 0x80u);
    W1M_RANGE(m, a, desc, 0x1688u, 10u);
    W1M_RANGE(m, a, table, 0x14f4u, 0xe4u);
    W1M_RANGE(m, a, actions, 0x15d8u, 0xb0u);
    W1M_RANGE(m, a, text, 0x12b0u, 0x244u);
#endif
    W1M_RANGE(m, a, ptrs, 0x9e78u, 6u);
    W1M_RANGE(m, a, nav, 0x9e7eu, 0x80u);
    W1M_RANGE(m, a, desc, 0x1f50u, 10u);
    W1M_RANGE(m, a, table, 0x1d6eu, 0x10au);
    W1M_RANGE(m, a, actions, 0x1e78u, 0xd8u);
    W1M_RANGE(m, a, text, 0x1ab8u, 0x2b6u);
    W1M_RANGE(m, a, nul, 0u, 2u);
    return m->nul;
}

static inline uint16_t w1m_word(const W1Menu *m, uint16_t a)
{
    const uint8_t *p = w1m_at(m, a);
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static inline void w1m_put(const W1Menu *m, uint16_t a, uint16_t v)
{
    uint8_t *p = w1m_at(m, a);
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

#define MENU_BLOCKS uint8_t *ptrs, uint8_t *nav, uint8_t *desc, uint8_t *table, uint8_t *actions, uint8_t *text, \
                    uint8_t *nul
#define MENU_OF(m) W1Menu m = {ptrs, nav, desc, table, actions, text, nul}
#define MW(a) w1m_word(&m, (uint16_t)(a))
#define MP(a, v) w1m_put(&m, (uint16_t)(a), (uint16_t)(v))
#define MSTATE MW(0x9e78u)
#define MDESC MW(0x9e7au)

#endif
