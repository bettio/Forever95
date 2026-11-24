/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SHELL_PAGE_H_
#define _SHELL_PAGE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "phys.h"
#include "shared_views.h"
#include "vm.h"

/*
 * One page every process reads and writes at the same address, above
 * 0x80000000, for what a shell and the programs hand each other by address:
 * SHAppBarMessage's rectangle, which the tray writes and SHELL32 copies back
 * (Q85SHL2: `hi=1`), and HSHELL_GETMINRECT's block, which the tray fills
 * (ADR-217). It is the file-mapping window's last granule, which mappings
 * never take, so its table is in every process from boot (ADR-159). Each
 * thread slot has a block of its own, so two threads' calls never share one.
 * Nothing protects it from a program, as nothing did on Windows 95.
 */
#define SHELL_PAGE_ADDRESS (VM_SHARED_VIEWS_BASE + VM_SHARED_VIEWS_SIZE - SHARED_VIEWS_GRANULE)
#define SHELL_PAGE_BLOCK 64U
/* Within a block: SHAppBarMessage's RECT, and HSHELL_GETMINRECT's {WORD hwnd, WORD 0, RECT16}. */
#define SHELL_PAGE_APPBAR_RECT 0U
#define SHELL_PAGE_MINRECT 16U

/** @brief Map the page, zeroed, writable by programs; false when no frame was left */
bool shell_page_boot(PhysAllocator *allocator);

/** @brief The program-visible address of the running thread's block */
uint32_t shell_page_block(void);

/** @brief The kernel's view of the bytes at a program-visible address in the page */
uint8_t *shell_page_bytes(uint32_t address);

#ifdef __cplusplus
}
#endif

#endif
