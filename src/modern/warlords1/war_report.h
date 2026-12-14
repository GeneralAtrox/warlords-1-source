#ifndef WARLORDS1_WAR_REPORT_H
#define WARLORDS1_WAR_REPORT_H
#include "picture.h"
#include "vector_review.h"
#include "endgame.h"
#include "battlefield.h"

typedef struct {
    uint8_t glyph_width[96];
    char title[12];
} W1WarReportText;

typedef struct { char line[16][64]; } W1WarNoticeText;
typedef struct {
    char messages[16][100];
    uint8_t index, count;
    uint16_t timed_pages;
} W1WarNotices;

int w1_format_battle_message(char caption[64], const W1SavedGame *game, const char factions[][20],
                             const char suffixes[][40], enum W1BattleMessage kind, int name_index);
void w1_wait_for_input_or_timeout(int16_t ticks, uint32_t (*read_ticks)(void),
                                  int (*poll_input)(void *),
                                  void (*refresh_cursor)(void *), void *context);
void w1_collect_war_notices(W1WarNotices *notices, W1WarEnding *end, const W1WarNoticeText *text,
                            const char factions[][20]);
void w1_draw_notice_caption(W1Picture *screen, const W1Picture *font, const W1WarReportText *text,
                            const char *message, unsigned y, int vga);
void w1_draw_war_notice(W1Picture *screen, const W1Picture *font, const W1WarReportText *text,
                        const char *message, int vga);

/* The original report uses only the bottom 32 lines of the map screen. */
void w1_draw_war_report(W1Picture *screen, const W1Picture *font, const W1WarReportText *text,
                        const int16_t scores[8], int vga);
void w1_draw_gold_report(W1Picture *screen, const W1Picture *font, const W1WarReportText *text,
                         const W1SavedPlayer players[8], int vga);
void w1_draw_cities_report(W1Picture *screen, const W1Picture *font, const W1WarReportText *text,
                           const int16_t cities[8], int vga);
int16_t w1_draw_report_armies(W1Picture *screen, const W1Production *world, int side, int vga);
typedef struct {
    /* Sets the ink of the next fills (called for each phase even when nothing is drawn); fill paints a rectangle. */
    void (*ink)(void *context, unsigned color);
    void (*fill)(void *context, unsigned x, unsigned y, unsigned width, unsigned height);
} W1ReportDotPainter;
int16_t w1_draw_report_armies_with(const W1ReportDotPainter *painter, void *context, int draw,
                                   const W1Production *world, int side, int vga);
const char *w1_draw_find_heroes(W1Picture *screen, const W1Production *world, int vga);
void w1_show_special_location_status_map(const W1SavedGame *game,
                                         void (*marker)(void *context, int site, int kind), void *context);
const char *w1_paint_special_location_map(W1Picture *screen, const W1Picture *sprites, const W1SavedGame *game);
const char *w1_draw_army_info(W1Picture *screen, const W1Production *world, int vga);
void w1_draw_armies_report(W1Picture *screen, const W1Picture *font, const W1WarReportText *text,
                          const W1Production *world, int vga);
void w1_draw_vector_arrival_button(W1Picture *screen, const W1Picture *sprites, int keep_showing, int pressed);
void w1_draw_route_notice(W1Picture *screen, const W1Picture *scenery, enum W1RouteNotice notice);
typedef struct {
    /* A border round a destination (incoming 0) or round a city sending here (1). */
    void (*route_border)(void *context, int incoming, unsigned x, unsigned y);
    void (*marker)(void *context, int city, int kind);
} W1VectorMapPainter;
void w1_draw_vector_review_map(const W1Production *world, int reviewed,
                               const W1VectorMapPainter *painter, void *context);
void w1_paint_vector_review_map(W1Picture *screen, const W1Picture *sprites,
                                const W1Production *world, int reviewed);
int16_t w1_draw_production_indicators(W1Picture *screen, const W1Picture *sprites,
                                      const W1SavedGame *game, int side);
/* The same through a marker callback (source x, y, size and the destination on the 224 by 160 map). */
typedef void (*W1ProductionMarker)(void *context, unsigned sx, unsigned sy, unsigned width, unsigned height,
                                   unsigned x, unsigned y);
int16_t w1_draw_production_indicators_with(W1ProductionMarker marker, void *context, int draw,
                                           const W1SavedGame *game, int side);
void w1_draw_production_report(W1Picture *screen, const W1Picture *font, const W1Picture *sprites,
                              const W1WarReportText *text, const W1SavedGame *game, int vga);
int w1_load_city_unit_art(W1Picture *art, W1Edition edition, const char *path, unsigned unit);
void w1_draw_city_unit_details(W1Picture *screen, const W1Picture *fantasy, const W1Picture *fallback,
                               const W1Picture *art, const W1WarReportText *text,
                               const W1ProductionCity *city, unsigned unit, const char *name, int vga);
/* The same through callbacks: the picture rectangle {source x, y, width, height, destination x, y} and the four
   labels (row 0..3: unit name, city name, "Move: %d", "Strength: %d"); the dialog frame is the caller's. */
typedef struct {
    void (*art)(void *context, const uint16_t rect[6]);
    void (*text)(void *context, unsigned row, const char *label);
} W1UnitDetailsPainter;
void w1_draw_city_unit_details_with(const W1UnitDetailsPainter *painter, void *context,
                                    const W1ProductionCity *city, unsigned unit, const char *name);
void w1_draw_hatreds_report(W1Picture *screen, const W1Picture *fantasy, const W1Picture *fallback,
                           const W1Picture *sprites, const W1Picture *scenery,
                           const W1WarReportText *text, const W1SavedGame *game,
                           const char factions[8][20], W1Edition edition, int vga);
void w1_draw_war_bar(W1Picture *screen, unsigned side, int16_t score, int vga);
void w1_draw_war_report_heading(W1Picture *screen, const W1Picture *font, const W1WarReportText *text, int vga);

#endif
