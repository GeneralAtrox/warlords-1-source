#include "scenario_extract.h"

#include <string.h>

/* Length, retail offset and demo offset of each table in DGROUP. */
typedef struct Table {
    uint32_t length, retail, demo;
} Table;

static const Table TABLES[] = {
    {8000, 0x4632, 0x3a90}, {1600, 0x6cc0, 0x612a},
    {16, 0x20be, 0x17ba}, {16, 0x20ce, 0x17ca}, {16, 0x20ae, 0x17aa},
    {16, 0x2322, 0x1a1e}, {160, 0x20de, 0x17da},
    {420, 0x217e, 0x187a}, {1120, 0x7ec6, 0x7398}, {40, 0x65be, 0x5a28},
    {16, 0x7e86, 0x7358}, {16, 0x7e96, 0x7368}, {32, 0x3f42, 0x340e},
    {16, 0x4356, 0x3822},
    {9, 0x2077, 0x1797}, {2, 0x833e, 0x7810}
};

/* Tables reached through a segment stored in DGROUP. */
static const Table SEGMENT_TABLES[] = {{52, 0x9392, 0x8858}, {41, 0x9388, 0x884e}};

static const Table MOVE_TABLES[] = {
    {16, 0x32ea, 0x297c}, {256, 0x3934, 0x2fc6}, {384, 0x37b4, 0x2e46}, {32, 0x4376, 0x3842}
};

typedef struct SegmentPart {
    uint32_t length, offset, retail, demo;
} SegmentPart;

static const SegmentPart SEGMENT_PARTS[] = {
    {20, 0x16, 0x9340, 0x880a}, {22, 0, 0x9342, 0x880c},
    {384, 0x2a, 0x9344, 0x880e}, {192, 0x1aa, 0x933e, 0x8808}
};

/* Retail offset 0 means the retail game has no such field; the demo offset
   is then still present. NONE marks the missing retail value. */
#define NONE 0xffffffffUL
static const Table AI_TABLES[] = {
    {32, 0x4396, 0x3842}, {32, 0x43b6, 0x3842}, {8, 0x43ec, 0x3878}, {18, NONE, 0x38dc},
    {14, 0x4400, 0x388e}, {2, NONE, 0x3a86}, {8, 0x3a60, 0x30f2}, {96, 0x3a68, 0x30fa}
};

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

static void hero_tables(W1Scen *s)
{
    uint32_t names = s->ed ? 0x20ca : 0x2a1c;
    uint32_t i;

    sc_put(s, "W1HERO1\0", 8);
    for (i = 0; i < 64; i++) {
        if (s->ed && i == 63) {
            sc_zero(s, 16);
        } else {
            sc_text(s, sc_word(s, s->ds + names + 2 * i), 16);
        }
    }
    for (i = 0; i < 11; i++) {
        if (s->ed) {
            sc_zero(s, 6);
        } else {
            sc_text(s, sc_word(s, s->ds + 0x2a06 + 2 * i), 6);
        }
    }
    if (s->ed) {
        sc_text(s, 0x5a1b, 18);
    } else {
        sc_zero(s, 18);
    }
    sc_img(s, s->ds + W1_E(s, 0x4376, 0x3842), 32);
    sc_img(s, s->ds + W1_E(s, 0x6608, 0x5a72), 16);
    sc_img(s, 16UL * sc_word(s, s->ds + W1_E(s, 0x939e, 0x8864)), 6 * 24);
}

