/* Strategic-map reports: army, hero, site, vector-route and production markers. */
#include "war_report_internal.h"
#include "board_overlays.h"

enum ArmyMarkerMode { FACTION_MARKERS, HERO_MARKERS, MOVEMENT_MARKERS };

typedef struct {
    W1Picture *screen;
    unsigned color;
} W1ScreenDots;

static void screen_dot_ink(void *context, unsigned color)
{
    ((W1ScreenDots *)context)->color = color;
}

static void screen_dot_fill(void *context, unsigned x, unsigned y, unsigned width, unsigned height)
{
    W1ScreenDots *dots = context;
    w1_fill_rectangle(dots->screen, x, y, width, height, dots->color);
}

static const W1ReportDotPainter screen_dots = {screen_dot_ink, screen_dot_fill};

/* The painter gets the ink of each phase (the shadows, then the dots) even when nothing is drawn, as the original
   sets its ink before it counts; `draw` says whether the dots are painted. */
static int16_t draw_report_army_markers(const W1ReportDotPainter *painter, void *context, int draw,
                                        const W1Production *world, int side, enum ArmyMarkerMode mode, int vga)
{
    if ((unsigned)side >= 8) return 0;

    unsigned white = vga ? 1 : 15, red = vga ? 13 : 12;
    unsigned shadow = side == 7 ? red : 0;
    unsigned face = mode == FACTION_MARKERS ? w1_report_colors[vga != 0][side] : white;
    int16_t count = 0;
    /* Draw all shadows for this faction before drawing its colored dots. */
    painter->ink(context, shadow);
    if (draw) {
        for (int i = world->high_water - 1; i >= 0; --i) {
            const W1Army *unit = &world->armies[i];
            if (unit->owner != side || (mode == HERO_MARKERS ? unit->type != 15 : unit->x == -1)) continue;
            unsigned x = 411 + 2*unit->x, y = 7 + unit->y;
            painter->fill(context, x+3, y, 1, 1);
            painter->fill(context, x, y+1, 4, 1);
        }
    }
    painter->ink(context, face);
    unsigned ink = face;
    for (int i = world->high_water - 1; i >= 0; --i) {
        const W1Army *unit = &world->armies[i];
        if (unit->owner != side || (mode == HERO_MARKERS && unit->type != 15)) continue;
        ++count;
        if (!draw || (mode != HERO_MARKERS && unit->x == -1)) continue;
        unsigned color = face;
        if (mode == MOVEMENT_MARKERS && unit->moves && (unit->flags & 0x41) == 1) color = red;
        if (color != ink) {
            painter->ink(context, color);
            ink = color;
        }
        painter->fill(context, 411 + 2*unit->x, 7 + unit->y, 3, 1);
    }
    return count;
}

static int16_t draw_screen_markers(W1Picture *screen, const W1Production *world, int side,
                                   enum ArmyMarkerMode mode, int vga)
{
    W1ScreenDots dots = {screen, 0};
    return draw_report_army_markers(&screen_dots, &dots, screen != NULL, world, side, mode, vga);
}

int16_t w1_draw_report_armies_with(const W1ReportDotPainter *painter, void *context, int draw,
                                   const W1Production *world, int side, int vga)
{
    return draw_report_army_markers(painter, context, draw, world, side, FACTION_MARKERS, vga);
}

int16_t w1_draw_report_armies(W1Picture *screen, const W1Production *world, int side, int vga)
{
    return draw_screen_markers(screen, world, side, FACTION_MARKERS, vga);
}

const char *w1_draw_find_heroes(W1Picture *screen, const W1Production *world, int vga)
{
    return draw_screen_markers(screen, world, world->player, HERO_MARKERS, vga)
        ? "Your heroes..." : "You have no heroes!";
}

void w1_show_special_location_status_map(const W1SavedGame *game,
                                         void (*draw_marker)(void *context, int site, int kind), void *context)
{
    for (int i = W1_RUIN_COUNT - 1; i >= 0; --i) {
        const W1SiteRecord *site = &game->inventory.sites[i];
        if ((unsigned)site->x >= W1_MAP_WIDTH || (unsigned)site->y >= W1_MAP_HEIGHT) continue;
        int marker = 0;
        if (site->type == 3) marker = 4;
        else if (site->type == 1) marker = 7;
        else if (site->type == 2) {
            if ((i == 1 && game->seer_used) || (i == 7 && game->oracle_used)) marker = 3;
        } else if (game->production.tiles[site->y * W1_MAP_WIDTH + site->x] & 0x8000) marker = 3;
        draw_marker(context, i, marker);
    }
}

