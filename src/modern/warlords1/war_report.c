#include "war_report_internal.h"
#include "board_text.h"
#include <stdio.h>
#include <string.h>

const uint8_t w1_report_colors[2][8] = {{15,14,11,12,10,5,9,0},{1,15,14,13,12,9,8,5}};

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
    w1_fill_rectangle(screen,19,y,(unsigned)score,2,w1_report_colors[vga!=0][side]);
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
