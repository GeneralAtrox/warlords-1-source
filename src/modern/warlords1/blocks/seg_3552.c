#include <stdint.h>
#include "block_edition.h"

#include "block_words.h"

/* Board windows (segment 3552). DGROUP 0xa4fc holds the current board window (0 for none); 0xacce is the
   fallback drawing context a null window selects. */
uint16_t w1_set_current_drawing_context(uint16_t context, uint8_t *current);

/* 3552:01da. Makes the window and its drawing context current; returns the previous window. */
uint16_t w1_set_current_board_window(int16_t window, uint8_t *board_window, uint8_t *current_context)
{
    const uint16_t previous = (uint16_t)(board_window[0] | (board_window[1] << 8));

    (void)w1_set_current_drawing_context(window == 0 ? W1C_ADDR(0xacceu, 0x9f6cu) : (uint16_t)window, current_context);
    board_window[0] = (uint8_t)window;
    board_window[1] = (uint8_t)((uint16_t)window >> 8);
    return previous;
}

/* 3552:0208 */
uint16_t w1_get_current_board_window(const uint8_t *board_window)
{
    return (uint16_t)(board_window[0] | (board_window[1] << 8));
}

/* 3552:0246. The window stack: DGROUP 0x8698 holds a near pointer into it. A pop steps back one word and
   makes that window current. `stack` is the block from 0x8698 up past the slots. */
void w1_pop_board_window(uint8_t *stack, uint8_t *board_window, uint8_t *current_context)
{
    const uint16_t anchor = W1C_ADDR(0x8698u, 0x7b66u);
    const uint16_t position = (uint16_t)(w1b_word(stack, anchor, anchor) - 2u);

    w1b_put(stack, anchor, anchor, position);
    (void)w1_set_current_board_window((int16_t)w1b_word(stack, anchor, position), board_window, current_context);
}

/* 3552:02b6 */
uint16_t w1_get_board_window_word_at_8c(const uint8_t *window)
{
    return (uint16_t)(window[0x8c] | (window[0x8d] << 8));
}

/* 3552:02c6 */
void w1_set_board_window_words_at_8c_and_8e(uint8_t *window, uint16_t word_8c, uint16_t word_8e)
{
    window[0x8c] = (uint8_t)word_8c;
    window[0x8d] = (uint8_t)(word_8c >> 8);
    window[0x8e] = (uint8_t)word_8e;
    window[0x8f] = (uint8_t)(word_8e >> 8);
}

/* 3552:0358. Does nothing. */
void w1_initialize_board_windows(void)
{
}
