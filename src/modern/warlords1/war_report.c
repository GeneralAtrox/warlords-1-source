#include "board_overlays.h"
#include "war_report.h"
#include "board_text.h"
#include "offensive_orders.h"
#include <stdio.h>
#include <string.h>

static const uint8_t report_colors[2][8] = {{15,14,11,12,10,5,9,0},{1,15,14,13,12,9,8,5}};

int w1_format_battle_message(char caption[64], const W1SavedGame *game, const char factions[][20],
                             const char suffixes[][40], enum W1BattleMessage kind, int name_index)
{
    const char *name;
    if ((unsigned)kind > W1_HERO_WON) return 0;
    if (kind == W1_HERO_WON) {
        if ((unsigned)name_index >= W1_HERO_SLOTS) return 0;
        name = (const char *)game->hero_name_bytes + 20 * name_index;
    } else {
        if ((unsigned)name_index >= 8) return 0;
        name = factions[name_index];
    }
    snprintf(caption,64,"%.20s%.39s",name,suffixes[kind]);
    return 1;
}

void w1_wait_for_input_or_timeout(int16_t ticks, uint32_t (*read_ticks)(void),
                                  int (*poll_input)(void *),
                                  void (*refresh_cursor)(void *), void *context)
{
    uint32_t now = read_ticks();
    uint32_t deadline = now + (uint32_t)(int32_t)ticks;
    while ((int32_t)now < (int32_t)deadline) {
        if (refresh_cursor) refresh_cursor(context);
        /* The DOS routine checks the absolute low word again in case the clock went backwards. */
        int16_t remaining = (int16_t)(deadline - now);
        if (remaining < 0) remaining = (int16_t)(-(int32_t)remaining);
        if (remaining > ticks || poll_input(context)) break;
        now = read_ticks();
    }
}

static void add_notice(W1WarNotices *notices, const char *src, int side, const char *faction)
{
    if (!*src || notices->count >= 16) return;
    char *dest=notices->messages[notices->count++];
    size_t i=0;
    while (*src && i<99) {
        if (src[0]=='%' && src[1]=='d') {
            dest[i++]=(char)('1'+side);
            src+=2;
        } else if (src[0]=='%' && src[1]=='s') {
            for (unsigned j=0;j<20 && faction[j] && i<99;++j) dest[i++]=faction[j];
            src+=2;
        } else dest[i++]=*src++;
    }
    dest[i]='\0';
}

void w1_collect_war_notices(W1WarNotices *pages, W1WarEnding *end, const W1WarNoticeText *text,
                            const char factions[][20])
{
    pages->index=pages->count=0;
    pages->timed_pages=0;
    for (unsigned side=0;side<8;++side) {
        unsigned mask=1u<<side;
        if (end->eliminated & mask) {
            if (end->timed_eliminations && !(end->eliminated_humans & mask))
                pages->timed_pages |= (uint16_t)(1u<<pages->count);
            add_notice(pages,text->line[(end->eliminated_humans & mask) ? 0 : 1],side,factions[side]);
        }
    }
    int first=0,last=0;
    switch (end->round_notice) {
    case W1_NO_SURVIVORS: first=2; last=5; break;
    case W1_HUMANS_DEFEATED: first=5; last=10; break;
    case W1_WAR_WON: first=10; last=13; break;
    default: break;
    }
    int winner=(unsigned)end->winner<8 ? end->winner : 0;
    for (int i=first;i<last;++i) add_notice(pages,text->line[i],winner,factions[winner]);
    if (end->show_demo_limit) {
        add_notice(pages,text->line[13],0,"");
        add_notice(pages,text->line[14],0,"");
    }
    end->round_notice=W1_WAR_ONGOING;
    end->eliminated=end->eliminated_humans=end->show_demo_limit=0;
}




void w1_draw_war_report_heading(W1Picture *screen, const W1Picture *font, const W1WarReportText *text, int vga)
{
    unsigned shadow = vga ? 5 : 8;
    w1_fill_rectangle(screen,535,167,1,32,vga ? 2 : 15);
    w1_fill_rectangle(screen,533,167,1,32,shadow);
    if (text) w1_draw_fantasy_text(screen,font,text->glyph_width,550,178,text->title);
    w1_fill_rectangle(screen,16,167,2,32,shadow);
}

void w1_draw_notice_caption(W1Picture *screen, const W1Picture *font, const W1WarReportText *text,
                        const char *message, unsigned y, int vga)
{
    unsigned width=0;
    for (const char *s=message;*s;++s) {
        unsigned c=(unsigned char)*s;
        width+=text->glyph_width[c>=32 && c<128 ? c-32 : 0];
    }
    w1_fill_rectangle(screen,8,167,624,32,vga ? 3 : 7);
    w1_draw_fantasy_text(screen,font,text->glyph_width,width<640 ? 320-width/2 : 0,y,message);
}

