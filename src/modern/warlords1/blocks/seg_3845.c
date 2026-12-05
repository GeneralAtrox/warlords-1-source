#include <stdint.h>

/* Picture set-up (segment 3845). */

static uint16_t word(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static void store(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

/* A 16-bit shift as the CPU does it: the count is its low five bits and bits shifted past 16 are lost. */
static uint16_t shl16(uint16_t value, unsigned count)
{
    return (uint16_t)((uint32_t)value << (count & 31u));
}

/* 3845:0008. Builds the scanline offset table at DGROUP 0xb392 (`offsets`): rows go in groups of `group`; the
   rows of a group are `increment` apart from the group's base, and each group's base is two words of
   `word_stride` further on. */
void w1_build_display_row_offsets(int16_t word_stride, int16_t row_count, int16_t group, int16_t increment,
                                  uint8_t *offsets)
{
    uint16_t base = 0;

    for (int16_t first = 0; first < row_count; first = (int16_t)(first + group)) {
        uint16_t value = base;
        for (int16_t i = 0; i < group; ++i) {
            store(offsets + (int32_t)(uint16_t)(first + i) * 2, value);
            value = (uint16_t)(value + (uint16_t)increment);
        }
        base = (uint16_t)(base + (uint16_t)word_stride * 2u);
    }
}

/* 3845:0222. Derives the pixel packing from the shift and the active screen descriptor (+0xe bits per unit).
   Every output is a DGROUP word: `group` 0xb05e, `group_bits` 0xb28a, `groups_per_word` 0xae32, `group_mask`
   0xcfc0, `units_per_word` 0xb7e8, `units_per_halfword` 0xb714, `unit_mask` 0xaf02, `halfword_mask` 0xae22,
   `word_shift` 0xa91e, `byte_shift` 0xb8a2, `color_count` 0xa92a, `color_mask` 0xcc66 and `packing_shift`
   0xd1c4. */
void w1_initialize_display_pixel_packing(uint16_t shift, const uint8_t *descriptor, uint8_t *packing_shift,
                                         uint8_t *group, uint8_t *group_bits, uint8_t *groups_per_word,
                                         uint8_t *group_mask, uint8_t *units_per_word, uint8_t *units_per_halfword,
                                         uint8_t *unit_mask, uint8_t *halfword_mask, uint8_t *word_shift,
                                         uint8_t *byte_shift, uint8_t *color_count, uint8_t *color_mask)
{
    store(packing_shift, shift);
    store(group, shl16(1, packing_shift[0]));
    store(group_bits, (uint16_t)(word(descriptor + 0xe) * word(group)));
    store(groups_per_word, (uint16_t)(16 / (int16_t)word(group_bits)));
    store(group_mask, (uint16_t)(shl16(1, group[0]) - 1u));

    const uint16_t units = (uint16_t)(16u >> (packing_shift[0] & 31u));
    store(units_per_word, units);
    store(units_per_halfword, (uint16_t)(units >> 1));
    store(unit_mask, (uint16_t)(units - 1u));
    store(halfword_mask, (uint16_t)((units >> 1) - 1u));
    store(word_shift, (uint16_t)(4u - word(packing_shift)));
    store(byte_shift, (uint16_t)(3u - word(packing_shift)));

    const uint16_t colors = shl16(1, group_bits[0]);
    store(color_count, colors);
    store(color_mask, (uint16_t)(colors - 1u));
}

/* 3845:0370. Masks a color to the color mask (DGROUP 0xcc66) and repeats it through a word: `repeat` is the
   count at 0xae32 and `shift` the byte at 0xb28a. */
uint16_t w1_replicate_color_in_packed_word(uint16_t color, const uint8_t *repeat, const uint8_t *shift,
                                           const uint8_t *mask)
{
    const uint16_t count = word(repeat);
    uint16_t pattern;

    color = (uint16_t)(color & word(mask));
    pattern = color;
    for (uint16_t left = (uint16_t)(count - 1u); count > 1u && left != 0; --left) {
        pattern = (uint16_t)(shl16(pattern, shift[0]) | color);
    }
    return pattern;
}

/* 3845:035e. Hands the color to 3845:0370; both span routines enter here. The original returns the pattern's low
   byte (AH cleared). */
uint16_t w1_pack_span_color(uint16_t color, const uint8_t *repeat, const uint8_t *shift, const uint8_t *mask)
{
    return (uint16_t)(w1_replicate_color_in_packed_word(color, repeat, shift, mask) & 0xffu);
}

/* 3845:03bc. Marks a picture as split and links its lower section's descriptor. */
void w1_link_lower_picture_section(uint8_t *picture, uint16_t lower_section)
{
    picture[0x1a] |= 1u;
    store(picture + 0x1c, lower_section);
}

/* 3845:09f2. When the graphics set-up allows video memory (DGROUP word 0x8712), a picture may use it (+0x1a bit 2). */
void w1_allow_picture_video_memory(uint8_t *picture, const uint8_t *video_enabled)
{
    if (word(video_enabled) != 0) {
        picture[0x1a] |= 4u;
    }
}
