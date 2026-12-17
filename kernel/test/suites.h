/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SUITES_H_
#define _SUITES_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "boot_info.h"
#include "boot_objects.h"
#include "phys.h"

/*
 * Everything a suite is allowed to look at, handed over rather than reached
 * for, so that boot state keeps a single owner (AVMCCS-A005).
 */
typedef struct
{
    const BootInfo *boot_info;
    PhysAllocator *allocator;
    const BootObjectCatalog *catalog;
} SuiteContext;

/**
 * @brief Run the extra assertions the named suite asks for
 *
 * A name no suite claims does nothing at all: every boot already reports the
 * checks common to all of them, and only some boots add more.
 *
 * @param name Suite name taken from the Multiboot command line
 * @param context Boot state the suite may inspect
 */
void suites_run(const char *name, const SuiteContext *context);

/**
 * @brief Start the boot's start list before the suite: a screenshot's display driver (ADR-403)
 *
 * The memory there was before it is every program's baseline from then on:
 * the driver ends with the program, as a DISK test's servers do.
 */
void suites_start_display(const SuiteContext *context);

#ifdef __cplusplus
}
#endif

#endif /* _SUITES_H_ */
