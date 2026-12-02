/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _CODEPAGE_H_
#define _CODEPAGE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * The two code pages the profile has, both single byte: what the historical C
 * runtime expects to find as the ANSI and the OEM code page.
 */
#define CODEPAGE_ANSI 1252
#define CODEPAGE_OEM 437

/**
 * @brief Whether a code page, already normalized from CP_ACP or CP_OEMCP, is
 *        one this profile can convert
 */
bool codepage_is_supported(uint32_t code_page);

/**
 * @brief The byte a UTF-16 code unit becomes in a code page
 *
 * Only exact mappings are made. A character the code page has no byte for is
 * reported as such rather than approximated, so the caller decides what stands
 * in for it (ADR-041).
 *
 * @param code_page CODEPAGE_ANSI or CODEPAGE_OEM
 * @param character The code unit to convert
 * @param[out] byte_out Receives the byte when there is one
 * @return Whether the code page has a byte for the character
 */
bool codepage_from_unicode(uint32_t code_page, uint16_t character, uint8_t *byte_out);

/**
 * @brief The UTF-16 code unit a byte stands for in a code page
 *
 * Every byte of both pages stands for something, so this fails only for a
 * code page that is not one of the two.
 *
 * @param code_page CODEPAGE_ANSI or CODEPAGE_OEM
 */
bool codepage_to_unicode(uint32_t code_page, uint8_t byte, uint16_t *character_out);

/**
 * @brief The capital a 1252 letter has, or the byte itself
 *
 * The case pairs of code page 1252, as CharUpperA and CompareStringA's
 * NORM_IGNORECASE use them: ASCII, the accented letters, and the three pairs
 * and the Y with diaeresis at 0x8A-0x9F (Q19DRAW).
 */
uint8_t codepage_upper_1252(uint8_t byte);

/**
 * @brief The small letter a 1252 capital has, or the byte itself
 *
 * The same pairs as codepage_upper_1252, the other way (CharLowerA).
 */
uint8_t codepage_lower_1252(uint8_t byte);

/**
 * @brief CharToOemA's byte for a 1252 byte: 437's own where it has the
 *        character, Windows 95's nearest otherwise
 */
uint8_t codepage_ansi_to_oem(uint8_t byte);

/**
 * @brief OemToCharA's byte for a 437 byte: 1252's own where it has the
 *        character, else the first 1252 byte CharToOemA makes this one from,
 *        else '?' (PROVISIONAL: Windows 95's table, Q100USR in B7)
 */
uint8_t codepage_oem_to_ansi(uint8_t byte);

#ifdef __cplusplus
}
#endif

#endif /* _CODEPAGE_H_ */
