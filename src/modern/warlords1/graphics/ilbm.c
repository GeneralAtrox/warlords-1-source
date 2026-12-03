#include "picture.h"

#include <limits.h>
#include <string.h>

static uint32_t big_endian_u32(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] << 24 | (uint32_t)bytes[1] << 16 |
           (uint32_t)bytes[2] << 8 | bytes[3];
}

static int read_row(FILE *file, uint8_t *row, unsigned width, int compressed, uint32_t *remaining)
{
    while (width) {
        int run = 0;
        unsigned count;
        if (compressed) {
            if (!*remaining || (run = fgetc(file)) == EOF)
                return 0;
            --*remaining;
            if (run == 128)
                continue;
        }
        if (run > 128) {
            int color;
            count = 257U - (unsigned)run;
            if (count > width || !*remaining || (color = fgetc(file)) == EOF)
                return 0;
            --*remaining;
            memset(row, color, count);
        } else {
            count = compressed ? (unsigned)run + 1 : width;
            if (count > width || count > *remaining || fread(row, 1, count, file) != count)
                return 0;
            *remaining -= count;
        }
        row += count;
        width -= count;
    }
    return 1;
}

static int read_ilbm(FILE *file, W1Picture *picture)
{
    uint8_t form[12], chunk[8], header[20];
    uint32_t remaining, length, padded;
    int compressed = 0;
    if (fread(form, 1, sizeof(form), file) != sizeof(form) ||
        memcmp(form, "FORM", 4) || memcmp(form + 8, "ILBM", 4))
        return 0;
    remaining = big_endian_u32(form + 4);
    if (remaining < 4)
        return 0;
    remaining -= 4;
    while (remaining >= sizeof(chunk) && fread(chunk, 1, sizeof(chunk), file) == sizeof(chunk)) {
        remaining -= sizeof(chunk);
        length = big_endian_u32(chunk + 4);
        if (length > remaining || (length == remaining && (length & 1)))
            return 0;
        padded = length + (length & 1);
        remaining -= padded;
        if (memcmp(chunk, "BMHD", 4) == 0) {
            if (length < sizeof(header) || fread(header, 1, sizeof(header), file) != sizeof(header) ||
                header[8] != 4 || (header[9] != 0 && header[9] != 2) || header[10] > 1)
                return 0;
            compressed = header[10];
            if (!w1_create_picture(picture, (uint16_t)((uint16_t)header[0] << 8 | header[1]),
                                   (uint16_t)((uint16_t)header[2] << 8 | header[3])))
                return 0;
            padded -= sizeof(header);
        } else if (memcmp(chunk, "BODY", 4) == 0) {
            unsigned row, plane;
            if (!picture->height)
                return 0;
            for (row = 0; row < picture->height; ++row) {
                for (plane = 0; plane < 4; ++plane) {
                    if (!read_row(file, picture->planes[plane] + (size_t)row * picture->stride,
                                  picture->stride, compressed, &length))
                        return 0;
                }
            }
            return 1;
        }
        if (padded > LONG_MAX || fseek(file, (long)padded, SEEK_CUR) != 0)
            return 0;
    }
    return 0;
}

int w1_load_ilbm_pixels(W1Picture *picture, const char *filename)
{
    W1Picture fresh = {0};
    FILE *file = fopen(filename, "rb");
    int result;
    if (!file)
        return 0;
    result = read_ilbm(file, &fresh);
    fclose(file);
    if (result) {
        w1_release_picture(picture);
        *picture = fresh;
    } else {
        w1_release_picture(&fresh);
    }
    return result;
}
