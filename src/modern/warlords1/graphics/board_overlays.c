#include "board_overlays.h"
#include <string.h>

/* In EGA mode, the original masks copy whole words and round x down to
 * the preceding byte. Rectangles can run into the padding of the viewport. */
static void draw_masked_sprite(const W1BoardSprites *sprites, W1Picture *destination,
                               int sx, int sy, int width, int height, int dx, int dy)
{
    const W1Picture *sheet = sprites->army_sheet;
    int line, byte, plane;
    unsigned packed_stride = (destination->width + 15u) / 16u * 2u;
    size_t target_size = (size_t)packed_stride * destination->height;
    for (line = 0; line < height; ++line) {
        size_t from = (size_t)(sy + line) * sheet->stride + sx / 8;
        size_t to = (size_t)(dy + line) * packed_stride + dx / 8;
        for (byte = 0; byte < width / 8; ++byte) {
            uint8_t keep = 0xff;
            if (to >= target_size || (size_t)byte >= target_size - to)
                break;
            size_t offset = to + byte;
            if (destination->stride != packed_stride) {
                /* On the DOS scratch picture a sprite at the right edge may cross
                 * its padding and wrap onto the next row. Preserve those visible bytes
                 * without writing to the surrounding frame or its border. */
                unsigned column = dx / 8 + byte;
                unsigned row = dy + line;
                if (column >= packed_stride) {
                    column -= packed_stride;
                    ++row;
                }
                if (column >= (unsigned)(destination->width / 8)) continue;
                offset = (size_t)row * destination->stride + column;
            }
            for (plane = 0; plane < 4 && keep; ++plane) {
                uint8_t bits = sheet->planes[plane][from + byte];
                keep &= (sprites->transparent_color & (1 << plane)) ? bits : (uint8_t)~bits;
            }
            if (keep == 0xff) continue;
            for (plane = 0; plane < 4; ++plane) {
                uint8_t *pixel = destination->planes[plane] + offset;
                *pixel = (uint8_t)((*pixel & keep) | (sheet->planes[plane][from + byte] & ~keep));
            }
        }
    }
}

static void draw_army_icon(W1Picture *frame, const W1Picture *sheet, unsigned sx, unsigned sy,
                           unsigned x, unsigned y, unsigned transparent)
{
    if (x > frame->width || 32u > frame->width-x || y > frame->height ||
        14u > frame->height-y || sx > sheet->width || 32u > sheet->width-sx ||
        sy > sheet->height || 14u > sheet->height-sy) return;
    for (unsigned row = 0; row < 14; ++row) {
        for (unsigned column = 0; column < 32; ++column) {
            unsigned color = w1_read_picture_pixel(sheet, sx + column, sy + row);
            if (color == transparent) continue;
            size_t offset = (y+row)*frame->stride + (x+column)/8;
            uint8_t bit = (uint8_t)(0x80u >> ((x+column)%8));
            for (unsigned p = 0; p < 4; ++p) {
                if (color & (1u << p)) frame->planes[p][offset] |= bit;
                else frame->planes[p][offset] &= (uint8_t)~bit;
            }
        }
    }
}

void w1_draw_report_army_icon(W1Picture *frame, const W1Picture *sheet, unsigned side, unsigned type,
                             unsigned x, unsigned y, unsigned transparent)
{
    if (side < 9 && type < 16)
        draw_army_icon(frame, sheet, type * 32, side * 14, x, y, transparent);
}

void w1_draw_battle_flash(W1Picture *frame, const W1Picture *sheet, unsigned x, unsigned y)
{
    draw_army_icon(frame, sheet, 64, 126, x, y, 0);
}

static int tile_in_view(const W1Viewport *view, int x, int y, int tile_x, int tile_y)
{
    return x >= view->left && x <= view->right && y >= view->top && y <= view->bottom &&
           (tile_x == -1 || (x == tile_x && y == tile_y));
}

int selection_cursor_in_view(int column, int row)
{
    return (unsigned)column < 9 && (unsigned)row < 8;
}

