/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _COMPONENT_BOOT_H_
#define _COMPONENT_BOOT_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "boot_objects.h"
#include "phys.h"
#include "process.h"
#include "start_list.h"

/*
 * The boot image's start list, started (ADR-177): each component once the one
 * before it waits for its first event, which is when it is ready. One that
 * cannot start, or ends before it is ready, stops the list there; the rest
 * are never started, and whatever starts after the list runs regardless.
 */

typedef enum
{
    /* The boot holds no start list: nothing to start. */
    ComponentBootNoList,
    /* Every component it names is ready. */
    ComponentBootStarted,
    /* One could not start or ended first; those after it were not started. */
    ComponentBootStopped,
    /* START.LST is not a start list. */
    ComponentBootBadList
} component_boot_result_t;

typedef struct
{
    /* The ready components' processes, in the order they became ready. */
    Win32Process *ready[START_LIST_COMPONENTS_MAX];
    uint32_t ready_len;
} ComponentBootReport;

/**
 * @brief Start the boot's start list, if it has one, each component in turn
 *
 * Runs the scheduler once for every component, until nothing can run, so a
 * component's init() runs to its end before the next one starts. Says
 * "COMPONENT: <name> ready" for each one ready, and
 * "COMPONENT: <name> failed <reason>" for the one that stops the list.
 *
 * @param[out] report Receives which components are ready, or NULL
 */
component_boot_result_t component_boot_start(const BootObjectCatalog *catalog,
                                             PhysAllocator *allocator, ComponentBootReport *report);

#ifdef __cplusplus
}
#endif

#endif /* _COMPONENT_BOOT_H_ */
