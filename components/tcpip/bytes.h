/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _BYTES_H_
#define _BYTES_H_

/* A frame's numbers, whose highest byte comes first and which lie at any address. */

#include <stdint.h>

static inline uint32_t bytes_get_16(const uint8_t *at)
{
    return (uint32_t) at[0] << 8 | at[1];
}

static inline uint32_t bytes_get_32(const uint8_t *at)
{
    return bytes_get_16(at) << 16 | bytes_get_16(at + 2);
}

static inline void bytes_put_16(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t) (value >> 8);
    at[1] = (uint8_t) value;
}

static inline void bytes_put_32(uint8_t *at, uint32_t value)
{
    bytes_put_16(at, value >> 16);
    bytes_put_16(at + 2, value);
}

#endif /* _BYTES_H_ */
