#include <stdint.h>

/* Packed pixels (segment 36f1). A surface is the screen (selector 0x880e) or a picture descriptor. A picture's
   words: +6 the row where a second section starts, +8 its row stride in words, +0xa its pixel segment, +0x1a
   flags (bit 0: a second section follows), +0x1c the second section's descriptor. The screen's rows come from
   the scanline table at DGROUP 0xb392, its base from the active screen descriptor and its pixels from that
   descriptor's segment. A DOS segment is a pointer to offset 0 of the buffer here. The caller passes pointers
   to the descriptor fields the original reaches through DGROUP words, and byte_shift is DGROUP 0xb8a2. */

typedef struct {
    const uint8_t *geometry;       /* picture +6: cutoff row, +8: stride (words) */
    const uint8_t *flags;          /* picture +0x1a */
    uint8_t *primary;              /* picture +0xa pixels */
    const uint8_t *second_stride;  /* second section +8 */
    uint8_t *secondary;            /* second section +0xa pixels */
    const uint8_t *display_base;   /* screen descriptor +0x16 */
    uint8_t *display_pixels;       /* screen descriptor +0x18 pixels */
    const uint8_t *scanlines;      /* DGROUP 0xb392 */
    const uint8_t *byte_shift;     /* DGROUP 0xb8a2 */
} surface_t;

static uint16_t word(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

/* An arithmetic shift of a 16-bit word; the count is the low five bits, as the CPU takes it. */
static uint16_t sar16(uint16_t value, unsigned count)
{
    return (uint16_t)((int32_t)(int16_t)value >> (count & 31u));
}

static uint8_t *pixel_byte(uint16_t selector, uint16_t x, int16_t y, const surface_t *s)
{
    uint16_t offset;

    if (selector == 0x880eu) {
        offset = (uint16_t)(sar16(x, s->byte_shift[0]) + word(s->scanlines + (uint16_t)((uint16_t)y * 2u)) +
                            word(s->display_base));
        return s->display_pixels + offset;
    }

    uint8_t *pixels = s->primary;
    const uint8_t *stride = s->geometry + 2;
    uint16_t row = (uint16_t)y;

    if ((s->flags[0] & 1u) != 0 && y >= (int16_t)word(s->geometry)) {
        row = (uint16_t)(row - word(s->geometry));
        stride = s->second_stride;
        pixels = s->secondary;
    }
    offset = (uint16_t)((uint16_t)(row * word(stride)) * 2u + sar16(x, s->byte_shift[0]));
    return pixels + offset;
}

/* 36f1:0006. For every value 0..254 rebuilds the mask byte (DGROUP 0xa75a): each two-bit field of the value
   that differs from `target` sets that field's bits. Each pass overwrites it, so the pass for 254 is what
   remains. */
void w1_update_two_bit_mismatch_mask(uint16_t target, uint8_t *mask)
{
    for (uint16_t value = 0; value < 0xffu; ++value) {
        uint8_t bits = 0;
        if ((value & 0xc0u) != target) bits |= 0xc0u;
        if ((value & 0x30u) != target) bits |= 0x30u;
        if ((value & 0x0cu) != target) bits |= 0x0cu;
        if ((value & 0x03u) != target) bits |= 0x03u;
        mask[0] = bits;
    }
}

/* 36f1:0064. Writes the low two bits of `color` into the pixel's two-bit field. `index_mask` is DGROUP 0xae22,
   `shifts` the word table at 0x878a (low bytes used) and `masks` the byte table at 0x8930. */
void w1_write_packed_two_bit_pixel(uint16_t unused_word, uint16_t selector, uint16_t x, int16_t y, uint8_t color,
                                   const uint8_t *geometry, const uint8_t *flags, uint8_t *primary,
                                   const uint8_t *second_stride, uint8_t *secondary, const uint8_t *display_base,
                                   uint8_t *display_pixels, const uint8_t *scanlines, const uint8_t *byte_shift,
                                   const uint8_t *index_mask, const uint8_t *shifts, const uint8_t *masks)
{
    const surface_t s = { geometry, flags, primary, second_stride, secondary, display_base, display_pixels,
                          scanlines, byte_shift };
    uint8_t *pixel = pixel_byte(selector, x, y, &s);
    const uint16_t index = (uint16_t)(x & word(index_mask));
    const uint16_t field = (uint16_t)((uint16_t)(color & 3u) << (shifts[(uint16_t)(index * 2u)] & 31u));

    (void)unused_word;
    pixel[0] = (uint8_t)(field | ((uint8_t)~masks[index] & pixel[0]));
}

/* 36f1:010c. The two-bit pixel; `shifts` is the same table at 0x878a. */
uint16_t w1_read_packed_two_bit_pixel(uint16_t selector, uint16_t x, int16_t y, const uint8_t *geometry,
                                      const uint8_t *flags, uint8_t *primary, const uint8_t *second_stride,
                                      uint8_t *secondary, const uint8_t *display_base, uint8_t *display_pixels,
                                      const uint8_t *scanlines, const uint8_t *byte_shift, const uint8_t *shifts)
{
    const surface_t s = { geometry, flags, primary, second_stride, secondary, display_base, display_pixels,
                          scanlines, byte_shift };
    const uint8_t pixel = pixel_byte(selector, x, y, &s)[0];

    return (uint16_t)(sar16((uint16_t)(int16_t)(int8_t)pixel, shifts[(x & 3u) * 2u]) & 3u);
}

/* 36f1:019e. Writes the low bit of `value`; `selector_mask` is DGROUP 0xae22, `bit_shifts` the word table at
   0x8792 and `bit_masks` the byte table at 0x8934. */
void w1_write_packed_pixel_bit(uint16_t selector, uint16_t x, int16_t y, uint8_t value, const uint8_t *geometry,
                               const uint8_t *flags, uint8_t *primary, const uint8_t *second_stride,
                               uint8_t *secondary, const uint8_t *display_base, uint8_t *display_pixels,
                               const uint8_t *scanlines, const uint8_t *byte_shift, const uint8_t *selector_mask,
                               const uint8_t *bit_shifts, const uint8_t *bit_masks)
{
    const surface_t s = { geometry, flags, primary, second_stride, secondary, display_base, display_pixels,
                          scanlines, byte_shift };
    uint8_t *pixel = pixel_byte(selector, x, y, &s);
    const uint16_t index = (uint16_t)(x & word(selector_mask));
    const uint16_t field = (uint16_t)((uint16_t)(value & 1u) << (bit_shifts[(uint16_t)(index * 2u)] & 31u));

    pixel[0] = (uint8_t)(field | ((uint8_t)~bit_masks[index] & pixel[0]));
}

/* 36f1:0246. The single bit at a picture coordinate. */
uint16_t w1_read_packed_picture_bit(uint16_t selector, uint16_t x, int16_t y, const uint8_t *geometry,
                                    const uint8_t *flags, uint8_t *primary, const uint8_t *second_stride,
                                    uint8_t *secondary, const uint8_t *display_base, uint8_t *display_pixels,
                                    const uint8_t *scanlines, const uint8_t *byte_shift, const uint8_t *bit_shifts)
{
    const surface_t s = { geometry, flags, primary, second_stride, secondary, display_base, display_pixels,
                          scanlines, byte_shift };
    const uint8_t pixel = pixel_byte(selector, x, y, &s)[0];

    return (uint16_t)(sar16((uint16_t)(int16_t)(int8_t)pixel, bit_shifts[(x & 7u) * 2u]) & 1u);
}
