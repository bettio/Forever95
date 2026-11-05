/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SORT_H_
#define _SORT_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * The order CompareStringA, lstrcmpA and lstrcmpiA put code page 1252 text in:
 * Windows' word sort, held to the 28 pairs Q25NLS compared on Windows 95.
 * Pure, so the host tests it; the text is read through a callback, since
 * the kernel's comes from a program's memory.
 */

/* CompareStringA's own flag values. */
#define SORT_IGNORE_CASE 0x00000001U
#define SORT_IGNORE_NONSPACE 0x00000002U
#define SORT_IGNORE_SYMBOLS 0x00000004U
#define SORT_STRING_SORT 0x00001000U

/* Copies @p count bytes from @p offset of the text into @p out; false if they cannot be read. */
typedef bool (*SortRead)(void *context, uint32_t offset, uint8_t *out, uint32_t count);

typedef struct SortText
{
    SortRead read;
    void *context;
    uint32_t length;
} SortText;

typedef enum
{
    SortLess,
    SortEqual,
    SortGreater,
    SortUnreadable
} sort_result_t;

/**
 * @brief Which of two texts comes first
 *
 * @return SortUnreadable when a byte of either could not be read
 */
sort_result_t sort_compare(const SortText *first, const SortText *second, uint32_t flags);

/* The longest sort key sort_key makes: five bytes a character and five more. */
#define SORT_KEY_MAX(length) ((length) * 5U + 5U)

/**
 * @brief LCMapStringA's sort key for 1252 text, laid out as Windows lays it
 * out: two bytes of each character's weight, 01, its accents, 01, its case,
 * 01, 01 and a 00, with the trailing plain accents and cases left off
 *
 * @param out At least SORT_KEY_MAX(length) bytes
 * @return the key's length, its final 00 included
 */
uint32_t sort_key(const uint8_t *text, uint32_t length, uint8_t *out);

#ifdef __cplusplus
}
#endif

#endif /* _SORT_H_ */