void w1_draw_war_notice(W1Picture *screen, const W1Picture *font, const W1WarReportText *text,
                        const char *message, int vga)
{
    w1_draw_notice_caption(screen, font, text, message, 178, vga);
}

void w1_draw_war_bar(W1Picture *screen, unsigned side, int16_t score, int vga)
{
    if (side>=8 || score<0 || score>500) return;
    unsigned y=168+4*side;
    unsigned shadow=vga ? (side==7 ? 13 : 5) : 8;
    w1_fill_rectangle(screen,19,y,(unsigned)score,2,report_colors[vga!=0][side]);
    w1_fill_rectangle(screen,18,y,1,2,shadow);
    w1_fill_rectangle(screen,18,y+2,score>2 ? (unsigned)score-2 : 1,1,shadow);
}

void w1_draw_war_report(W1Picture *screen, const W1Picture *font, const W1WarReportText *text,
                        const int16_t scores[8], int vga)
{
    w1_fill_rectangle(screen,8,167,624,32,vga ? 3 : 7);
    w1_draw_war_report_heading(screen,font,text,vga);
    for (unsigned side=0;side<8;++side) w1_draw_war_bar(screen,side,scores[side],vga);
}

void w1_draw_gold_report(W1Picture *screen, const W1Picture *font, const W1WarReportText *text,
                         const W1SavedPlayer players[8], int vga)
{
    W1WarReportText heading = *text;
    int16_t bars[8];
    strcpy(heading.title, "Gold");
    for (int side = 0; side < 8; ++side) {
        int width = players[side].gold / 20;
        bars[side] = (int16_t)(width < 1 ? 1 : width > 500 ? 500 : width);
    }
    w1_draw_war_report(screen, font, &heading, bars, vga);
}

void w1_draw_cities_report(W1Picture *screen, const W1Picture *font, const W1WarReportText *text,
                           const int16_t cities[8], int vga)
{
    W1WarReportText heading = *text;
    int16_t bars[8];
    strcpy(heading.title, "Cities");
    for (int side = 0; side < 8; ++side)
        bars[side] = (int16_t)((int32_t)cities[side] * 500 / W1_CITY_COUNT);
    w1_draw_war_report(screen, font, &heading, bars, vga);
}

enum ArmyMarkerMode { FACTION_MARKERS, HERO_MARKERS, MOVEMENT_MARKERS };

static int16_t draw_report_army_markers(W1Picture *screen, const W1Production *world, int side,
                                        enum ArmyMarkerMode mode, int vga)
{
    if ((unsigned)side >= 8) return 0;

    unsigned white = vga ? 1 : 15, red = vga ? 13 : 12;
    unsigned shadow = side == 7 ? red : 0;
    int16_t count = 0;
    /* Draw all shadows for this faction before drawing its colored dots. */
    if (screen) {
        for (int i = world->high_water - 1; i >= 0; --i) {
            const W1Army *unit = &world->armies[i];
            if (unit->owner != side || (mode == HERO_MARKERS ? unit->type != 15 : unit->x == -1)) continue;
            unsigned x = 411 + 2*unit->x, y = 7 + unit->y;
            w1_fill_rectangle(screen, x+3, y, 1, 1, shadow);
            w1_fill_rectangle(screen, x, y+1, 4, 1, shadow);
        }
    }
    for (int i = world->high_water - 1; i >= 0; --i) {
        const W1Army *unit = &world->armies[i];
        if (unit->owner != side || (mode == HERO_MARKERS && unit->type != 15)) continue;
        ++count;
        if (!screen || (mode != HERO_MARKERS && unit->x == -1)) continue;
        unsigned color = white;
        if (mode == FACTION_MARKERS) color = report_colors[vga != 0][side];
        else if (mode == MOVEMENT_MARKERS && unit->moves && (unit->flags & 0x41) == 1) color = red;
        w1_fill_rectangle(screen, 411 + 2*unit->x, 7 + unit->y, 3, 1, color);
    }
    return count;
}

int16_t w1_draw_report_armies(W1Picture *screen, const W1Production *world, int side, int vga)
{
    return draw_report_army_markers(screen, world, side, FACTION_MARKERS, vga);
}

const char *w1_draw_find_heroes(W1Picture *screen, const W1Production *world, int vga)
{
    return draw_report_army_markers(screen, world, world->player, HERO_MARKERS, vga)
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
    draw_report_army_markers(screen, world, world->player, MOVEMENT_MARKERS, vga);
    return "Your armies ...";
}

