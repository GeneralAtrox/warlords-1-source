/* Text extensions of the scenario tables: messages, names and screens. */
#include "scenario_extract.h"

#include <string.h>

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

static void city_report(W1Scen *s)
{
    static const uint16_t RETAIL[6] = {0x744e, 0x7487, 0x74af, 0x74d2, 0x74aa, 0x74f0};
    static const uint16_t DEMO[6] = {0x68ca, 0x6903, 0x692b, 0x694e, 0x6926, 0x696c};
    const uint16_t *offsets = s->ed ? DEMO : RETAIL;
    uint32_t units = s->ds + W1_E(s, 0x44f2, 0x398a);
    uint8_t notice[64], city_text[64];
    uint32_t i, length, spans = 0, from = 0, span_start[3], span_end[3];

    sc_ext_begin(s, "W1REPORT");
    for (i = 0; i < 16; i++) {
        sc_text(s, sc_word(s, units + 2 * i), 24);
    }
    for (i = 0; i < 6; i++) {
        if (i < 3 && !sc_is_percent_s(s, offsets[i])) {
            sc_fail(s, "Unknown city name placeholder in production report");
        }
        sc_text(s, offsets[i] + (i < 3 ? 2 : 0), 64);
    }
    sc_ext_end(s);
    /* Keep the two city names as arguments. Only the three literal spans of
       the local game's transfer message go into the scenario table. */
    length = sc_text_get(s, W1_E(s, 0x6c9b, 0x6105), 64, notice);
    for (i = 0; i + 1 < length && !s->error; i++) {
        if (notice[i] == '%' && notice[i + 1] == 's') {
            if (spans >= 2) {
                sc_fail(s, "Unknown city transfer message");
                break;
            }
            span_start[spans] = from;
            span_end[spans] = i;
            spans++;
            from = i + 2;
            i++;
        }
    }
    span_start[2] = from;
    span_end[2] = length;
    if (!s->error && spans != 2) {
        sc_fail(s, "Unknown city transfer message");
    }
    sc_text_get(s, W1_E(s, 0x7380, 0x67ea), 64, city_text);
    sc_ext_begin(s, "W1CITYUI");
    sc_put(s, city_text, 64);
    for (i = 0; i < 3 && !s->error; i++) {
        uint8_t span[40];
        uint32_t n = span_end[i] - span_start[i];
        if (n >= 40) {
            sc_fail(s, "Unknown city transfer message");
            break;
        }
        memset(span, 0, sizeof(span));
        memcpy(span, notice + span_start[i], n);
        sc_put(s, span, 40);
    }
    sc_ext_end(s);
}

static void library_text(W1Scen *s)
{
    static const uint16_t RETAIL[8] = {0x7a84, 0x7aa1, 0x7aca, 0x7ae7, 0x7afe, 0x7b13, 0x7b2e, 0x7b40};
    static const uint16_t DEMO[8] = {0x6f56, 0x6f73, 0x6f9c, 0x6fb9, 0x6fd0, 0x6fe5, 0x7000, 0x7012};
    const uint16_t *offsets = s->ed ? DEMO : RETAIL;
    uint32_t tables[3][3];
    uint32_t i, j, after_sites, guardian, pointer, table;

    tables[0][0] = W1_E(s, 0x781a, 0x6cec); tables[0][1] = 12; tables[0][2] = 64;
    tables[1][0] = W1_E(s, 0x68a4, 0x5d0e); tables[1][1] = 8;  tables[1][2] = 24;
    tables[2][0] = W1_E(s, 0x242e, 0x1b2a); tables[2][1] = 10; tables[2][2] = 16;
    /* The library stores its sayings and place names as near pointers in DGROUP. */
    sc_ext_begin(s, "W1LIBTXT");
    for (i = 0; i < 8; i++) {
        sc_text(s, offsets[i], 48);
    }
    for (i = 0; i < 3; i++) {
        for (j = 0; j < tables[i][1]; j++) {
            sc_text(s, sc_word(s, s->ds + tables[i][0] + 2 * j), tables[i][2]);
        }
    }
    /* A maximum DOS roll can select the record immediately beyond the site array. */
    after_sites = W1_E(s, 0x7ec6, 0x7398) + 40UL * 28;
    guardian = sc_byte(s, s->ds + after_sites + 26);
    table = W1_E(s, 0x242e, 0x1b2a);
    pointer = sc_word(s, s->ds + table + 2 * guardian);
    sc_text(s, after_sites + 4, 20);
    sc_text(s, pointer, 16);
    sc_ext_end(s);

    sc_ext_begin(s, "W1ADVICE");
    for (i = 0; i < 12; i++) {
        sc_text(s, sc_word(s, s->ds + table + 2 * i), 16);
    }
    table = W1_E(s, 0x7eac, 0x737e);
    for (i = 0; i < 9; i++) {
        sc_text(s, sc_word(s, s->ds + table + 2 * i), 20);
    }
    sc_ext_end(s);
}