typedef struct {
    W1Picture *screen;
    const W1Picture *sprites;
    const W1SavedGame *game;
    const W1Production *world;
} W1MapPaint;

static void paint_site_marker(void *context, int i, int kind)
{
    const W1MapPaint *paint = context;
    const W1SiteRecord *site = &paint->game->inventory.sites[i];
    w1_draw_strategic_marker(paint->sprites, paint->screen, 408, 5, site->x, site->y, kind);
}

const char *w1_paint_special_location_map(W1Picture *screen, const W1Picture *sprites, const W1SavedGame *game)
{
    W1MapPaint paint = {screen, sprites, game, NULL};
    w1_show_special_location_status_map(game, paint_site_marker, &paint);
    return "Status of special locations";
}

const char *w1_draw_army_info(W1Picture *screen, const W1Production *world, int vga)
{
    draw_screen_markers(screen, world, world->player, MOVEMENT_MARKERS, vga);
    return "Your armies ...";
}

void w1_draw_report_picture(W1Picture *screen, const W1Picture *sprites, unsigned sx,
                                unsigned sy, unsigned width, unsigned height, unsigned x, unsigned y)
{
    for (unsigned dy = 0; dy < height; ++dy) {
        for (unsigned dx = 0; dx < width; ++dx) {
            unsigned from = sx+dx, to = x+dx;
            uint8_t source_bit = (uint8_t)(0x80u >> (from % 8));
            uint8_t target_bit = (uint8_t)(0x80u >> (to % 8));
            for (unsigned p = 0; p < 4; ++p) {
                uint8_t value = sprites->planes[p][(sy+dy)*sprites->stride + from/8];
                uint8_t *pixel = screen->planes[p] + (y+dy)*screen->stride + to/8;
                if (value & source_bit) *pixel |= target_bit;
                else *pixel &= (uint8_t)~target_bit;
            }
        }
    }
}

void w1_draw_vector_arrival_button(W1Picture *screen, const W1Picture *sprites, int keep_showing, int pressed)
{
    unsigned sy = keep_showing ? 153 : 127;
    w1_draw_report_picture(screen, sprites, keep_showing ? 464 : 416, sy + (pressed ? 13 : 0),
                        keep_showing ? 48 : 96, 13, keep_showing ? 39 : 520, 183);
}

void w1_draw_route_notice(W1Picture *screen, const W1Picture *scenery, enum W1RouteNotice notice)
{
    unsigned y = notice == W1_ROUTE_FULL ? 165 : notice == W1_ROUTE_SELF ? 181 : 0;
    w1_draw_report_picture(screen, scenery, 600, y, 34, 16, 27, 14);
}

static void draw_production_marker(W1Picture *screen, const W1Picture *sprites, unsigned sx,
                                   unsigned sy, unsigned width, unsigned height, unsigned x, unsigned y)
{
    if (x >= 224 || y >= 160) return;
    if (x+width > 224) width = 224-x;
    if (y+height > 160) height = 160-y;
    w1_draw_report_picture(screen, sprites, sx, sy, width, height, 408+x, 5+y);
}

static void draw_route_border(W1Picture *screen, const W1Picture *sprites, unsigned sy,
                              unsigned x, unsigned y)
{
    draw_production_marker(screen, sprites, 400, sy, 8, 5, x, y);
    /* The original scratch picture is 28 bytes wide. A border crossing its
     * last byte continues at the left edge of the following scanline. */
    if (x < 224 && x+8 > 224)
        draw_production_marker(screen, sprites, 400+224-x, sy, x+8-224, 5, 0, y+1);
}

