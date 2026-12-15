#include "picture.h"

#include <stdlib.h>
#include <string.h>

unsigned w1_read_picture_pixel(const W1Picture *picture, unsigned x, unsigned y)
{
    size_t offset = (size_t)y * picture->stride + x / 8;
    unsigned mask = 0x80u >> (x % 8);
    unsigned color = 0;
    for (unsigned plane = 0; plane < 4; ++plane)
        if (picture->planes[plane][offset] & mask)
            color |= 1u << plane;
    return color;
}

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

static int read_file_bytes(void *context, uint8_t *bytes, size_t count)
{
    return fread(bytes, 1, count, (FILE *)context) == count;
}

static int decode_picture_plane(const W1PackedSource *source, uint8_t *pixels, size_t size)
{
    size_t used = 0;
    while (used < size) {
        uint8_t command;
        size_t count;
        if (!source->read(source->context, &command, 1))
            return 0;
        if (command < 128) {
            count = (size_t)command + 1;
            if (count > size - used || !source->read(source->context, pixels + used, count))
                return 0;
        } else {
            uint8_t tail[2];
            size_t distance;
            if (!source->read(source->context, tail, 2))
                return 0;
            distance = (size_t)(65536UL - ((uint32_t)command * 256 + tail[0]));
            count = (size_t)tail[1] + 1;
            if (distance > used || count > size - used)
                return 0;
            uint8_t *out = pixels + used;
            if (distance >= count) {
                memcpy(out, out - distance, count);
            } else if (distance == 1) {
                memset(out, out[-1], count);
            } else {
                /* Repeat the seed. Each copy reads only the completed prefix. */
                size_t filled = distance;
                memcpy(out, out - distance, distance);
                while (filled < count) {
                    size_t remaining = count - filled;
                    size_t chunk = remaining < filled ? remaining : filled;
                    memcpy(out + filled, out, chunk);
                    filled += chunk;
                }
            }
        }
        used += count;
        if (source->command_done)
            source->command_done(source->context);
    }
    return 1;
}

int w1_decode_packed_planes(const W1PackedSource *source, uint8_t *const planes[4], size_t size)
{
    for (unsigned plane = 0; plane < 4; ++plane)
        if (!decode_picture_plane(source, planes[plane], size))
            return 0;
    return 1;
}

int w1_decode_picture_planes(FILE *stream, W1Picture *picture)
{
    /* The file reader counts unpadded bytes even when the drawing surface
     * has an extra byte per row. WLC.PCK exercises this in retail 2.10. */
    W1PackedSource source = {read_file_bytes, NULL, NULL};
    source.context = stream;
    return w1_decode_packed_planes(&source, picture->planes, (size_t)(picture->width / 8) * picture->height);
}

static int decode_picture_region(FILE *stream, W1Picture *result, uint16_t width, uint16_t height,
                                 uint16_t x, uint16_t y)
{
    uint32_t stride = ((uint32_t)width + 15) / 16 * 2;
    uint32_t size = stride * height;
    if (size > 0xffffU || (x & 7) || (uint32_t)x + result->width > width ||
        (uint32_t)y + result->height > height)
        return 0;

    /* Preserve the original word-aligned addressing, including any rows
     * whose final bytes fall beyond the unpadded file data. */
    uint8_t *pixels = calloc((size_t)size, 1);
    if (!pixels) return 0;
    size_t used = (size_t)(width / 8) * height;
    size_t start = (size_t)(stride * y) + x / 8;
    size_t bytes = ((uint32_t)result->width + 7) / 8;
    int decoded = 1;
    W1PackedSource source = {read_file_bytes, NULL, NULL};
    source.context = stream;
    for (unsigned plane = 0; plane < 4; ++plane) {
        if (!decode_picture_plane(&source, pixels, used)) {
            decoded = 0;
            break;
        }
        for (unsigned row = 0; row < result->height; ++row)
            memcpy(result->planes[plane] + (size_t)row * result->stride,
                   pixels + start + (size_t)row * (size_t)stride, bytes);
    }
    free(pixels);
    return decoded;
}

static int load_packed_picture(W1Picture *picture, const char *directory, const char *filename,
                               uint16_t x, uint16_t y, uint16_t region_width, uint16_t region_height)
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
        if (width >= 8 && w1_create_picture(&fresh, region_width ? region_width : width,
                                             region_height ? region_height : height)) {
            if (region_width)
                loaded = decode_picture_region(file, &fresh, width, height, x, y);
            else
                loaded = w1_decode_picture_planes(file, &fresh);
        }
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

int w1_load_packed_picture(W1Picture *picture, const char *directory, const char *filename)
{
    return load_packed_picture(picture, directory, filename, 0, 0, 0, 0);
}

int w1_load_packed_picture_region(W1Picture *picture, const char *filename,
                                 uint16_t x, uint16_t y, uint16_t width, uint16_t height)
{
    return width && height && load_packed_picture(picture, "", filename, x, y, width, height);
}

