#include <stdint.h>

#include "block_hooks.h"
#include "block_io.h"

/* Rebuilds whose original allocates or frees DOS memory (INT 21h AH 48h-4Ah) or near heap memory through the
   run-time's malloc, checked against the spec's `dosmem` model (tools/check_memory.py). */

W1C_CALLEE_HOOK(uint16_t, w1c_ms_nmalloc, (uint16_t size))
W1C_CALLEE_HOOK(void, w1c_remove_list_node_near, (uint16_t list, uint16_t node))

static uint16_t near_word(uint16_t offset)
{
    const uint8_t *bytes = (const uint8_t *)w1_near_pointer(offset);
    return (uint16_t)(bytes[0] | ((uint16_t)bytes[1] << 8));
}

static void put_near_word(uint16_t offset, uint16_t value)
{
    uint8_t *bytes = (uint8_t *)w1_near_pointer(offset);
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8);
}

/* dos_allocate_memory_segment (3947:0036): INT 21h AH=48h for `paragraphs`; the segment, or 0 when DOS
   refuses (carry). */
uint16_t w1_dos_allocate_memory_segment(uint16_t paragraphs)
{
    W1DosRegs regs = {0};

    regs.ax = 0x4800u;
    regs.bx = paragraphs;
    w1_interrupt(0x21, &regs);
    return (regs.flags & W1_FLAG_CARRY) ? 0u : regs.ax;
}

/* dos_free_memory_segment (3947:0048): INT 21h AH=49h on `segment`; 1, or 0 when DOS refuses. */
int16_t w1_dos_free_memory_segment(uint16_t segment)
{
    W1DosRegs regs = {0};

    regs.ax = 0x4900u;
    regs.es = segment;
    w1_interrupt(0x21, &regs);
    return (regs.flags & W1_FLAG_CARRY) ? 0 : 1;
}

/* allocate_picture_plane_words (3845:0934): DOS memory for `words` 16-bit words. The byte count is the 16-bit
   SHL, so 4000h words and more wrap, and the paragraph count is its arithmetic shift (SAR) after adding 15. */
uint16_t w1_allocate_picture_plane_words(int16_t words)
{
    int16_t bytes = (int16_t)(uint16_t)((uint16_t)words * 2u + 0xfu);

    return w1_dos_allocate_memory_segment((uint16_t)(bytes >> 4));
}

/* allocate_picture_plane_from_dimensions (3845:09c0): a plane of width * height words (the 16-bit IMUL's low
   word). */
uint16_t w1_allocate_picture_plane_from_dimensions(int16_t width, int16_t height)
{
    return w1_allocate_picture_plane_words((int16_t)(uint16_t)((uint16_t)width * (uint16_t)height));
}

/* free_dos_segment_if_nonzero (3845:09d4): frees a nonzero segment (whatever DOS answers) and returns 1;
   0 for segment 0. */
int16_t w1_free_dos_segment_if_nonzero(uint16_t segment)
{
    if (segment == 0) {
        return 0;
    }
    w1_dos_free_memory_segment(segment);
    return 1;
}

/* allocate_list_tail (349e:004c): appends a node to a near-pointer list and gives it a `size`-byte payload,
   both from the run-time's malloc. The list header's words are count, head, tail; a node's are payload, next,
   previous. The first node becomes the head; a later one is linked after the tail (its next is stored before
   the null check, as the original does). A payload malloc failure unlinks and frees the node through the
   original remove_list_node (349e:00f8). Returns the node, or 0. */
uint16_t w1_allocate_list_tail(uint16_t list, uint16_t size)
{
    uint16_t node;
    uint16_t payload;

    if (near_word((uint16_t)(list + 2u)) == 0) {
        node = W1C_CALL(w1c_ms_nmalloc)(6);
        put_near_word((uint16_t)(list + 2u), node);
        if (node == 0) {
            return 0;
        }
        put_near_word((uint16_t)(node + 4u), 0);
    } else {
        uint16_t tail = near_word((uint16_t)(list + 4u));

        node = W1C_CALL(w1c_ms_nmalloc)(6);
        put_near_word((uint16_t)(tail + 2u), node);
        if (node == 0) {
            return 0;
        }
        put_near_word((uint16_t)(node + 4u), near_word((uint16_t)(list + 4u)));
    }
    put_near_word((uint16_t)(list + 4u), node);
    put_near_word((uint16_t)(node + 2u), 0);
    put_near_word(list, (uint16_t)(near_word(list) + 1u));
    payload = W1C_CALL(w1c_ms_nmalloc)(size);
    put_near_word(node, payload);
    if (payload == 0) {
        W1C_CALL(w1c_remove_list_node_near)(list, node);
        return 0;
    }
    return node;
}
