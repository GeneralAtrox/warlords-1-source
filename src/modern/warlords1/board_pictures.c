/* 11A6:067C's dialog pictures (RAZE 0, WLC 1, BEG 2, HEAD 3), COMBAT1/COMBAT2 (11A6:0388) and the
 * screens that show them. Each is skipped when its file is missing, as the demo's are. */
#include "board_internal.h"

static void put_pixel(W1Picture *picture, unsigned x, unsigned y, unsigned color)
{
    if (x >= picture->width || y >= picture->height) return;
    size_t index = (size_t)y * picture->stride + x / 8;
    uint8_t bit = (uint8_t)(0x80u >> (x & 7));
    for (unsigned plane = 0; plane < 4; ++plane) {
        if (color & (1u << plane)) picture->planes[plane][index] |= bit;
        else picture->planes[plane][index] &= (uint8_t)~bit;
    }
}

/* 34EF:0070 and the blit callbacks: copy a source rectangle to (dx, dy). A masked copy leaves
 * the destination where the source holds colour 0, the key 17F0:0662 builds COMBAT2's mask from. */
static void blit(const W1Picture *source, int sx, int sy, int width, int height, W1Picture *frame,
                 int dx, int dy, int masked)
{
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            unsigned u = (unsigned)(sx + x), v = (unsigned)(sy + y);
            if (u >= source->width || v >= source->height) continue;
            unsigned color = w1_read_picture_pixel(source, u, v);
            if (!masked || color) put_pixel(frame, (unsigned)(dx + x), (unsigned)(dy + y), color);
        }
    }
}

/* DS:06AA and DS:070A name "picts\": the folder that holds WLC. */
int load_picts_file(W1Picture *picture, const char *name)
{
    static const char tail[] = "WLC.PCK";
    size_t length = city_picture_path ? strlen(city_picture_path) : 0;
    if (active_edition != W1_RETAIL_210 || length < sizeof tail - 1) return 0;
    char *path = malloc(length + strlen(name) + 1);
    if (!path) return 0;
    strcpy(path, city_picture_path);
    strcpy(path + length - (sizeof tail - 1), name);
    memset(picture, 0, sizeof *picture);
    int loaded = w1_load_packed_picture(picture, "", path);
    free(path);
    return loaded;
}

static void show_caption(W1GameBoard *board, const char *text)
{
    if (fantasy_font.height && have_report_text > 0)
        w1_draw_war_notice(&board->frame, &fantasy_font, &report_text, text, 1);
    board->present(board, board->display);
}

/* 1B90:0730: the screen shown when a surrender scroll is refused. */
void show_no_quarter(W1GameBoard *board)
{
    if (!turns.ending.no_quarter) return;
    turns.ending.no_quarter = 0;
    if (!board->present || active_edition != W1_RETAIL_210) return;
    W1Picture head;
    show_caption(board, "Please wait ...");               /* 2D3C:083A(0x3725) */
    if (load_picts_file(&head, "HEAD.PCK")) {             /* 11A6:067C(3) */
        w1_fill_rectangle(&board->frame, 8, 5, 360, 160, 0);
        w1_fill_rectangle(&board->frame, 408, 5, 224, 160, 0);
        w1_apply_game_palette(&palettes, 2, 1, remember_color, board);   /* 1260:03D0(2) */
        blit(&head, 0, 0, 350, 156, &board->frame, 13, 7, 0);
        blit(&head, 352, 0, 219, 156, &board->frame, 409, 7, 0);
        w1_release_picture(&head);                        /* 3845:094E */
    }
    show_caption(board, "No Quarter !!!");                /* 1312:2016(0x3735) */
    /* The original waits for nothing here (1312:2016 only posts the caption and drains input).
     * Hostility is rerolled by w1_start_no_quarter_war; then palette 0 and the board return. */
    w1_apply_game_palette(&palettes, 0, 1, remember_color, board);
    draw_board(board);
}

/* 1B90:0434: while the surrender scroll waits for an answer, BEG fills both windows with
 * palette 1. Called at the end of every board redraw; leaving the phase restores palette 0. */
void paint_surrender_scroll(W1GameBoard *board)
{
    static W1Picture scroll;
    static int open;
    if (turns.phase != W1_TURN_SURRENDER) {
        if (open) {
            open = 0;
            w1_release_picture(&scroll);
            w1_apply_game_palette(&palettes, 0, 1, remember_color, board);
        }
        return;
    }
    if (!open) {
        open = 1;
        if (!load_picts_file(&scroll, "BEG.PCK")) return;  /* 11A6:067C(2) */
        w1_apply_game_palette(&palettes, 1, 1, remember_color, board);   /* 1260:03D0(1) */
    }
    if (!scroll.width) return;
    w1_fill_rectangle(&board->frame, 8, 5, 360, 160, 0);
    w1_fill_rectangle(&board->frame, 408, 5, 224, 160, 0);
    blit(&scroll, 0, 0, 350, 156, &board->frame, 13, 7, 0);
    blit(&scroll, 352, 0, 219, 156, &board->frame, 409, 7, 0);
}

