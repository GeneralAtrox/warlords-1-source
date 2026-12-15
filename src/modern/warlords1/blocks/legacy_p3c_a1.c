#include <stdint.h>
#include <string.h>

#include "block_io.h"
#include "picture.h"

/* Block-form wrappers (retail 2.10) over the live picture decoder and board text editor. */

uint16_t w1_refill_packed_picture_window(uint16_t si, uint16_t handle, uint8_t *window, uint16_t window_off,
                                         uint8_t *upper, uint16_t upper_off, uint16_t count);

/* The original's file window: a far buffer whose upper half DOS refills (12df:000a) after every command. */
typedef struct {
    uint8_t *at, *window, *upper;
    uint16_t handle, half;
} PackedWindowP3c1;

static int window_read_p3c1(void *context, uint8_t *bytes, size_t count)
{
    PackedWindowP3c1 *source = context;
    memcpy(bytes, source->at, count);
    source->at += count;
    return 1;
}

static void window_refill_p3c1(void *context)
{
    PackedWindowP3c1 *source = context;
    uint16_t si = (uint16_t)(source->at - source->window);
    si = w1_refill_packed_picture_window(si, source->handle, source->window, 0, source->upper,
                                         (uint16_t)(source->upper - source->window), source->half);
    source->at = source->window + si;
}

/* 12df:0039 decode_picture_planes(plane0 far, handle, window far, upper far, half, size, planes, plane1 far,
   plane2 far, plane3 far, counter). DOS reads two halves into the window, then the live decoder fills the four
   planes, size bytes each, from it: a byte below 80h copies that many plus one literal bytes, else it and the next
   byte are a negative distance back in the plane and the third the run length less one. The window refills
   after every command. The callers pass 4 planes and counter 0. */
void w1b_decode_picture_planes(uint8_t *plane0, uint16_t handle, uint8_t *window, uint8_t *upper, uint16_t half,
                               uint16_t size, uint8_t *plane1, uint8_t *plane2, uint8_t *plane3)
{
    W1DosRegs regs = {0};
    PackedWindowP3c1 source;
    W1PackedSource reader = {window_read_p3c1, window_refill_p3c1, NULL};
    uint8_t *planes[4];

    regs.ax = 0x3f00u;
    regs.bx = handle;
    regs.cx = (uint16_t)(half << 1);
    regs.data = window;
    w1_interrupt(0x21u, &regs);
    source.at = window;
    source.window = window;
    source.upper = upper;
    source.handle = handle;
    source.half = half;
    reader.context = &source;
    planes[0] = plane0;
    planes[1] = plane1;
    planes[2] = plane2;
    planes[3] = plane3;
    (void)w1_decode_packed_planes(&reader, planes, size);
}
