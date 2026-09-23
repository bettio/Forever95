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

/**
 * @brief Tell the host the guest is ready for its input, and wait for all of it
 *
 * Prints INPUT_READY:, then waits in an interruptible section for the
 * host's byte on COM1 and until the devices have been quiet a while. What
 * arrived is left in the input ring.
 */
void input_suites_await_host(void);

#ifdef __cplusplus
}
#endif

#endif /* _INPUT_SUITES_H_ */