static void battle_and_ending(W1Scen *s)
{
    static const uint16_t RETAIL_BATTLE[4] = {0x3d70, 0x3d8c, 0x3dbb, 0x3da4};
    static const uint16_t DEMO_BATTLE[4] = {0x3267, 0x3283, 0x329b, 0};
    static const uint16_t RETAIL_END[16] = {
        0x344c, 0x3490, 0x34ab, 0x34cf, 0x34f4, 0x3512, 0x3538, 0x355c,
        0x357a, 0x359c, 0x35c1, 0x35de, 0x35fe, 0x32fa, 0, 0xb6c};
    static const uint16_t DEMO_END[16] = {
        0x2b6e, 0x2bb2, 0x2bcd, 0x2bf1, 0x2c16, 0x2c34, 0x2c5a, 0x2c82,
        0, 0, 0x2c9e, 0x2cbb, 0x2cdb, 0x2a20, 0x2a4e, 0};
    const uint16_t *battle = s->ed ? DEMO_BATTLE : RETAIL_BATTLE;
    const uint16_t *endings = s->ed ? DEMO_END : RETAIL_END;
    uint32_t i;

    /* The demo always addresses the defending faction; retail can also name
       a victorious hero. */
    sc_ext_begin(s, "W1BATTXT");
    for (i = 0; i < 4; i++) {
        if (battle[i] && !sc_is_percent_s(s, battle[i])) {
            sc_fail(s, "Unexpected battle message placeholder");
        }
        if (battle[i]) {
            sc_text(s, battle[i] + 2, 40);
        } else {
            sc_zero(s, 40);
        }
    }
    sc_ext_end(s);

    sc_ext_begin(s, "W1WINREP");
    sc_img(s, s->ds + W1_E(s, 0x2668, 0x1d62), 96);
    sc_text(s, W1_E(s, 0x6c24, 0x608e), 12);
    sc_ext_end(s);

    sc_ext_begin(s, "W1ENDTXT");
    for (i = 0; i < 16; i++) {
        if (endings[i]) {
            sc_text(s, endings[i], 64);
        } else {
            sc_zero(s, 64);
        }
    }
    sc_ext_end(s);
}

static void tiles_and_about(W1Scen *s)
{
    static const uint16_t RETAIL_ABOUT[11] = {
        0x2d75, 0x2d8f, 0x2dae, 0x2dbf, 0x2dd3, 0x2def, 0x2e0c, 0x2e27, 0x2e45, 0x2e66, 0x2e84};
    static const uint16_t DEMO_ABOUT[11] = {
        0x2423, 0x243d, 0x245c, 0x246d, 0x2481, 0x249d, 0x24ba, 0x24d5, 0x24f3, 0x2514, 0x2532};
    const uint16_t *about = s->ed ? DEMO_ABOUT : RETAIL_ABOUT;
    uint32_t i, table;

    sc_ext_begin(s, "W1TILTXT");
    table = s->ds + W1_E(s, 0x2456, 0x1b52);
    for (i = 0; i < 12; i++) {
        sc_text(s, sc_word(s, table + 2 * i), 12);
    }
    /* Five far pointers name the two ruin states, healers, sage and library. */
    table = s->ds + W1_E(s, 0x68bc, 0x5d26);
    for (i = 0; i < 5; i++) {
        sc_text(s, sc_word(s, table + 4 * i), 16);
    }
    sc_text(s, W1_E(s, 0x6b73, 0x5fdd), 16);
    sc_ext_end(s);

    /* Near string operands from the eleven original About drawing calls. */
    sc_ext_begin(s, "W1ABOUT1");
    for (i = 0; i < 11; i++) {
        sc_text(s, about[i], 48);
    }
    sc_ext_end(s);
}

void sc_extract_text(W1Scen *s)
{
    city_report(s);
    library_text(s);
    battle_and_ending(s);
    tiles_and_about(s);
}
