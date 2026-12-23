/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _COMPONENT_SUITES_H_
#define _COMPONENT_SUITES_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>

#include "component_boot.h"
#include "suites.h"

/**
 * @brief Start the boot's components, and run them until nothing more may come
 *
 * component_boot_start() comes back once each is ready. What a suite's
 * clients do from the events they wait for comes after that, and is over
 * when this returns.
 */
component_boot_result_t suite_start_components(const SuiteContext *context,
                                               ComponentBootReport *report);

/**
 * @brief Run the named native components' suite, if it is one (ADR-176)
 *
 * @return false when no components' suite has that name
 */
bool component_suites_run(const char *name, const SuiteContext *context);

#ifdef __cplusplus
}
#endif

#endif /* _COMPONENT_SUITES_H_ */
