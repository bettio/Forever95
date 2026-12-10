/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What W16HOST's USER and GDI files share on their Win32 side (ADR-283):
 * the handles an entry's arguments name, widened, and RECT16s. Only files
 * built into W16HOST.EXE include it; the host's tests never do.
 */
#ifndef _W16HOST_W16_WIN32_H_
#define _W16HOST_W16_WIN32_H_

#include "w16_handlers.h"
#include "win32.h"

/* The window the 16-bit handle at @p at among the entry's arguments names. */
HWND w16_hwnd_arg(W16Host *host, GuestRegs *regs, uint32_t at);

/* The DC the 16-bit handle at @p at among the entry's arguments names. */
HDC w16_hdc_arg(W16Host *host, GuestRegs *regs, uint32_t at);

/* The RECT16 at @p far, widened; false for a bad pointer. */
bool w16_read_rect(W16Host *host, uint32_t far, RECT *rect);

/* @p rect as a RECT16 at @p far. */
void w16_write_rect(W16Host *host, uint32_t far, const RECT *rect);

/* The menu the MENU resource @p name_far of the module @p instance names, made; NULL for none. */
HMENU w16_load_menu(W16Host *host, uint16_t instance, uint32_t name_far);

#endif /* _W16HOST_W16_WIN32_H_ */
