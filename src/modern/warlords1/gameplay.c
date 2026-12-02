#include "gameplay.h"
#include "warlords1.h"

static int16_t word_as_signed(uint16_t word)
{
    return (int16_t)(word <= INT16_MAX ? (int32_t)word : (int32_t)word - 65536);
}

/* Binary exponent of the gap from a positive integer to the preceding
 * floating-point number, before subtracting the precision constant. */
static int preceding_gap_exponent(uint32_t integer)
{
    int exponent = 0;
    uint32_t bits = integer;
    while (bits > 1) {
        bits >>= 1;
        ++exponent;
    }
    return exponent - ((integer & (integer - 1)) == 0);
}

static int32_t scale_dos_roll(uint16_t sample, int16_t sides)
{
    /* The CRT divides by 32767, multiplies by sides, adds 1, then truncates.
     * Nonintegral rational results are at least 1/32767 from the boundary. */
    int32_t product = (int32_t)sample * sides;
    int32_t result = (product + 32767) / 32767;
    if (sample == 0 || sample == 32767 || product % 32767 != 0 || result == 0)
        return result;

    /* At an exact integer, the x87's 64-bit significand can leave the
     * intermediate product just short of the integer. MSVC's double uses
     * 53 bits. Reproduce the x87 rounding using the division remainder.
     * Since 2^15 == 1 (mod 32767), only 15 bits of scaling are needed. */
    int exponent = 0;
    uint32_t normalized = sample;
    while (normalized < 32767) {
        normalized <<= 1;
        --exponent;
    }
    uint32_t remainder = ((uint32_t)sample << ((63 - exponent) % 15)) % 32767;
    if (2 * remainder >= 32767)
        return result;
    uint32_t magnitude = sides < 0 ? (uint32_t)-(int32_t)sides : (uint32_t)sides;
    uint32_t whole = (uint32_t)sample * magnitude / 32767;
    int product_gap = preceding_gap_exponent(whole);
    uint32_t threshold = UINT32_C(32767) << (product_gap - exponent);
    if (2 * remainder * magnitude <= threshold)
        return result;
    int final_gap = preceding_gap_exponent((uint32_t)(result < 0 ? -result : result));
    if (product_gap + 1 <= final_gap)
        return result;
    return result < 0 ? result + 1 : result - 1;
}

int16_t w1_dice(uint32_t *rng, int16_t number, int16_t sides, int16_t bonus)
{
    uint16_t total = (uint16_t)bonus;
    if (sides != 0) {
        while (number > 0) {
            int32_t roll = scale_dos_roll(w1_ms_rand(rng), sides);
            total = (uint16_t)(total + (uint16_t)roll);
            --number;
        }
    }
    return word_as_signed(total);
}

int16_t w1_nearest_ai_target_city(W1Edition edition, const W1City cities[80],
                                  uint8_t current_player, int16_t x, int16_t y)
{
    int16_t nearest = -1, best = 10000;
    for (int i = 79; i >= 0; --i) {
        if (cities[i].owner == 15 || (edition == W1_DEMO_102 && cities[i].owner == current_player))
            continue;
        int island = i == 2 || i == 6 || i == 10;
        if ((island && (x >= 20 || y >= 26)) || (!island && x < 19 && y < 25))
            continue;
        int16_t distance = w1_lords_distance(x, y, cities[i].x, cities[i].y);
        if (distance < best) {
            best = distance;
            nearest = (int16_t)i;
            /* The descending scan retains the first tie. Distance cannot
             * improve on zero, including when a DOS square wraps to zero. */
            if (best == 0)
                break;
        }
    }
    return nearest;
}

int16_t w1_initialize_ai_hostility(W1Edition edition, W1Diplomacy *relations, uint32_t *rng)
{
    for (int side = 0; side < 8; ++side) {
        if (!relations->human[side]) {
            int die = edition == W1_DEMO_102 ? 4 : 3;
            for (int rival = 0; rival < 8; ++rival) {
                relations->hostility[side][rival] = side == rival ? -1000 : w1_dice(rng, 1, (int16_t)die, -1);
            }
            if (edition == W1_DEMO_102) {
                /* The demo consumes this roll, even though it subsequently
                 * chooses its enemy from the same two tables as retail. */
                while (w1_dice(rng, 1, 8, -1) == side) {}
            }
            int table = w1_dice(rng, 1, 2, 0) == 1 ? 0 : 1;
            int rival = relations->preferred_enemy[table][side];
            int boost = edition == W1_DEMO_102 ? 2 : w1_dice(rng, 1, 3, 1);
            relations->hostility[side][rival] += (int16_t)boost;
        }
        relations->war_target[side] = -1;
    }
    return 1;
}

int16_t w1_resolve_battle(W1Edition edition, uint32_t *rng, int intense,
                          W1Combatant *attackers, int16_t attacker_count,
                          W1Combatant *defenders, int16_t defender_count, W1BattleReport *report)
{
    report->casualty_count = 0;
    report->empty_battle = attacker_count == 0 || defender_count == 0;
    if (report->empty_battle)
        return 1;
    int a = 0, d = 0;
    int16_t sides = (edition == W1_RETAIL_210 && intense) ? 12 : 10;
    while (a < attacker_count && d < defender_count) {
        int defender_hits = w1_dice(rng, 1, sides, 0) <= defenders[d].strength;
        int attacker_hits = w1_dice(rng, 1, sides, 0) <= attackers[a].strength;
        if (defender_hits == attacker_hits)
            continue;
        W1Combatant *loser = defender_hits ? &attackers[a] : &defenders[d];
        --loser->battle_hp;
        --loser->army_hp;
        if (loser->battle_hp < 0) {
            loser->alive = 0;
            int casualty = report->casualty_count++;
            report->casualty_order[casualty] = (uint8_t)defender_hits;
            /* On DOS the attack strengths begin 25 words into the casualty
             * log. A long city battle can reach those slots. */
            if (casualty >= 25 && casualty - 25 < attacker_count)
                attackers[casualty - 25].strength = (int16_t)defender_hits;
            if (defender_hits) ++a;
            else ++d;
        }
    }
    return (int16_t)(d == defender_count);
}
