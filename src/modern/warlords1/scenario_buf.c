#include "scenario_buf.h"

#include <stdlib.h>
#include <string.h>

void sc_fail(W1Scen *s, const char *message)
{
    if (!s->error) {
        s->error = message;
    }
}

static uint8_t *reserve(W1Scen *s, uint32_t count)
{
    if (s->error) {
        return NULL;
    }
    if (s->len + count > s->cap) {
        uint32_t cap = s->cap ? s->cap : 32768UL;
        uint8_t *bigger;
        while (s->len + count > cap) {
            cap *= 2;
        }
        bigger = (uint8_t *)realloc(s->out, cap);
        if (!bigger) {
            sc_fail(s, "There is not enough memory to build the scenario tables.");
            return NULL;
        }
        s->out = bigger;
        s->cap = cap;
    }
    return s->out + s->len;
}

void sc_put(W1Scen *s, const void *bytes, uint32_t count)
{
    uint8_t *to = reserve(s, count);
    if (to) {
        memcpy(to, bytes, count);
        s->len += count;
    }
}

void sc_zero(W1Scen *s, uint32_t count)
{
    uint8_t *to = reserve(s, count);
    if (to) {
        memset(to, 0, count);
        s->len += count;
    }
}

uint8_t sc_byte(W1Scen *s, uint32_t offset)
{
    if (offset >= s->size) {
        sc_fail(s, "A scenario table lies outside the program image.");
        return 0;
    }
    return s->im[offset];
}

uint16_t sc_word(W1Scen *s, uint32_t offset)
{
    if (offset + 2 > s->size) {
        sc_fail(s, "A scenario table lies outside the program image.");
        return 0;
    }
    return (uint16_t)(s->im[offset] | (s->im[offset + 1] << 8));
}

void sc_img(W1Scen *s, uint32_t offset, uint32_t count)
{
    if (offset + count > s->size) {
        sc_fail(s, "A scenario table lies outside the program image.");
        return;
    }
    sc_put(s, s->im + offset, count);
}

uint32_t sc_text_get(W1Scen *s, uint32_t offset, uint32_t width, uint8_t *dest)
{
    uint32_t at = s->ds + offset;
    uint32_t length = 0;

    memset(dest, 0, width);
    if (s->error) {
        return 0;
    }
    if (at + width > s->size) {
        sc_fail(s, "A scenario table lies outside the program image.");
        return 0;
    }
    while (length < width && s->im[at + length]) {
        length++;
    }
    if (length == width) {
        sc_fail(s, "Unterminated game text record");
        return 0;
    }
    memcpy(dest, s->im + at, length);
    return length;
}

void sc_text(W1Scen *s, uint32_t offset, uint32_t width)
{
    uint8_t text[96];
    if (width > sizeof(text)) {
        sc_fail(s, "Game text record too wide");
        return;
    }
    sc_text_get(s, offset, width, text);
    sc_put(s, text, width);
}

int sc_is_percent_s(W1Scen *s, uint32_t offset)
{
    uint32_t at = s->ds + offset;
    if (at + 2 > s->size) {
        sc_fail(s, "A scenario table lies outside the program image.");
        return 0;
    }
    return s->im[at] == '%' && s->im[at + 1] == 's';
}

void sc_ext_begin(W1Scen *s, const char *tag)
{
    sc_put(s, tag, 8);
    s->ext_len = s->len;
    sc_zero(s, 2);
}

void sc_ext_end(W1Scen *s)
{
    uint32_t payload;
    if (s->error) {
        return;
    }
    payload = s->len - s->ext_len - 2;
    if (payload > 65535UL) {
        sc_fail(s, "Expected an eight-byte extension tag and a 16-bit data length");
        return;
    }
    s->out[s->ext_len] = (uint8_t)payload;
    s->out[s->ext_len + 1] = (uint8_t)(payload >> 8);
}
