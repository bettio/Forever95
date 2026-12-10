/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Win16's resource templates rewritten as Win32's (ADR-283), for USER32's
 * indirect calls: their strings are ANSI where Win32's are UTF-16, read in
 * Windows 95's ANSI code page, 1252. Pure.
 */
#ifndef _W16HOST_W16_TEMPLATE_H_
#define _W16HOST_W16_TEMPLATE_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* An ANSI character as UTF-16. */
uint16_t w16_ansi_unicode(uint8_t byte);

/*
 * A 16-bit MENU template as Win32's: its header and its items, a popup's
 * nested to its MF_END, each string widened. The bytes written; 0 for a
 * template that runs past @p length or an @p out of @p size too small.
 */
uint32_t w16_menu_template(const uint8_t *in, uint32_t length, uint8_t *out, uint32_t size);

#ifdef __cplusplus
}
#endif

#endif /* _W16HOST_W16_TEMPLATE_H_ */
