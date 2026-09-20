/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _LIBK_H_
#define _LIBK_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>

/** Bytes needed by libk_u32_to_hex8, including the terminator. */
#define LIBK_HEX8_SIZE 9

/** Bytes needed by libk_u32_to_dec, including the terminator. */
#define LIBK_DEC32_SIZE 11

void *memcpy(void *dest, const void *src, size_t n);
void *memmove(void *dest, const void *src, size_t n);
void *memset(void *s, int c, size_t n);
int memcmp(const void *a, const void *b, size_t n);

size_t strlen(const char *str);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, size_t n);

/**
 * @brief Format a value as exactly 8 uppercase hexadecimal digits
 *
 * The fixed width is part of the serial test protocol: diagnostics such as
 * "EIP: 00401234" are matched by the host harness and must not vary in width.
 *
 * @param value Value to format
 * @param[out] out Receives 8 digits plus a NUL terminator
 */
void libk_u32_to_hex8(uint32_t value, char out[LIBK_HEX8_SIZE]);

/**
 * @brief Format a value as unpadded decimal
 *
 * @param value Value to format
 * @param[out] out Receives up to 10 digits plus a NUL terminator
 */
void libk_u32_to_dec(uint32_t value, char out[LIBK_DEC32_SIZE]);

/**
 * @brief Compare two NUL-terminated strings ignoring ASCII case
 *
 * Only characters A-Z and a-z are folded, which is what the PE and Multiboot
 * name comparisons require; no locale is involved.
 *
 * @return 0 when the strings match
 */
int libk_strcasecmp(const char *a, const char *b);

#ifdef __cplusplus
}
#endif

#endif /* _LIBK_H_ */
