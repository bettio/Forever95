/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _KERNEL32_TOOLHELP_H_
#define _KERNEL32_TOOLHELP_H_

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Toolhelp's snapshots (ADR-232): machine-wide slots, each one handle's,
 * given back when that handle goes.
 */

/* The snapshot a closed or torn-down handle named: its slot and its memory are free again. */
void toolhelp_release(void *context);

#ifdef __cplusplus
}
#endif

#endif
