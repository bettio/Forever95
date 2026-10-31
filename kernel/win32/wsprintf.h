/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _WSPRINTF_H_
#define _WSPRINTF_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * wvsprintfA's formatting, as Windows 95 does it (Q25NLS): d, i, u, x, X, c
 * and s, with l and h, wide strings and characters through S, C, ls and lc,
 * the flags -, # and 0, a width and a precision. Nothing else: an unknown
 * type, + and space among them, is printed as itself and takes no argument.
 * The text stops at 1024 characters. Pure, so the host tests it; everything
 * it reads, the format included, comes through the source, since in the
 * kernel it is a program's memory.
 */

#define WSPRINTF_LIMIT 1024U

typedef struct WsprintfSource
{
    /* The argument at a position of the list, a 32-bit stack slot each. */
    bool (*argument)(void *context, uint32_t index, uint32_t *value_out);
    /* A byte of the program's memory. */
    bool (*byte_at)(void *context, uint32_t address, uint8_t *byte_out);
    void *context;
} WsprintfSource;

/**
 * @brief The text a format and its arguments make
 *
 * A string that stops being readable ends there, as if it ended.
 *
 * @param format The format's address, read through the source
 * @param[out] out WSPRINTF_LIMIT + 1 bytes: the text and its NUL
 * @param[out] length_out The text's length, without the NUL
 * @return false when an argument could not be read
 */
bool wsprintf_format(const WsprintfSource *source, uint32_t format, char *out,
                     uint32_t *length_out);

#ifdef __cplusplus
}
#endif

#endif /* _WSPRINTF_H_ */
