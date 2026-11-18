/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SHUTDOWN_H_
#define _SHUTDOWN_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * Values written to QEMU's isa-debug-exit port. QEMU forms its own process
 * status as (value << 1) | 1, so it can never report a plain 0; the serial
 * log stays authoritative and these only distinguish the two outcomes.
 */
#define SHUTDOWN_EXIT_SUCCESS 0x10
#define SHUTDOWN_EXIT_FAILURE 0x11

/**
 * @brief Say whether stopping the machine may use QEMU's isa-debug-exit port
 *
 * Off until a profile turns it on. Real hardware has no such device, and a
 * write to its port would reach whatever happens to decode it, so only a
 * kernel that knows it runs under the harness may use it.
 *
 * @param enabled true to exit QEMU on shutdown, false to halt
 */
void shutdown_use_debug_exit(bool enabled);

/**
 * @brief Stop the machine with an exit value
 *
 * Exits QEMU with the value when the debug-exit device is in use, and halts
 * the CPU with interrupts off either way.
 *
 * @param value SHUTDOWN_EXIT_SUCCESS or SHUTDOWN_EXIT_FAILURE
 */
__attribute__((noreturn)) void shutdown_exit(uint32_t value);

/**
 * @brief Stop the machine after something the kernel cannot recover from
 */
__attribute__((noreturn)) void shutdown_fail(void);

/**
 * @brief Restart the machine: through the 8042's reset line, or, with the
 *        debug exit, by ending QEMU as shutdown_exit does on success
 */
__attribute__((noreturn)) void shutdown_restart(void);

#ifdef __cplusplus
}
#endif

#endif /* _SHUTDOWN_H_ */
