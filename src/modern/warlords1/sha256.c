#include "sha256.h"

#include <string.h>

static const uint32_t K[64] = {
    0x428a2f98UL, 0x71374491UL, 0xb5c0fbcfUL, 0xe9b5dba5UL, 0x3956c25bUL, 0x59f111f1UL,
    0x923f82a4UL, 0xab1c5ed5UL, 0xd807aa98UL, 0x12835b01UL, 0x243185beUL, 0x550c7dc3UL,
    0x72be5d74UL, 0x80deb1feUL, 0x9bdc06a7UL, 0xc19bf174UL, 0xe49b69c1UL, 0xefbe4786UL,
    0x0fc19dc6UL, 0x240ca1ccUL, 0x2de92c6fUL, 0x4a7484aaUL, 0x5cb0a9dcUL, 0x76f988daUL,
    0x983e5152UL, 0xa831c66dUL, 0xb00327c8UL, 0xbf597fc7UL, 0xc6e00bf3UL, 0xd5a79147UL,
    0x06ca6351UL, 0x14292967UL, 0x27b70a85UL, 0x2e1b2138UL, 0x4d2c6dfcUL, 0x53380d13UL,
    0x650a7354UL, 0x766a0abbUL, 0x81c2c92eUL, 0x92722c85UL, 0xa2bfe8a1UL, 0xa81a664bUL,
    0xc24b8b70UL, 0xc76c51a3UL, 0xd192e819UL, 0xd6990624UL, 0xf40e3585UL, 0x106aa070UL,
    0x19a4c116UL, 0x1e376c08UL, 0x2748774cUL, 0x34b0bcb5UL, 0x391c0cb3UL, 0x4ed8aa4aUL,
    0x5b9cca4fUL, 0x682e6ff3UL, 0x748f82eeUL, 0x78a5636fUL, 0x84c87814UL, 0x8cc70208UL,
    0x90befffaUL, 0xa4506cebUL, 0xbef9a3f7UL, 0xc67178f2UL
};

#define ROR(x, n) ((((x) >> (n)) | ((x) << (32 - (n)))) & 0xffffffffUL)

static void compress(uint32_t state[8], const uint8_t *block)
{
    uint32_t w[64];
    uint32_t v[8];
    int i;

    for (i = 0; i < 16; i++) {
        w[i] = ((uint32_t)block[4 * i] << 24) | ((uint32_t)block[4 * i + 1] << 16) |
               ((uint32_t)block[4 * i + 2] << 8) | (uint32_t)block[4 * i + 3];
    }
    for (i = 16; i < 64; i++) {
        uint32_t s0 = ROR(w[i - 15], 7) ^ ROR(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = ROR(w[i - 2], 17) ^ ROR(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = (w[i - 16] + s0 + w[i - 7] + s1) & 0xffffffffUL;
    }
    for (i = 0; i < 8; i++) {
        v[i] = state[i];
    }
    for (i = 0; i < 64; i++) {
        uint32_t s1 = ROR(v[4], 6) ^ ROR(v[4], 11) ^ ROR(v[4], 25);
        uint32_t ch = (v[4] & v[5]) ^ (~v[4] & v[6]);
        uint32_t t1 = (v[7] + s1 + ch + K[i] + w[i]) & 0xffffffffUL;
        uint32_t s0 = ROR(v[0], 2) ^ ROR(v[0], 13) ^ ROR(v[0], 22);
        uint32_t maj = (v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]);
        uint32_t t2 = (s0 + maj) & 0xffffffffUL;
        v[7] = v[6];
        v[6] = v[5];
        v[5] = v[4];
        v[4] = (v[3] + t1) & 0xffffffffUL;
        v[3] = v[2];
        v[2] = v[1];
        v[1] = v[0];
        v[0] = (t1 + t2) & 0xffffffffUL;
    }
    for (i = 0; i < 8; i++) {
        state[i] = (state[i] + v[i]) & 0xffffffffUL;
    }
}

void w1_sha256_hex(const uint8_t *data, uint32_t size, char hex[65])
{
    static const char digits[] = "0123456789abcdef";
    uint32_t state[8] = {
        0x6a09e667UL, 0xbb67ae85UL, 0x3c6ef372UL, 0xa54ff53aUL,
        0x510e527fUL, 0x9b05688cUL, 0x1f83d9abUL, 0x5be0cd19UL
    };
    uint8_t tail[128];
    uint32_t whole = size / 64;
    uint32_t rest = size % 64;
    uint32_t tail_size = rest < 56 ? 64 : 128;
    uint32_t i;

    for (i = 0; i < whole; i++) {
        compress(state, data + (size_t)i * 64);
    }
    memset(tail, 0, sizeof(tail));
    if (rest) {
        memcpy(tail, data + (size_t)whole * 64, rest);
    }
    tail[rest] = 0x80;
    /* Message length in bits, big endian; the high word is size >> 29. */
    tail[tail_size - 5] = (uint8_t)(size >> 29);
    tail[tail_size - 4] = (uint8_t)(size >> 21);
    tail[tail_size - 3] = (uint8_t)(size >> 13);
    tail[tail_size - 2] = (uint8_t)(size >> 5);
    tail[tail_size - 1] = (uint8_t)(size << 3);
    compress(state, tail);
    if (tail_size == 128) {
        compress(state, tail + 64);
    }
    for (i = 0; i < 8; i++) {
        int b;
        for (b = 0; b < 4; b++) {
            uint8_t byte = (uint8_t)(state[i] >> (24 - 8 * b));
            hex[8 * i + 2 * b] = digits[byte >> 4];
            hex[8 * i + 2 * b + 1] = digits[byte & 15];
        }
    }
    hex[64] = '\0';
}
