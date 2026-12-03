#include "faction_options.h"
#include "board_text.h"
#include <stdlib.h>
#include <string.h>

void w1_open_faction_options(W1FactionOptions *panel, const W1SavedGame *game)
{
    panel->active = 1;
    panel->focus = 0;
    for (int side = 0; side < 8; ++side)
        panel->computer_level[side] = game->diplomacy.human[side] == 1 ? 3 : game->difficulty[side];
}

int w1_apply_faction_option(W1FactionOptions *panel, W1SavedGame *game, unsigned control)
{
    if (!panel->active) return 0;
    if (control == W1_OPTIONS_OK) {
        panel->active = 0;
    } else if (control == W1_OPTIONS_INTENSE) {
        game->intense_combat ^= 1;
    } else if (control >= W1_OPTIONS_OBSERVE && control < W1_OPTIONS_HUMAN) {
        unsigned side = control - W1_OPTIONS_OBSERVE;
        if (!game->alive[side] || game->diplomacy.human[side] == 1) return 0;
        game->observe[side] ^= 1;
    } else if (control >= W1_OPTIONS_HUMAN && control < W1_OPTIONS_INTENSE) {
        unsigned side = control - W1_OPTIONS_HUMAN;
        if (!game->alive[side]) return 0;
        if (game->diplomacy.human[side] == 1) {
            game->diplomacy.human[side] = 0;
            game->difficulty[side] = panel->computer_level[side];
        } else {
            game->diplomacy.human[side] = 1;
        }
    } else if (control >= W1_OPTIONS_ENHANCE && control < W1_OPTIONS_ENHANCE + 8) {
        unsigned side = control - W1_OPTIONS_ENHANCE;
        if (!game->alive[side]) return 0;
        game->enhance[side] ^= 1;
    } else return 0;
    return 1;
}

enum { OPTIONS_LEFT = 22, OPTIONS_TOP = 12 };

static void option_position(unsigned control, int *x, int *y)
{
    if (!control) { *x = 0; *y = 0; }
    else if (control == W1_OPTIONS_OK) { *x = 267; *y = 132; }
    else if (control == W1_OPTIONS_INTENSE) { *x = 181; *y = 130; }
    else {
        unsigned base = control < W1_OPTIONS_HUMAN ? W1_OPTIONS_OBSERVE :
                        control < W1_OPTIONS_ENHANCE ? W1_OPTIONS_HUMAN : W1_OPTIONS_ENHANCE;
        *x = base == W1_OPTIONS_OBSERVE ? 7 : base == W1_OPTIONS_HUMAN ? 181 : 293;
        *y = 10 + 15*(control-base);
    }
}

void w1_move_option_focus(W1FactionOptions *panel, unsigned key)
{
    int x, y, best_forward = 32767, best_across = 32767;
    int horizontal = key == 9 || key == 0x10f || key == 0x14b || key == 0x14d;
    int sign = key == 0x10f || key == 0x14b || key == 0x148 ? -1 : 1;
    option_position(panel->focus, &x, &y);
    for (unsigned i = W1_OPTIONS_OBSERVE; i <= W1_OPTIONS_ENHANCE + 8; ++i) {
        unsigned control = i == W1_OPTIONS_ENHANCE + 8 ? W1_OPTIONS_OK : i;
        int cx, cy;
        option_position(control, &cx, &cy);
        int forward = sign * (horizontal ? cx-x : cy-y);
        int across = abs(horizontal ? cy-y : cx-x);
        if (forward <= 0 || (horizontal && across != 0)) continue;
        if (forward < best_forward || (forward == best_forward && across < best_across)) {
            best_forward = forward;
            best_across = across;
            panel->focus = control;
        }
    }
}

static void option_label(W1Picture *screen, const W1Picture *font, unsigned x, unsigned y, const char *text)
{
    w1_draw_label_field(screen, font, 0, OPTIONS_LEFT+x, OPTIONS_TOP+y,
                        text, (unsigned)strlen(text)*8+1, 0);
}

void w1_draw_faction_options(const W1FactionOptions *panel, const W1SavedGame *game, W1Picture *screen,
                             const W1Picture *font, const char factions[8][20])
{
    const W1Rectangle client = {OPTIONS_LEFT, OPTIONS_TOP, 332, 146};
    w1_draw_dialog_border(screen, &client, 1);
    w1_fill_rectangle(screen, client.x, client.y, client.width, client.height, 0);
    option_label(screen, font, 4, 1, "Observe");
    option_label(screen, font, 87, 1, "Player");
    option_label(screen, font, 180, 1, "Human");
    option_label(screen, font, 276, 1, "Enhance");
    for (int side = 0; side < 8; ++side) {
        unsigned y = 15 + 15*side;
        int human = game->diplomacy.human[side] == 1;
        char name[21];
        snprintf(name, sizeof name, "%.14s", factions[side]);
        if (!name[0]) snprintf(name, sizeof name, "Side %d", side+1);
        option_label(screen, font, 59, y, name);
        if (!game->alive[side]) continue;
        if (!human) option_label(screen, font, 7, y, game->observe[side] ? "[x]" : "[ ]");
        option_label(screen, font, 181, y, human ? "[x]" : "[ ]");
        if (!human) {
            char level[12];
            snprintf(level, sizeof level, "CPU %d", game->difficulty[side]);
            option_label(screen, font, 220, y, level);
        }
        option_label(screen, font, 293, y, game->enhance[side] ? "[x]" : "[ ]");
    }
    option_label(screen, font, 50, 135, "Intense Combat");
    option_label(screen, font, 181, 135, game->intense_combat ? "[x]" : "[ ]");
    option_label(screen, font, 267, 135, "OK");
    int x, y;
    option_position(panel->focus, &x, &y);
    if (panel->focus) option_label(screen, font, x-7, y+3, ">");
}

unsigned w1_faction_option_at(int x, int y)
{
    x -= OPTIONS_LEFT;
    y -= OPTIONS_TOP;
    if (y >= 10 && y < 130) {
        unsigned side = (unsigned)(y-10)/15;
        if (x >= 7 && x < 39) return W1_OPTIONS_OBSERVE + side;
        if (x >= 181 && x < 213) return W1_OPTIONS_HUMAN + side;
        if (x >= 293 && x < 325) return W1_OPTIONS_ENHANCE + side;
    }
    if (y >= 130 && y < 146 && x >= 181 && x < 213) return W1_OPTIONS_INTENSE;
    if (y >= 132 && y < 144 && x >= 267 && x < 299) return W1_OPTIONS_OK;
    return 0;
}