void w1_draw_selection_cursor(const W1Picture *cursor, W1Picture *screen, int column, int row,
                              unsigned cell, unsigned color)
{
    unsigned line, byte, plane;
    if (!selection_cursor_in_view(column, row) || cell >= 8)
        return;
    for (line = 0; line < 20; ++line) {
        size_t src = ((cell / 4) * 20 + line) * cursor->stride + (cell % 4) * 8;
        size_t dst = ((unsigned)row * 20 + 5 + line) * screen->stride + (unsigned)column * 5 + 1;
        for (byte = 0; byte < 6; ++byte) {
            /* DOS builds the cursor mask with transparent color 13. It
             * chooses plane zero or one for each bit of the side's color. */
            uint8_t on = cursor->planes[0][src + byte], off = cursor->planes[1][src + byte];
            uint8_t keep = (uint8_t)(on & ~off & cursor->planes[2][src + byte] & cursor->planes[3][src + byte]);
            if (keep == 0xff) continue; /* All eight destination pixels remain visible. */
            for (plane = 0; plane < 4; ++plane) {
                uint8_t *pixel = &screen->planes[plane][dst + byte];
                uint8_t pattern = (color & (1U << plane)) ? on : off;
                *pixel = (uint8_t)((*pixel & keep) | (pattern & ~keep));
            }
        }
    }
}

int16_t w1_draw_ground_items(const W1SavedGame *game, const W1BoardSprites *sprites,
                             int tile_x, int tile_y)
{
    int i;
    for (i = W1_MAGIC_ITEMS - 1; i >= 0; --i) {
        const W1ItemRecord *item = &game->inventory.items[i];
        if (item->location == W1_ITEM_ON_GROUND && tile_in_view(&game->view, item->x, item->y, tile_x, tile_y))
            draw_masked_sprite(sprites, sprites->viewport, 192, 166, 64, 20,
                               (item->x - game->view.left) * 40, (item->y - game->view.top) * 20);
    }
    return 1;
}

void w1_draw_city_production_unit_icon(const W1BoardSprites *sprites, W1Picture *destination,
                                       int owner, int unit_type, int x, int y)
{
    draw_masked_sprite(sprites, destination, unit_type * 32, owner * 14, 32, 14, x, y);
}

void w1_draw_army_stack(const W1BoardSprites *sprites, W1Picture *army_layer, int owner,
                        int unit_type, int count, int column, int row)
{
    static const uint8_t flag_x[5] = {0, 0, 32, 64, 96}, flag_width[5] = {16, 16, 32, 32, 48};
    int x = column * 40, y = row * 20;
    w1_draw_city_production_unit_icon(sprites, army_layer, owner, unit_type, x + 12, y + 6);
    draw_masked_sprite(sprites, sprites->viewport, 32, 126, 32, 14, x + 3, y + 6);
    if (count > 4) {
        draw_masked_sprite(sprites, sprites->viewport, 160, 140 + owner * 5, 16, 5, x + 5, y + 8);
        count -= 4;
    }
    if (count > 4)
        count = 4;
    draw_masked_sprite(sprites, sprites->viewport, flag_x[count], 140 + owner * 5, flag_width[count],
                       5, x + 2, y + 1);
}

int16_t w1_draw_visible_armies(const W1SavedGame *game, const W1BoardSprites *sprites,
                               const W1Army *selected, int show_selected, int tile_x, int tile_y)
{
    static const uint8_t rank[16] = {4, 1, 0, 3, 6, 15, 2, 5, 7, 8, 10, 9, 13, 12, 11, 14};
    uint8_t count[9][8] = {{0}}, type[9][8];
    int i, column, row, selected_visible = 0;
    memset(type, 2, sizeof(type));
    for (i = game->production.high_water - 1; i >= 0; --i) {
        const W1Army *unit = &game->production.armies[i];
        if (unit->x == -1 || unit->owner == -1 || unit->type < 0 || unit->type >= 16 ||
            !tile_in_view(&game->view, unit->x, unit->y, tile_x, tile_y))
            continue;
        column = unit->x - game->view.left;
        row = unit->y - game->view.top;
        ++count[column][row];
        if (unit == selected && show_selected)
            selected_visible = 1;
        else if (rank[type[column][row]] < rank[unit->type])
            type[column][row] = (uint8_t)unit->type;
    }
    if (selected_visible)
        type[selected->x - game->view.left][selected->y - game->view.top] = (uint8_t)selected->type;
    for (column = 8; column >= 0; --column) {
        for (row = 7; row >= 0; --row) {
            if (count[column][row]) {
                int x = column + game->view.left, y = row + game->view.top;
                int owner = (game->production.tiles[y * W1_MAP_WIDTH + x] >> 7) & 15;
                if (owner <= 8)
                    w1_draw_army_stack(sprites, sprites->viewport, owner, type[column][row],
                                       count[column][row], column, row);
            }
        }
    }
    return 1;
}