void w1_position_dialog(W1Rectangle *rect, int screen_width, int screen_height,
                        int width, int height, unsigned placement)
{
    int horizontal = screen_width - width;
    int vertical = screen_height - height;
    /* DOS uses an arithmetic shift for horizontal centering, signed division vertically. */
    rect->x = (int16_t)(horizontal >= 0 ? horizontal / 2 : -1 - (-(horizontal + 1) / 2));
    rect->y = (int16_t)(vertical / 3);
    if (placement & 2) rect->y = (int16_t)(vertical - 5);
    if (placement & 1) rect->y = 5;
    if (placement & 4) rect->x = 5;
    if (placement & 8) rect->x = (int16_t)(horizontal - 5);
    rect->width = (int16_t)width;
    rect->height = (int16_t)height;
}

void w1_fill_rectangle(W1Picture *screen, unsigned x, unsigned y, unsigned width, unsigned height, unsigned color)
{
    if (!width || !height || x >= screen->width || y >= screen->height) return;
    if (width > screen->width-x) width = screen->width-x;
    if (height > screen->height-y) height = screen->height-y;
    unsigned first = x/8, last = (x+width-1)/8;
    uint8_t left = (uint8_t)(0xffu >> (x%8)), right = (uint8_t)(0xffu << (7-(x+width-1)%8));
    if (first == last) left &= right;
    for (unsigned p = 0; p < 4; ++p) {
        uint8_t fill = (color & (1u<<p)) ? 255 : 0;
        uint8_t *row = screen->planes[p] + y*screen->stride;
        for (unsigned j = 0; j < height; ++j, row += screen->stride) {
            row[first] = (row[first] & ~left) | (fill & left);
            if (last != first) {
                memset(row+first+1, fill, last-first-1);
                row[last] = (row[last] & ~right) | (fill & right);
            }
        }
    }
}

void w1_draw_beveled_frame(W1Picture *screen, unsigned x, unsigned y, unsigned width,
                           unsigned height, unsigned top, unsigned bottom)
{
    if (!width || !height || x >= screen->width || y >= screen->height)
        return;
    unsigned right = x + width - 1;
    unsigned base = y + height - 1;
    /* The original draws the higher colour index last, including shared corners. */
    if (bottom < top) {
        w1_fill_rectangle(screen, right, y, 1, height, bottom);
        w1_fill_rectangle(screen, x, base, width, 1, bottom);
    }
    w1_fill_rectangle(screen, x, y, width, 1, top);
    w1_fill_rectangle(screen, x, y, 1, height, top);
    if (bottom >= top) {
        w1_fill_rectangle(screen, right, y, 1, height, bottom);
        w1_fill_rectangle(screen, x, base, width, 1, bottom);
    }
}

void w1_draw_dialog_border(W1Picture *screen, const W1Rectangle *client, int vga)
{
    /* The window style reserves fourteen pixels horizontally and seven vertically
     * on each side of its client area. Wall strips of equal colour are contiguous. */
    if (client->x < 14 || client->y < 7 || client->width <= 0 || client->height <= 0)
        return;
    unsigned x = client->x - 14, y = client->y - 7;
    unsigned w = client->width + 28, h = client->height + 14;
    unsigned face = vga ? 3 : 7, light = vga ? 2 : 15, dark = vga ? 4 : 8;
    w1_fill_rectangle(screen, x+4, y+2, w-8, 3, face);
    w1_fill_rectangle(screen, x+4, y+h-5, w-8, 3, face);
    w1_fill_rectangle(screen, x+4, y+5, 6, h-10, face);
    w1_fill_rectangle(screen, x+w-10, y+5, 6, h-10, face);

    w1_fill_rectangle(screen, x, y, w-2, 1, light);
    w1_fill_rectangle(screen, x, y+1, w-4, 1, light);
    w1_fill_rectangle(screen, x+15, y+h-7, w-25, 1, light);
    w1_fill_rectangle(screen, x+16, y+h-6, w-26, 1, light);
    w1_fill_rectangle(screen, x, y+2, 2, h-3, light);
    w1_fill_rectangle(screen, x+2, y+2, 2, h-4, light);
    w1_fill_rectangle(screen, x+w-14, y+7, 1, h-14, light);
    w1_fill_rectangle(screen, x+w-13, y+8, 2, h-15, light);
    w1_fill_rectangle(screen, x+w-11, y+9, 1, h-16, light);

    w1_fill_rectangle(screen, x+14, y+h-7, 1, 2, dark);
    w1_fill_rectangle(screen, x+15, y+h-6, 1, 1, dark);
    w1_fill_rectangle(screen, x+w-13, y+5, 2, 3, dark);
    w1_fill_rectangle(screen, x+w-11, y+5, 1, 4, dark);
    w1_fill_rectangle(screen, x+w-4, y+1, 2, h-1, dark);
    w1_fill_rectangle(screen, x+w-2, y, 2, h, dark);
    w1_fill_rectangle(screen, x+10, y+5, w-23, 2, dark);
    w1_fill_rectangle(screen, x+2, y+h-2, w-6, 1, dark);
    w1_fill_rectangle(screen, x, y+h-1, w-4, 1, dark);
    w1_fill_rectangle(screen, x+10, y+7, 4, h-12, dark);
}
