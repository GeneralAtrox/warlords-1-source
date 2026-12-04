#include "exe_unpack.h"

#include <stdlib.h>
#include <string.h>

#define MAX_IMAGE 0x110000UL /* a DOS program cannot exceed 1 MB plus a little */

static uint16_t le16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

void w1_exe_image_free(W1ExeImage *image)
{
    free(image->data);
    memset(image, 0, sizeof(*image));
}

/* LZEXE stores bits in 16-bit words, least significant bit first. The next
   word is fetched as soon as the last bit of the current one is taken. */
typedef struct BitReader {
    const uint8_t *p;
    const uint8_t *end;
    uint16_t bits;
    int count;
    int overrun;
} BitReader;

static uint16_t next_word(BitReader *r)
{
    uint16_t value = 0;
    if (r->end - r->p >= 2) {
        value = le16(r->p);
        r->p += 2;
    } else {
        r->overrun = 1;
    }
    return value;
}

static int next_byte(BitReader *r)
{
    if (r->p >= r->end) {
        r->overrun = 1;
        return 0;
    }
    return *r->p++;
}

static int next_bit(BitReader *r)
{
    int bit = r->bits & 1;
    if (--r->count == 0) {
        r->bits = next_word(r);
        r->count = 16;
    } else {
        r->bits >>= 1;
    }
    return bit;
}

int w1_unpack_lzexe(const uint8_t *file, uint32_t size, W1ExeImage *out, const char **error)
{
    uint32_t header, stub, start, pos = 0, capacity = 0x10000UL;
    const uint8_t *inf;
    uint8_t *image;
    BitReader r;

    memset(out, 0, sizeof(*out));
    if (size < 0x20 || file[0] != 'M' || file[1] != 'Z' ||
        (memcmp(file + 0x1c, "LZ91", 4) != 0 && memcmp(file + 0x1c, "LZ09", 4) != 0)) {
        *error = "This program file is not packed with LZEXE.";
        return 0;
    }
    header = 16UL * le16(file + 8);
    stub = header + 16UL * le16(file + 0x16);
    if (stub + 16 > size) {
        *error = "The LZEXE header is damaged.";
        return 0;
    }
    inf = file + stub; /* ip, cs, sp, ss, packed paragraphs, increase, ... */
    if (16UL * le16(inf + 8) > stub - header) {
        *error = "The LZEXE header is damaged.";
        return 0;
    }
    start = stub - 16UL * le16(inf + 8);
    image = (uint8_t *)malloc(capacity);
    if (!image) {
        *error = "There is not enough memory to unpack the program.";
        return 0;
    }
    r.p = file + start;
    r.end = file + size;
    r.overrun = 0;
    r.bits = next_word(&r);
    r.count = 16;
    for (;;) {
        long span;
        uint32_t length;
        uint32_t i;

        if (r.overrun) {
            break;
        }
        if (next_bit(&r)) {
            length = 1;
            span = 0;
        } else if (!next_bit(&r)) {
            length = (uint32_t)(next_bit(&r) << 1);
            length |= (uint32_t)next_bit(&r);
            length += 2;
            span = (long)next_byte(&r) - 256L;
        } else {
            int low = next_byte(&r);
            int high = next_byte(&r);
            span = (long)(((high & 0xf8) << 5) | low) - 0x2000L;
            length = (uint32_t)(high & 7);
            if (length) {
                length += 2;
            } else {
                length = (uint32_t)next_byte(&r);
                if (length == 0) {
                    break;
                }
                if (length == 1) {
                    continue;
                }
                length++;
            }
        }
        if (pos + length > MAX_IMAGE || (span < 0 && (uint32_t)(-span) > pos)) {
            r.overrun = 1;
            break;
        }
        if (pos + length > capacity) {
            uint8_t *bigger;
            while (pos + length > capacity) {
                capacity *= 2;
            }
            bigger = (uint8_t *)realloc(image, capacity);
            if (!bigger) {
                free(image);
                *error = "There is not enough memory to unpack the program.";
                return 0;
            }
            image = bigger;
        }
        if (span == 0) {
            image[pos++] = (uint8_t)next_byte(&r);
        } else {
            for (i = 0; i < length; i++, pos++) {
                image[pos] = image[pos - (uint32_t)(-span)];
            }
        }
    }
    if (r.overrun) {
        free(image);
        *error = "The LZEXE data is damaged.";
        return 0;
    }
    out->data = image;
    out->size = pos;
    out->ip = le16(inf);
    out->cs = le16(inf + 2);
    return 1;
}

/* EXEPACK keeps the packed bytes at the start of the module and a small
   header at CS:0000. Its commands are read backwards from the header and
   build the program backwards from the end: a command byte (B0 fill, B2
   copy, low bit set on the last one), a 16-bit count, then the fill byte or
   the bytes to copy. What remains below the last command is stored as is. */
int w1_unpack_exepack(const W1ExeImage *packed, W1ExeImage *out, const char **error)
{
    const uint8_t *data = packed->data;
    uint32_t header = 16UL * packed->cs;
    uint32_t src, dst, length;
    uint8_t *image;
    int op;

    memset(out, 0, sizeof(*out));
    /* The signature "RB" follows a 16-byte header, or an 18-byte one that
       has a skip length as well. */
    if (header + 0x12 > packed->size ||
        !((data[header + 0x0e] == 'R' && data[header + 0x0f] == 'B') ||
          (data[header + 0x10] == 'R' && data[header + 0x11] == 'B'))) {
        *error = "This program file is not packed with EXEPACK.";
        return 0;
    }
    length = 16UL * le16(data + header + 0x0c);
    if (length == 0 || length > MAX_IMAGE) {
        *error = "The EXEPACK header is damaged.";
        return 0;
    }
    image = (uint8_t *)calloc(length, 1);
    if (!image) {
        *error = "There is not enough memory to unpack the program.";
        return 0;
    }
    src = header;
    while (src > 0 && data[src - 1] == 0xff) {
        src--; /* padding that rounds the packed data up to a paragraph */
    }
    dst = length;
    do {
        uint32_t count;
        if (src < 3) {
            goto damaged;
        }
        op = data[--src];
        src -= 2;
        count = le16(data + src);
        if (count > dst) {
            goto damaged;
        }
        if ((op & 0xfe) == 0xb0) {
            if (src < 1) {
                goto damaged;
            }
            dst -= count;
            memset(image + dst, data[--src], count);
        } else if ((op & 0xfe) == 0xb2) {
            if (count > src) {
                goto damaged;
            }
            dst -= count;
            src -= count;
            memcpy(image + dst, data + src, count);
        } else {
            goto damaged;
        }
    } while (!(op & 1));
    /* The start of the program was never packed: it is still where it began. */
    if (src < dst) {
        goto damaged;
    }
    memcpy(image, data, dst);
    out->data = image;
    out->size = length;
    out->ip = le16(data + header);
    out->cs = le16(data + header + 2);
    return 1;

damaged:
    free(image);
    *error = "The EXEPACK data is damaged.";
    return 0;
}