static void video_and_move(W1Scen *s)
{
    /* Four VGA palettes. The DOS code stores each color channel in its own
       array of words and passes the low byte to the video BIOS. */
    uint32_t palette = s->ds + W1_E(s, 0x940, 0x7b8);
    uint32_t i, cursor;

    sc_put(s, "W1VIDEO1", 8);
    for (i = 0; i < 64; i++) {
        int channel;
        for (channel = 0; channel < 3; channel++) {
            uint8_t value = sc_byte(s, palette + 2 * i + 128UL * channel);
            sc_put(s, &value, 1);
        }
    }
    sc_put(s, "W1MOVE1\0", 8);
    for (i = 0; i < COUNT(MOVE_TABLES); i++) {
        sc_img(s, s->ds + W1_E(s, MOVE_TABLES[i].retail, MOVE_TABLES[i].demo),
               MOVE_TABLES[i].length);
    }
    for (i = 0; i < COUNT(SEGMENT_PARTS); i++) {
        uint32_t segment = sc_word(s, s->ds + W1_E(s, SEGMENT_PARTS[i].retail,
                                                    SEGMENT_PARTS[i].demo));
        sc_img(s, segment * 16 + SEGMENT_PARTS[i].offset, SEGMENT_PARTS[i].length);
    }
    sc_img(s, s->ds + W1_E(s, 0x3f8a, 0x3456), 80 * 6 * 2);
    cursor = s->ds + W1_E(s, 0x8328, 0x77fa);
    for (i = 0; i < 14; i++) {
        sc_img(s, cursor + 12 * i + 8, 4);
    }
}

static void ai_extensions(W1Scen *s)
{
    uint32_t i, price_segment, at, count;

    sc_ext_begin(s, "W1AIDATA");
    for (i = 0; i < COUNT(AI_TABLES); i++) {
        uint32_t offset = s->ed ? AI_TABLES[i].demo : AI_TABLES[i].retail;
        if (offset == NONE) {
            sc_zero(s, AI_TABLES[i].length);
        } else {
            sc_img(s, s->ds + offset, AI_TABLES[i].length);
        }
    }
    sc_ext_end(s);

    sc_ext_begin(s, "W1MARCH1");
    sc_img(s, s->ds + W1_E(s, 0x2442, 0x1b3e), 24);
    sc_ext_end(s);

    if (!s->ed) {
        sc_ext_begin(s, "W1HRSORD");
        sc_img(s, s->ds + 0x3ac8, 0x80);
        sc_ext_end(s);
    }

    price_segment = 16UL * sc_word(s, s->ds + W1_E(s, 0x936c, 0x8834));
    sc_ext_begin(s, "W1CITYAI");
    sc_img(s, price_segment, 22);
    if (s->ed) {
        sc_img(s, s->ds + 0x38ac, 0x16);
    } else {
        sc_zero(s, 22);
    }
    sc_img(s, s->ds + W1_E(s, 0x3e28, 0x3308), 16);
    count = s->ed ? 14 : 12;
    sc_img(s, s->ds + W1_E(s, 0x43f4, 0x3880), count);
    if (!s->ed) {
        sc_zero(s, 2);
    }
    sc_ext_end(s);

    at = s->ds + W1_E(s, 0x43d6, 0x3862);
    sc_ext_begin(s, "W1WARAI1");
    sc_img(s, at, 22);
    if (s->ed) {
        uint8_t owner[2];
        owner[0] = sc_byte(s, s->ds + 0x3a45);
        owner[1] = 0;
        sc_put(s, owner, 2);
    } else {
        sc_zero(s, 2);
    }
    sc_ext_end(s);
}

int sc_extract(W1Scen *s)
{
    uint32_t i;

    s->out = NULL;
    s->len = s->cap = 0;
    s->error = NULL;
    sc_put(s, "W1SCEN1", 7);
    {
        uint8_t edition = (uint8_t)s->ed;
        sc_put(s, &edition, 1);
    }
    for (i = 0; i < COUNT(TABLES); i++) {
        sc_img(s, s->ds + W1_E(s, TABLES[i].retail, TABLES[i].demo), TABLES[i].length);
    }
    for (i = 0; i < COUNT(SEGMENT_TABLES); i++) {
        uint32_t segment = sc_word(s, s->ds + W1_E(s, SEGMENT_TABLES[i].retail,
                                                    SEGMENT_TABLES[i].demo));
        sc_img(s, 16UL * segment, SEGMENT_TABLES[i].length);
    }
    /* The hero tables follow so existing scenario-only readers stay compatible. */
    hero_tables(s);
    video_and_move(s);
    ai_extensions(s);
    sc_extract_text(s);
    return s->error == NULL;
}
