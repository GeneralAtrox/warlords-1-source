/*
 * Output buffer and reader for the scenario importer. The reader follows
 * tools/prepare_scenario.py: every offset is checked against the unpacked
 * load module, and the first failure is kept in s->error while later calls
 * do nothing, so the extraction code can run straight through.
 */
#ifndef WARLORDS1_SCENARIO_BUF_H
#define WARLORDS1_SCENARIO_BUF_H

#include <stddef.h>
#include <stdint.h>

typedef struct W1Scen {
    const uint8_t *im; /* load module of the original program */
    uint32_t size;
    int ed;            /* 0 = retail 2.10, 1 = demo 1.02 */
    uint32_t ds;       /* data segment, relative to im */
    uint8_t *out;      /* scenario table being built */
    uint32_t len, cap;
    uint32_t ext_len;  /* position of the open extension's length field */
    const char *error; /* NULL while everything is fine */
} W1Scen;

/* Choose between the retail and the demo value of a table offset. */
#define W1_E(s, retail, demo) ((uint32_t)((s)->ed ? (demo) : (retail)))

void sc_fail(W1Scen *s, const char *message);
void sc_put(W1Scen *s, const void *bytes, uint32_t count);
void sc_zero(W1Scen *s, uint32_t count);
uint8_t sc_byte(W1Scen *s, uint32_t offset);          /* from the image */
uint16_t sc_word(W1Scen *s, uint32_t offset);         /* from the image */
void sc_img(W1Scen *s, uint32_t offset, uint32_t count); /* copy image bytes */
/* NUL-terminated game text at ds + offset, padded with zeros to width bytes. */
void sc_text(W1Scen *s, uint32_t offset, uint32_t width);
/* Reads the text into dest[width] and returns its length. */
uint32_t sc_text_get(W1Scen *s, uint32_t offset, uint32_t width, uint8_t *dest);
int sc_is_percent_s(W1Scen *s, uint32_t offset);      /* "%s" at ds + offset */
void sc_ext_begin(W1Scen *s, const char *tag);        /* eight-byte tag */
void sc_ext_end(W1Scen *s);

#endif