void w1_draw_focus_marker(const W1Picture *sprites, W1Picture *frame, int anchor_x, int anchor_y,
                          unsigned transparent)
{
    if ((unsigned)anchor_x > 209 || (unsigned)anchor_y > 152) return;
    int x = 411 + 2 * anchor_x, y = 7 + anchor_y;
    for (int row = 0; row < 9 && y+row < frame->height; ++row) {
        for (int col = 0; col < 19; ++col) {
            unsigned color = w1_read_picture_pixel(sprites, 96 + col, 128 + row);
            if (color == transparent) continue;
            /* The original blitter addresses contiguous planes across the right edge. */
            size_t byte = (size_t)(y+row)*frame->stride + (x+col)/8;
            if (byte >= (size_t)frame->height * frame->stride) continue;
            uint8_t bit = 128u >> ((x+col) & 7);
            for (int p = 0; p < 4; ++p) {
                uint8_t *dst = &frame->planes[p][byte];
                if (color & (1u << p)) *dst |= bit;
                else *dst &= (uint8_t)~bit;
            }
        }
    }
}

void w1_draw_strategic_marker(const W1Picture *sprites, W1Picture *frame, int left, int top,
                              int tile_x, int tile_y, int marker)
{
    if ((unsigned)tile_x >= W1_MAP_WIDTH || (unsigned)tile_y >= W1_MAP_HEIGHT || (unsigned)marker > 8)
        return;
    int x = left + 2 + 2*tile_x, y = top + 2 + tile_y;
    for (int dy = 0; dy < 3; ++dy) {
        for (int dx = 0; dx < 6; ++dx) {
            int sx = 392+dx, sy = 112+3*marker+dy;
            int tx = x+dx, ty = y+dy;
            for (int plane = 0; plane < 4; ++plane) {
                uint8_t *pixel = frame->planes[plane] + (size_t)ty*frame->stride + tx/8;
                uint8_t mask = 128u >> (tx & 7);
                uint8_t source = sprites->planes[plane][(size_t)sy*sprites->stride+sx/8];
                if (source & (128u >> (sx & 7))) *pixel |= mask;
                else *pixel &= ~mask;
            }
        }
    }
}

void w1_draw_strategic_cities(const W1Production *world, const W1Picture *sprites,
                              W1Picture *frame, int left, int top)
{
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        const W1ProductionCity *city = &world->cities[i];
        int marker = city->owner;
        if (marker == 15) {
            if ((unsigned)city->x >= W1_MAP_WIDTH || (unsigned)city->y >= W1_MAP_HEIGHT) continue;
            if ((world->tiles[city->y*W1_MAP_WIDTH + city->x] & 127) != 12) continue;
            marker = 8;
        }
        w1_draw_strategic_marker(sprites, frame, left, top, city->x, city->y, marker);
    }
}

void w1_draw_city_vector_route(const W1Production *world, const W1Picture *sprites,
                               W1Picture *frame, int left, int top, int city)
{
    if ((unsigned)city >= W1_CITY_COUNT) return;
    const W1ProductionCity *origin = &world->cities[city];
    w1_draw_strategic_marker(sprites, frame, left, top, origin->x, origin->y, 0);
    if (!origin->remaining || !origin->vector_enabled) return;

    w1_draw_strategic_marker(sprites, frame, left, top, origin->x, origin->y, 1);
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        const W1ProductionCity *target = &world->cities[i];
        if (target->x == origin->vector_x && target->y == origin->vector_y) {
            w1_draw_strategic_marker(sprites, frame, left, top, target->x, target->y, 0);
            break;
        }
    }
}

void w1_draw_city_vector_targets_with(const W1Production *world, int city, W1CityMarker marker, void *context)
{
    if ((unsigned)city >= W1_CITY_COUNT) return;
    marker(context, city, 1);
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        const W1ProductionCity *target = &world->cities[i];
        if (i == city || target->owner != world->player) continue;
        int routes = 0;
        for (int j = W1_CITY_COUNT - 1; j >= 0; --j) {
            const W1ProductionCity *sender = &world->cities[j];
            if (sender->owner == world->player && sender->vector_enabled &&
                sender->vector_x == target->x && sender->vector_y == target->y)
                ++routes;
        }
        marker(context, i, routes < 4 ? 0 : 3);
    }
}

typedef struct {
    const W1Production *world;
    const W1Picture *sprites;
    W1Picture *frame;
    int left, top;
} W1CityMarkerPaint;

static void paint_city_marker(void *context, int city, int kind)
{
    const W1CityMarkerPaint *paint = context;
    const W1ProductionCity *at = &paint->world->cities[city];
    w1_draw_strategic_marker(paint->sprites, paint->frame, paint->left, paint->top, at->x, at->y, kind);
}

void w1_draw_city_vector_targets(const W1Production *world, const W1Picture *sprites,
                                 W1Picture *frame, int left, int top, int city)
{
    W1CityMarkerPaint paint = {world, sprites, frame, left, top};
    w1_draw_city_vector_targets_with(world, city, paint_city_marker, &paint);
}
