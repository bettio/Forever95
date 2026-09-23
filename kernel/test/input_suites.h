/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _INPUT_SUITES_H_
#define _INPUT_SUITES_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>

#include "suites.h"

/**
 * @brief Run an input suite, if the name is one
 *
 * @return false if no input suite has that name
 */
bool input_suites_run(const char *name, const SuiteContext *context);

#ifdef __cplusplus
}
#endif

#endif /* _INPUT_SUITES_H_ */
