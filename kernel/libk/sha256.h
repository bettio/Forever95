/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SHA256_H_
#define _SHA256_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>

/*
 * SHA-256 (FIPS 180-4). The guest reports the hash of what it drew, and the
 * host hashes a screenshot with its own library: the two agree only when both
 * sides compute the standard function, which is the reason for this one
 * rather than something cheaper (ADR-070).
 */

#define SHA256_DIGEST_SIZE 32

/* Bytes needed by sha256_to_hex, including the terminator. */
#define SHA256_HEX_SIZE (SHA256_DIGEST_SIZE * 2 + 1)

typedef struct
{
    uint32_t state[8];
    uint64_t length;
    uint8_t block[64];
    uint32_t used;
} Sha256;

void sha256_init(Sha256 *hash);

void sha256_update(Sha256 *hash, const void *data, size_t size);

/**
 * @brief Finish the hash
 *
 * The context must be initialized again before it is reused.
 */
void sha256_final(Sha256 *hash, uint8_t digest[SHA256_DIGEST_SIZE]);

/**
 * @brief Format a digest as lowercase hexadecimal, as sha256sum prints it
 */
void sha256_to_hex(const uint8_t digest[SHA256_DIGEST_SIZE], char out[SHA256_HEX_SIZE]);

#ifdef __cplusplus
}
#endif

#endif /* _SHA256_H_ */