void w1_draw_armies_report(W1Picture *screen, const W1Picture *font, const W1WarReportText *text,
                          const W1Production *world, int vga)
{
    W1WarReportText heading = *text;
    int16_t bars[8];
    strcpy(heading.title, "Armies");
    for (int side = 0; side < 8; ++side) {
        int16_t count = w1_draw_report_armies(screen, world, side, vga);
        bars[side] = count > 500 ? 500 : count;
    }
    w1_draw_war_report(screen, font, &heading, bars, vga);
}

static void draw_report_picture(W1Picture *screen, const W1Picture *sprites, unsigned sx,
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
    draw_report_picture(screen, sprites, keep_showing ? 464 : 416, sy + (pressed ? 13 : 0),
                        keep_showing ? 48 : 96, 13, keep_showing ? 39 : 520, 183);
}

void w1_draw_route_notice(W1Picture *screen, const W1Picture *scenery, enum W1RouteNotice notice)
{
    unsigned y = notice == W1_ROUTE_FULL ? 165 : notice == W1_ROUTE_SELF ? 181 : 0;
    draw_report_picture(screen, scenery, 600, y, 34, 16, 27, 14);
}

static void draw_production_marker(W1Picture *screen, const W1Picture *sprites, unsigned sx,
                                   unsigned sy, unsigned width, unsigned height, unsigned x, unsigned y)
{
    if (x >= 224 || y >= 160) return;
    if (x+width > 224) width = 224-x;
    if (y+height > 160) height = 160-y;
    draw_report_picture(screen, sprites, sx, sy, width, height, 408+x, 5+y);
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

int16_t w1_draw_production_indicators(W1Picture *screen, const W1Picture *sprites,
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
    if (screen) {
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
                draw_production_marker(screen, sprites, 400, sy, 8, 5, x, y);
                if (status[i] == VECTORING) sx = 400;
                sy = 123+4*group[i];
            }
            draw_production_marker(screen, sprites, sx, sy, 6, 3, x+1, y+1);
        }
    }
    return (int16_t)(production * 100 / game->city_counts[side]);
}

void w1_draw_production_report(W1Picture *screen, const W1Picture *font, const W1Picture *sprites,
                              const W1WarReportText *text, const W1SavedGame *game, int vga)
{
    W1WarReportText heading = *text;
    int16_t bars[8];
    strcpy(heading.title, "Produce");
    for (int side = 0; side < 8; ++side) {
        int16_t width = 4*w1_draw_production_indicators(side == game->production.player ? screen : NULL,
                                                     sprites, game, side);
        bars[side] = width > 500 ? 500 : width;
    }
    w1_draw_war_report(screen, font, &heading, bars, vga);
}

static void draw_report_dialog(W1Picture *screen, unsigned top, unsigned height, int vga)
{
    unsigned light = vga ? 2 : 15, shade = vga ? 4 : 8, fill = vga ? 3 : 7;
    w1_fill_rectangle(screen, 14, top-7, 348, height+14, light);
    w1_fill_rectangle(screen, 18, top-5, 340, height+10, fill);
    w1_fill_rectangle(screen, 358, top-6, 4, height+11, shade);
    w1_fill_rectangle(screen, 360, top-7, 2, 1, shade);
    w1_fill_rectangle(screen, 16, top+height+5, 346, 1, shade);
    w1_fill_rectangle(screen, 14, top+height+6, 348, 1, shade);
    w1_fill_rectangle(screen, 24, top-2, 328, height+4, shade);
    w1_fill_rectangle(screen, 28, top, 320, height, fill);
    w1_fill_rectangle(screen, 348, top, 1, 1, light);
    w1_fill_rectangle(screen, 348, top+1, 3, 1, light);
    w1_fill_rectangle(screen, 348, top+2, 4, height-2, light);
    w1_fill_rectangle(screen, 29, top+height, 323, 1, light);
    w1_fill_rectangle(screen, 30, top+height+1, 322, 1, light);
}

static const uint16_t art_rect[10][6] = {
    {112,0,64,64,72,46}, {48,0,64,64,64,44}, {0,0,48,68,72,44}, {264,0,60,56,72,48},
    {312,56,96,64,56,46}, {0,68,88,38,56,58}, {176,0,88,64,64,46}, {320,0,80,52,56,50},
    {216,64,96,50,56,48}, {88,64,128,42,40,56}
};

