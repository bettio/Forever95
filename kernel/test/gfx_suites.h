/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GFX_SUITES_H_
#define _GFX_SUITES_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>

#include "suites.h"

/**
 * @brief Run the named graphics suite, if it is one
 *
 * Only a GUI build links these (ADR-068).
 *
 * @return false when no graphics suite has that name
 */
bool gfx_suites_run(const char *name, const SuiteContext *context);

#ifdef __cplusplus
}
#endif

#endif /* _GFX_SUITES_H_ */
