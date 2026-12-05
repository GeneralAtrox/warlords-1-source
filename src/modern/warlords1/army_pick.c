#include "army_pick.h"
#include "warlords1.h"

int w1_calculate_speed_class(uint16_t elapsed)
{
    if (elapsed > 30) elapsed = 30;
    return (30 - elapsed) / 5;
}

/* The DOS threshold depends on the time taken by this instruction loop. */
#if defined(__WATCOMC__) && defined(__I86__)
static void count_for_speed_test(void);
#pragma aux count_for_speed_test = \
    "push bp" "mov bp,sp" "sub sp,6" \
    "mov word ptr [bp-6],0" "mov word ptr [bp-4],086a0h" "mov word ptr [bp-2],1" \
    "again: mov ax,[bp-4]" "mov dx,[bp-2]" "sub word ptr [bp-4],1" "sbb word ptr [bp-2],0" \
    "or dx,ax" "jne count" "jmp done" "count: inc word ptr [bp-6]" "jmp again" \
    "done: mov sp,bp" "pop bp" modify [ax dx];
#else
static void count_for_speed_test(void)
{
    volatile uint16_t iterations = 0;
    for (uint32_t remaining = 100000; remaining; --remaining) ++iterations;
}
#endif

int w1_measure_cpu_speed(W1ReadTicks read_ticks)
{
    uint32_t before = read_ticks(), start;
    do {
        start = read_ticks();
    } while ((int32_t)start < (int32_t)(before + 1u)); /* the original waits for before + 1, as a signed long */
    count_for_speed_test();
    return w1_calculate_speed_class((uint16_t)(read_ticks() - start));
}

int16_t w1_pick_player_army(W1PlayerOrders *orders, W1PickTiming *timing, int16_t x, int16_t y,
                            unsigned keyboard_code, int whole_stack)
{
    static const int16_t limits[] = {15, 14, 13, 12, 8, 6};
    if (orders->edition == W1_RETAIL_210) {
        if (whole_stack) {
            /* The explicit group branch skips the clock read. In the original
             * keyboard dispatcher's frame those two words still contain the
             * key code and its input source. Only the low word is compared. */
            timing->previous_ticks = keyboard_code;
        } else {
            unsigned speed = (unsigned)timing->speed_class;
            int16_t elapsed = w1_ms_abs((int16_t)((uint16_t)timing->ticks -
                                                  (uint16_t)timing->previous_ticks));
            if (speed > 5) speed = 5;
            whole_stack = timing->alt_down ||
                (x == timing->previous_x && y == timing->previous_y && elapsed < limits[speed]);
            timing->previous_ticks = timing->ticks;
        }
        timing->previous_x = x;
        timing->previous_y = y;
    }
    return w1_select_player_tile(orders, x, y, whole_stack);
}
