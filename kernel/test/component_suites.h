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

#include "suites.h"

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
