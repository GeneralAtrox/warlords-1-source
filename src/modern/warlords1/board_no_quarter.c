/* 1B90:0730: the screen shown when a surrender scroll is refused. */
#include "board_internal.h"

static void put_pixel(W1Picture *picture, unsigned x, unsigned y, unsigned color)
{
    size_t index = (size_t)y * picture->stride + x / 8;
    uint8_t bit = (uint8_t)(0x80u >> (x & 7));
    for (unsigned plane = 0; plane < 4; ++plane) {
        if (color & (1u << plane)) picture->planes[plane][index] |= bit;
        else picture->planes[plane][index] &= (uint8_t)~bit;
    }
}

/* 34EF:0070: copy a source rectangle of the picture to (dx, dy). */
static void blit(const W1Picture *source, int sx, int width, int height, W1Picture *frame, int dx, int dy)
{
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            put_pixel(frame, (unsigned)(dx + x), (unsigned)(dy + y),
                      w1_read_picture_pixel(source, (unsigned)(sx + x), (unsigned)y));
}

/* DS:0x70A names "head.pck": the same PICTS folder as WLC. */
static int load_head(W1Picture *head)
{
    static const char tail[] = "WLC.PCK";
    size_t length = city_picture_path ? strlen(city_picture_path) : 0;
    if (length < sizeof tail - 1) return 0;
    char *path = malloc(length + 2);
    if (!path) return 0;
    strcpy(path, city_picture_path);
    strcpy(path + length - (sizeof tail - 1), "HEAD.PCK");
    int loaded = w1_load_packed_picture(head, "", path);
    free(path);
    return loaded;
}

static void show_caption(W1GameBoard *board, const char *text)
{
    if (fantasy_font.height && have_report_text > 0)
        w1_draw_war_notice(&board->frame, &fantasy_font, &report_text, text, 1);
    board->present(board, board->display);
}

void show_no_quarter(W1GameBoard *board)
{
    if (!turns.ending.no_quarter) return;
    turns.ending.no_quarter = 0;
    if (!board->present || active_edition != W1_RETAIL_210) return;
    W1Picture head;
    memset(&head, 0, sizeof head);
    show_caption(board, "Please wait ...");               /* 2D3C:083A(0x3725) */
    if (load_head(&head)) {                               /* 11A6:067C(3) */
        w1_fill_rectangle(&board->frame, 8, 5, 360, 160, 0);
        w1_fill_rectangle(&board->frame, 408, 5, 224, 160, 0);
        w1_apply_game_palette(&palettes, 2, 1, remember_color, board);   /* 1260:03D0(2) */
        blit(&head, 0, 350, 156, &board->frame, 13, 7);
        blit(&head, 352, 219, 156, &board->frame, 409, 7);
        w1_release_picture(&head);                        /* 3845:094E */
    }
    show_caption(board, "No Quarter !!!");                /* 1312:2016(0x3735) */
    /* The original waits for nothing here (1312:2016 only posts the caption and drains input).
     * Hostility is rerolled by w1_start_no_quarter_war; then palette 0 and the board return. */
    w1_apply_game_palette(&palettes, 0, 1, remember_color, board);
    draw_board(board);
}