/* 3043:009A after the confirmation: a tower becomes ruins (tile 12); a city is destroyed, then
 * RAZE fills the map window while the war sample plays. */
void raze_site(W1GameBoard *board)
{
    char line[64];
    int tower = construction.action == W1_RAZE_TOWER;
    int city = w1_owned_city_on_tile(&game.production, construction.x, construction.y);
    w1_raze_fortification(&construction, active_edition, &game);
    board_feedback = NULL;
    if (tower || city < 0) {
        draw_board(board);
        post_board_notice(board, "The tower is destroyed!"); /* DS:7532 */
        draw_board(board);
        return;
    }
    const char *name = game.production.cities[city].name;
    W1Picture raze;
    if (board->present) {
        show_caption(board, "Please wait ..");               /* DS:754A */
        if (load_picts_file(&raze, "RAZE.PCK")) {            /* 11A6:067C(0) */
            snprintf(line, sizeof line, "Your troops ravage %.20s!", name);  /* DS:7559 */
            blit(&raze, 0, 0, 360, 160, &board->frame, 8, 5, 0);
            w1_release_picture(&raze);
            board_play_sound(W1_SOUND_WAR);                   /* 12AB:0048(0) */
            show_caption(board, line);
            /* The sample plays to its end before the game goes on: 29,526 bytes at 8,286 Hz. */
            if (board->wait_message) board->wait_message(board, 65);
        }
    }
    draw_board(board);
    snprintf(line, sizeof line, "%.20s is in ruins!", name); /* DS:7570 */
    post_board_notice(board, line);
    draw_board(board);
}

/* The battle backdrop's pictures: COMBAT1 plain, COMBAT2 through its mask, built in a 224x160
 * picture and copied to the right-hand window. */
static W1Picture combat1, combat2, scene;

static void scene_fill(void *context, int16_t x, int16_t y, int16_t width, int16_t height, uint16_t ink)
{
    (void)context;
    for (int row = 0; row < height; ++row)
        for (int column = 0; column < width; ++column)
            put_pixel(&scene, (unsigned)(x + column), (unsigned)(y + row), ink);
}

static void scene_copy(void *context, int16_t sx, int16_t sy, int16_t width, int16_t height, int16_t x, int16_t y)
{
    (void)context;
    blit(&combat1, sx, sy, width, height, &scene, x, y, 0);
}

static void scene_masked(void *context, int16_t sx, int16_t sy, int16_t width, int16_t height, int16_t x, int16_t y)
{
    (void)context;
    blit(&combat2, sx, sy, width, height, &scene, x, y, 1);
}

static void scene_show(void *context)
{
    W1GameBoard *board = context;
    put_picture(&scene, &board->frame, 408, 5);
}

static int16_t scene_kind(void *context, int16_t x, int16_t y)
{
    (void)context;
    return player_rules.terrain[tiles[y * W1_MAP_WIDTH + x] & 127];
}

/* 2289:0004 calls 1AE7:04D2 after the battle is fought and before the formations open. */
void show_battle_backdrop(W1GameBoard *board, const W1Battlefield *battle)
{
    static const W1BackdropPainter paint = {scene_fill, scene_copy, scene_masked, scene_show};
    int16_t defender = battle->defending_side;
    if (battle->tile_count < 1 || (unsigned)battle->attacking_side >= 8) return;
    if (!combat1.width && !load_picts_file(&combat1, "COMBAT1.PCK")) return;
    if (!combat2.width && !load_picts_file(&combat2, "COMBAT2.PCK")) return;
    if (!scene.width && !w1_create_picture(&scene, 224, 160)) return;
    w1_draw_battle_backdrop(&paint, board, w1_battle_backdrop_tables,
                            player_rules.terrain[battle->tile_word[0] & 127], scene_kind,
                            battle->tile_x[0], battle->tile_y[0], battle->attacking_side,
                            (int16_t)(defender < 8 ? defender : 0), (int16_t)(defender >= 8), 1);
    if (w1_launch_switches.low_memory) {                     /* 11A6:0452 */
        w1_release_picture(&combat1);
        w1_release_picture(&combat2);
    }
}