void w1_draw_vector_review_map(const W1Production *world, int reviewed,
                               const W1VectorMapPainter *painter, void *context)
{
    if ((unsigned)reviewed >= W1_CITY_COUNT) return;
    const W1ProductionCity *origin = &world->cities[reviewed];
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        const W1ProductionCity *city = &world->cities[i];
        if (city->owner != world->player || (unsigned)city->x >= W1_MAP_WIDTH ||
            (unsigned)city->y >= W1_MAP_HEIGHT) continue;
        unsigned x = 2*city->x + 1, y = city->y + 1;
        for (int j = W1_CITY_COUNT - 1; j >= 0; --j) {
            const W1ProductionCity *sender = &world->cities[j];
            /* The original repeats the border once per route that ends here. */
            if (sender->vector_enabled && sender->vector_x == city->x && sender->vector_y == city->y)
                painter->route_border(context, 0, x, y);
        }
        int marker = 0;
        if (i != reviewed) {
            if (city->vector_enabled && city->vector_x == origin->x && city->vector_y == origin->y)
                painter->route_border(context, 1, x, y);
            marker = city->remaining ? 4 : 3;
        }
        painter->marker(context, i, marker);
    }
}

static void paint_route_border(void *context, int incoming, unsigned x, unsigned y)
{
    const W1MapPaint *paint = context;
    draw_route_border(paint->screen, paint->sprites, incoming ? 117 : 112, x, y);
}

static void paint_city_marker(void *context, int i, int kind)
{
    const W1MapPaint *paint = context;
    const W1ProductionCity *city = &paint->world->cities[i];
    w1_draw_strategic_marker(paint->sprites, paint->screen, 408, 5, city->x, city->y, kind);
}

void w1_paint_vector_review_map(W1Picture *screen, const W1Picture *sprites,
                                const W1Production *world, int reviewed)
{
    static const W1VectorMapPainter painter = {paint_route_border, paint_city_marker};
    W1MapPaint paint = {screen, sprites, NULL, world};
    w1_draw_vector_review_map(world, reviewed, &painter, &paint);
}

int16_t w1_draw_production_indicators_with(W1ProductionMarker marker, void *context, int draw,
                                           const W1SavedGame *game, int side)
{
    if ((unsigned)side >= 8 || !game->alive[side] || game->city_counts[side] < 1) return 0;

    enum { INACTIVE = 1, VECTORING, LOCAL };
    unsigned production = 0;
    uint8_t status[W1_CITY_COUNT] = {0};
    const W1ProductionCity *cities = game->production.cities;
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        if (cities[i].owner != side) continue;
        if (cities[i].remaining < 1) status[i] = INACTIVE;
        else {
            ++production;
            status[i] = cities[i].vector_enabled ? VECTORING : LOCAL;
        }
    }
    if (draw) {
        uint8_t group[W1_CITY_COUNT] = {0};
        uint8_t next = 1;
        static const uint8_t status_y[] = {0, 122, 117, 112};
        for (int i = 0; i < W1_CITY_COUNT; ++i) {
            if (status[i] != VECTORING || group[i]) continue;
            int x = cities[i].vector_x, y = cities[i].vector_y;
            int destination = 0;
            while (destination < W1_CITY_COUNT &&
                   (cities[destination].x != x || cities[destination].y != y)) ++destination;
            if (destination == W1_CITY_COUNT) continue;
            group[destination] = next;
            for (int j = 0; j < W1_CITY_COUNT; ++j) {
                if (cities[j].owner == side && cities[j].vector_enabled &&
                    cities[j].vector_x == x && cities[j].vector_y == y)
                    group[j] = next;
            }
            if (next < 15) ++next;
        }
        for (int i = 0; i < W1_CITY_COUNT; ++i) {
            if (!status[i]) continue;
            unsigned x = 2*cities[i].x+1, y = cities[i].y+1;
            unsigned sx = 408, sy = status_y[status[i]];
            if (group[i]) {
                marker(context, 400, sy, 8, 5, x, y);
                if (status[i] == VECTORING) sx = 400;
                sy = 123+4*group[i];
            }
            marker(context, sx, sy, 6, 3, x+1, y+1);
        }
    }
    return (int16_t)(production * 100 / game->city_counts[side]);
}

typedef struct {
    W1Picture *screen;
    const W1Picture *sprites;
} W1ProductionPaint;

static void paint_production_marker(void *context, unsigned sx, unsigned sy, unsigned width, unsigned height,
                                    unsigned x, unsigned y)
{
    const W1ProductionPaint *paint = context;
    draw_production_marker(paint->screen, paint->sprites, sx, sy, width, height, x, y);
}

int16_t w1_draw_production_indicators(W1Picture *screen, const W1Picture *sprites,
                                      const W1SavedGame *game, int side)
{
    W1ProductionPaint paint = {screen, sprites};
    return w1_draw_production_indicators_with(paint_production_marker, &paint, screen != NULL, game, side);
}
