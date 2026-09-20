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

/*
 * Values written to QEMU's isa-debug-exit port. QEMU forms its own process
 * status as (value << 1) | 1, so it can never report a plain 0; the serial
 * verdict stays authoritative and these only distinguish the two outcomes.
 */
#define TEST_EXIT_SUCCESS 0x10
#define TEST_EXIT_FAILURE 0x11

/**
 * @brief Announce the start of a test suite
 *
 * Emits "TEST_BEGIN: <name>" and resets the recorded verdict.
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
 * Outside a CONFIG_QEMU_TEST build there is no debug-exit device, so this
 * halts the CPU instead of exiting.
 */
__attribute__((noreturn)) void qemu_test_exit(uint32_t value);

#ifdef __cplusplus
}
#endif

#endif /* _QEMU_TEST_H_ */
