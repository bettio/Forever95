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

#ifdef __cplusplus
}
#endif

#endif /* _CODEPAGE_H_ */
