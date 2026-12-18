/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _INIT_SERVICES_H_
#define _INIT_SERVICES_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * What the kernel does for INIT.EXE alone, through private calls no other
 * process may make (ADR-174): read the kernel log, add a line to it, and end
 * every other process before init itself exits.
 */

/* The most a read of the log or a line written to it hands over at once. */
#define INIT_SERVICES_CHUNK 128U

/**
 * @brief Name the process the runtime kernel booted as init
 *
 * @param pid Its process ID; 0, as in a kernel with no init, names none
 */
void init_services_set(uint32_t pid);

/**
 * @brief Whether the running process is init
 */
bool init_services_is_init(void);

/**
 * @brief End the session as ExitWindowsEx ends it (ADR-203)
 *
 * How it ended is kept for init to ask, a restart for the machine to make
 * once init has shut down, and every process ends but init, the one showing
 * init's console, the native components and the caller, which ends itself.
 *
 * @param how INIT_SESSION_LOG_OFF, INIT_SESSION_SHUT_DOWN, INIT_SESSION_RESTART or
 *        INIT_SESSION_RESTART_DOS
 */
void init_services_end_session(uint32_t how);

/**
 * @brief Keep whether F95 started the kernel from DOS (ADR-450)
 *
 * Its command line then carries the word "dos", and MS-DOS mode has a DOS
 * to restart into.
 */
void init_services_set_dos_start(bool from_dos);

/**
 * @brief Whether F95 started the kernel from DOS
 */
bool init_services_dos_start(void);

/**
 * @brief How the session last ended, INIT_SESSION_NOT_ENDED when it has not
 *        since init last asked; asking forgets it
 */
uint32_t init_services_session_end(void);

/**
 * @brief Whether a session ended to restart the machine
 */
bool init_services_restart_due(void);

/**
 * @brief Copy what the kernel logged since init's last read into init's
 *        buffer, waiting until there is something
 *
 * A read the ring overtook skips what it lost (ADR-173).
 *
 * @param buffer Init's buffer
 * @param size Its size; at most INIT_SERVICES_CHUNK bytes are copied
 * @return Bytes copied, or 0 when the buffer could not be written
 */
uint32_t init_services_read_log(uint32_t buffer, uint32_t size);

/**
 * @brief Add one of init's lines to the kernel log, and so the serial line
 *
 * It goes out as "INIT: " and the text, which ends at its first NUL, CR or
 * LF or after INIT_SERVICES_CHUNK bytes.
 *
 * @return false when the text could not be read
 */
bool init_services_write_log(uint32_t text, uint32_t length);

/**
 * @brief End every process but init, as TerminateProcess does
 */
void init_services_end_others(void);

/**
 * @brief 0xF012: mount a drive a server offers, waiting for its answer (ADR-183)
 *
 * @return As volume_mount's
 */
uint32_t init_services_mount(uint32_t letter);

/**
 * @brief 0xF013: unmount a drive, waiting for its answer (ADR-183)
 *
 * @return As volume_unmount's
 */
uint32_t init_services_unmount(uint32_t letter);

/**
 * @brief 0xF014: wait for a component of the boot's list to end after it was ready (ADR-184)
 *
 * @param buffer Where its name goes, in init's memory
 * @param size Its size
 * @return The name's length, or 0 once the machine shuts down
 */
uint32_t init_services_wait_end(uint32_t buffer, uint32_t size);

/**
 * @brief 0xF015: start a list's component again, with its callers, and wait for them (ADR-184)
 *
 * @param name The name, in init's memory
 * @param length Its length, shorter than a component's name may be
 * @return component_restart_t's value: 0 once each is ready
 */
uint32_t init_services_restart(uint32_t name, uint32_t length);

/**
 * @brief Let any reader of the log run again once there is more to read
 *
 * The scheduler calls it where a thread goes back to ring 3 or gives the CPU
 * up, and when it is idle, rather than the serial line waking readers as it
 * writes: the line writes from inside the scheduler too.
 */
void init_services_wake_readers(void);

#ifdef __cplusplus
}
#endif

#endif
