/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The handles 16-bit code holds. A window, a DC, a menu or an icon is a
 * 32-bit value to USER32, its low word naming the object's slot and its high
 * word the slot's generation; 16-bit code keeps only the low word, as
 * Windows 95's handles are words. Each value that reaches 16-bit code is
 * remembered by its low word, and the low word widens back to it. GDI's
 * objects need no table: GDI32 takes their low word as it is (ADR-091).
 * Pure: the walk that finds a window never seen is the caller's.
 */

#ifndef _W16HOST_W16_HANDLES_H_
#define _W16HOST_W16_HANDLES_H_

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    W16HandleWindow,
    W16HandleDc,
    W16HandleMenu,
    W16HandleIcon,
    W16HandleAccel,
    /* Windows to be moved together: an HDWP. */
    W16HandleMoves,
    /* A file that MMSYSTEM reads: an HMMIO. */
    W16HandleMedia,
    W16HandleKinds
} w16_handle_t;

/* Each kind's table, by its low word; a newer value for a low word takes its place. */
#define W16_HANDLE_SLOTS 512U

typedef struct
{
    uint32_t full[W16HandleKinds][W16_HANDLE_SLOTS];
} W16Handles;

/** @brief The low word of @p full, remembered so that it widens back; 0 stays 0. */
uint16_t w16_handle_cut(W16Handles *handles, w16_handle_t kind, uint32_t full);

/** @brief The value last remembered for @p low, if any. */
bool w16_handle_find(const W16Handles *handles, w16_handle_t kind, uint16_t low,
                     uint32_t *full_out);

#ifdef __cplusplus
}
#endif

#endif
