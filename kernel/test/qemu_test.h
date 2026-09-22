/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _QEMU_TEST_H_
#define _QEMU_TEST_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "shutdown.h"

#define TEST_EXIT_SUCCESS SHUTDOWN_EXIT_SUCCESS
#define TEST_EXIT_FAILURE SHUTDOWN_EXIT_FAILURE

/**
 * @brief Announce the start of a test suite
 *
 * Emits "TEST_BEGIN: <name>" and resets the recorded verdict. From here on a
 * panic or an unexpected exception exits QEMU instead of halting.
 *
 * @param name Suite name, for example "boot.serial"
 */
void qemu_test_begin(const char *name);

/**
 * @brief Record and report one named check
 *
 * Emits "CHECK: <name> PASS" or "CHECK: <name> FAIL". A single failing check
 * makes the whole suite fail.
 *
 * @param name Check name, for example "gdt"
 * @param passed Outcome of the check
 * @return The value of passed, so callers can chain on it
 */
bool qemu_test_check(const char *name, bool passed);

/**
 * @brief Emit "FAIL_REASON: <reason>" and mark the suite as failed
 */
void qemu_test_fail(const char *reason);

/**
 * @brief Report the accumulated verdict and terminate the guest
 *
 * Emits the single "TEST_RESULT: PASS" or "TEST_RESULT: FAIL" line that the
 * host harness treats as authoritative, then exits.
 */
__attribute__((noreturn)) void qemu_test_finish(void);

/**
 * @brief Terminate the guest with an explicit debug-exit value
 *
 * Goes through the shutdown layer, which the controller has told to use the
 * debug-exit device.
 */
__attribute__((noreturn)) void qemu_test_exit(uint32_t value);

#ifdef __cplusplus
}
#endif

#endif /* _QEMU_TEST_H_ */
