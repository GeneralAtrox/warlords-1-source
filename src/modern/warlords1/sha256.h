/* Compact SHA-256, used to recognise the supported Warlords I executables. */
#ifndef WARLORDS1_SHA256_H
#define WARLORDS1_SHA256_H

#include <stddef.h>
#include <stdint.h>

/* Writes the digest of data[0..size) as 64 lowercase hex digits plus a NUL. */
void w1_sha256_hex(const uint8_t *data, uint32_t size, char hex[65]);

#endif