int w1_load_city_unit_art(W1Picture *art, W1Edition edition, const char *path, unsigned unit)
{
    if (unit >= W1_CITY_UNIT_TYPES) return 0;
    if (edition == W1_DEMO_102)
        return w1_load_ilbm_pixels(art, path);

    const uint16_t *r = art_rect[unit];
    return w1_load_packed_picture_region(art, path, r[0], r[1], r[2], r[3]);
}

void w1_draw_city_unit_details(W1Picture *screen, const W1Picture *fantasy, const W1Picture *fallback,
                               const W1Picture *art, const W1WarReportText *text,
                               const W1ProductionCity *city, unsigned unit, const char *name, int vga)
{
    if (unit >= W1_CITY_UNIT_TYPES) return;
    draw_report_dialog(screen, 40, 90, vga);
    const uint16_t *r = art_rect[unit];
    if (art && art->width == r[2] && art->height == r[3])
        draw_report_picture(screen, art, 0, 0, r[2], r[3], r[4], r[5]);
    else if (art && art->width >= r[0]+r[2] && art->height >= r[1]+r[3])
        draw_report_picture(screen, art, r[0], r[1], r[2], r[3], r[4], r[5]);

    char movement[20], strength[20];
    snprintf(movement, sizeof movement, "Move: %d", city->moves[unit]);
    snprintf(strength, sizeof strength, "Strength: %d", city->strength[unit]);
    const char *labels[4];
    labels[0] = name;
    labels[1] = city->name;
    labels[2] = movement;
    labels[3] = strength;
    for (unsigned i = 0; i < 4; ++i) {
        if (fantasy && fantasy->height)
            w1_draw_fantasy_text(screen, fantasy, text->glyph_width, 188, 48+16*i, labels[i]);
        else if (fallback && fallback->height)
            w1_draw_board_text(screen, fallback, 0, 23, 48+16*i, labels[i], (unsigned)strlen(labels[i]));
    }
}

void w1_draw_hatreds_report(W1Picture *screen, const W1Picture *fantasy, const W1Picture *fallback,
                           const W1Picture *sprites, const W1Picture *scenery,
                           const W1WarReportText *text, const W1SavedGame *game,
                           const char factions[8][20], W1Edition edition, int vga)
{
    static const char *const original_factions[] = {
        "Sirians", "Storm Giants", "Grey Dwarves", "Orcs of Kor",
        "Elvallie", "Selentines", "Horse Lords", "Lord Bane"
    };
    static const char *const attitudes[] = {
        "Apathy", "Distrust", "Dislike", "Disdain", "Disgust", "Hatred", "Loathing"
    };
    draw_report_dialog(screen, 15, 140, vga);

    int16_t leader = -1;
    int lead = edition == W1_RETAIL_210 ? w1_measure_city_lead(game, &leader) : 0;
    int player = game->production.player;
    for (int side = 0; side < 8; ++side) {
        int human = game->diplomacy.human[side] != 0;
        int target = game->diplomacy.war_target[side];
        const char *name = factions && factions[side][0] ? factions[side] : original_factions[side];
        const char *status = "Deceased";
        unsigned sx = 560, sy = 120;
        if (game->alive[side]) {
            sx = 600;
            sy = 148;
            status = "Human";
            if (!human) {
                uint16_t hostility = (uint16_t)game->diplomacy.hostility[side][player];
                if (leader == player) hostility += (uint16_t)lead;
                int rating = (int16_t)hostility;
                if (rating < 0) rating = 0;
                if (rating > 5) rating = 5;
                status = attitudes[target == player ? 6 : rating];
                if ((unsigned)target < 8) sy = 20+16*target;
            }
        }
        unsigned icon_x = 360, icon_y = 112;
        if (!human) {
            unsigned difficulty = (unsigned)game->difficulty[side] & 3;
            icon_x = difficulty % 2 ? 360 : 328;
            icon_y = difficulty >= 2 ? 142 : 127;
        }
        unsigned y = 16+16*side;
        if (fantasy && fantasy->height) {
            w1_draw_fantasy_text(screen, fantasy, text->glyph_width, 36, y+5, name);
            w1_draw_fantasy_text(screen, fantasy, text->glyph_width, 220, y+5, status);
        } else if (fallback && fallback->height) {
            w1_draw_board_text(screen, fallback, 0, 4, y+5, name, (unsigned)strlen(name));
            w1_draw_board_text(screen, fallback, 0, 27, y+5, status, (unsigned)strlen(status));
        }
        draw_report_picture(screen, sprites, icon_x, icon_y, 32, 15, 176, y);
        draw_report_picture(screen, scenery, sx, sy, 32, 16, 312, y);
    }
}
