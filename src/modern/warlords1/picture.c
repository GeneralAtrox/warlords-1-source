#include "picture.h"

#include <stdlib.h>
#include <string.h>

void w1_release_picture(W1Picture *picture)
{
    unsigned plane;
    for (plane = 0; plane < 4; ++plane)
        free(picture->planes[plane]);
    memset(picture, 0, sizeof(*picture));
}

int w1_create_picture(W1Picture *picture, uint16_t width, uint16_t height)
{
    W1Picture fresh = {0};
    uint32_t plane_size;
    unsigned plane;
    if (!width || !height)
        return 0;
    fresh.width = width;
    fresh.height = height;
    fresh.stride = (uint16_t)(((uint32_t)width + 15) / 16 * 2);
    plane_size = (uint32_t)fresh.stride * height;
    if (plane_size > 0xffffU)
        return 0;
    for (plane = 0; plane < 4; ++plane) {
        fresh.planes[plane] = calloc((size_t)plane_size, 1);
        if (!fresh.planes[plane]) {
            w1_release_picture(&fresh);
            return 0;
        }
    }
    w1_release_picture(picture);
    *picture = fresh;
    return 1;
}

int w1_decode_picture_planes(FILE *stream, W1Picture *picture)
{
    unsigned plane;
    /* The file reader counts unpadded bytes even when the drawing surface
     * has an extra byte per row. WLC.PCK exercises this in retail 2.10. */
    size_t size = (size_t)(picture->width / 8) * picture->height;
    for (plane = 0; plane < 4; ++plane) {
        uint8_t *pixels = picture->planes[plane];
        size_t used = 0;
        while (used < size) {
            int command = fgetc(stream);
            size_t count;
            if (command == EOF)
                return 0;
            if (command < 128) {
                count = (size_t)command + 1;
                if (count > size - used || fread(pixels + used, 1, count, stream) != count)
                    return 0;
                used += count;
            } else {
                int low = fgetc(stream);
                int length = fgetc(stream);
                size_t distance;
                if (low == EOF || length == EOF)
                    return 0;
                distance = (size_t)(65536UL - ((uint32_t)command * 256 + (unsigned)low));
                count = (size_t)length + 1;
                if (distance > used || count > size - used)
                    return 0;
                /* References may overlap. Each copied byte becomes available
                 * to the remainder of the same run, just as with DOS MOVSB. */
                while (count--) {
                    pixels[used] = pixels[used - distance];
                    ++used;
                }
            }
        }
    }
    return 1;
}

int w1_load_packed_picture(W1Picture *picture, const char *directory, const char *filename)
{
    uint8_t header[6];
    W1Picture fresh = {0};
    size_t prefix = strlen(directory), suffix = strlen(filename);
    char *path;
    FILE *file;
    int loaded = 0;
    if (suffix == (size_t)-1 || prefix > (size_t)-1 - suffix - 1)
        return 0;
    path = malloc(prefix + suffix + 1);
    if (!path)
        return 0;
    memcpy(path, directory, prefix);
    memcpy(path + prefix, filename, suffix + 1);
    file = fopen(path, "rb");
    free(path);
    if (!file)
        return 0;
    if (fread(header, 1, sizeof(header), file) == sizeof(header)) {
        uint16_t width = (uint16_t)(header[2] | (uint16_t)header[3] << 8);
        uint16_t height = (uint16_t)(header[4] | (uint16_t)header[5] << 8);
        if (width >= 8 && w1_create_picture(&fresh, width, height))
            loaded = w1_decode_picture_planes(file, &fresh);
    }
    fclose(file);
    if (loaded) {
        w1_release_picture(picture);
        *picture = fresh;
    } else {
        w1_release_picture(&fresh);
    }
    return loaded;
}
