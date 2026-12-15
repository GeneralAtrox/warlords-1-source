/* Framed report dialogs: city unit details and the hatreds report. */
#include "war_report_internal.h"
#include "board_text.h"
#include "offensive_orders.h"
#include <stdio.h>
#include <string.h>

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

void w1_draw_city_unit_details_with(const W1UnitDetailsPainter *painter, void *context,
                                    const W1ProductionCity *city, unsigned unit, const char *name)
{
    if (unit >= W1_CITY_UNIT_TYPES) return;
    painter->art(context, art_rect[unit]);

    char movement[20], strength[20];
    snprintf(movement, sizeof movement, "Move: %d", city->moves[unit]);
    snprintf(strength, sizeof strength, "Strength: %d", city->strength[unit]);
    const char *labels[4];
    labels[0] = name;
    labels[1] = city->name;
    labels[2] = movement;
    labels[3] = strength;
    for (unsigned i = 0; i < 4; ++i) painter->text(context, i, labels[i]);
}

typedef struct {
    W1Picture *screen;
    const W1Picture *fantasy, *fallback, *art;
    const W1WarReportText *text;
} ScreenUnitDetails;

static void paint_unit_art(void *context, const uint16_t *r)
{
    ScreenUnitDetails *d = context;
    if (d->art && d->art->width == r[2] && d->art->height == r[3])
        w1_draw_report_picture(d->screen, d->art, 0, 0, r[2], r[3], r[4], r[5]);
    else if (d->art && d->art->width >= r[0]+r[2] && d->art->height >= r[1]+r[3])
        w1_draw_report_picture(d->screen, d->art, r[0], r[1], r[2], r[3], r[4], r[5]);
}

static void paint_unit_text(void *context, unsigned row, const char *label)
{
    ScreenUnitDetails *d = context;
    if (d->fantasy && d->fantasy->height)
        w1_draw_fantasy_text(d->screen, d->fantasy, d->text->glyph_width, 188, 48+16*row, label);
    else if (d->fallback && d->fallback->height)
        w1_draw_board_text(d->screen, d->fallback, 0, 23, 48+16*row, label, (unsigned)strlen(label));
}

void w1_draw_city_unit_details(W1Picture *screen, const W1Picture *fantasy, const W1Picture *fallback,
                               const W1Picture *art, const W1WarReportText *text,
                               const W1ProductionCity *city, unsigned unit, const char *name, int vga)
{
    static const W1UnitDetailsPainter painter = { paint_unit_art, paint_unit_text };
    ScreenUnitDetails details = { screen, fantasy, fallback, art, text };

    if (unit >= W1_CITY_UNIT_TYPES) return;
    draw_report_dialog(screen, 40, 90, vga);
    w1_draw_city_unit_details_with(&painter, &details, city, unit, name);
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
        w1_draw_report_picture(screen, sprites, icon_x, icon_y, 32, 15, 176, y);
        w1_draw_report_picture(screen, scenery, sx, sy, 32, 16, 312, y);
    }
}
