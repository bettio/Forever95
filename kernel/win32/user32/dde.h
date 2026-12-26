/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _DDE_H_
#define _DDE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "global_memory.h"
#include "gui_dde.h"
#include "phys.h"

/*
 * What DDEML's files share: dde.c, a conversation's client and what both its
 * ends use, and dde_carry.c, the blocks that go to another process.
 */

/* GMEM_MOVEABLE | GMEM_DDESHARE. */
#define USER32_DDE_BLOCK_FLAGS (GLOBAL_FLAG_MOVEABLE | 0x2000U)

/* The flags word of DDEDATA, DDEPOKE and DDEADVISE, and the bytes it and the format take. */
#define USER32_DDE_FACKREQ 0x8000U
#define USER32_DDE_FRELEASE 0x2000U
#define USER32_DDE_HEADER 4U

GuiDde *user32_dde_state(void);

/** @brief A block of the caller's Global memory freed; 0 is none */
void user32_dde_free_block(uint32_t block);

/** @brief Where the bytes of the blocks between processes are kept, at boot */
void user32_dde_carry_boot(PhysAllocator *allocator);

/** @brief A carry's bytes given back, before the carry itself goes */
void user32_dde_carry_gone(GuiDdeCarry *carry);

#ifdef __cplusplus
}
#endif

#endif /* _DDE_H_ */
