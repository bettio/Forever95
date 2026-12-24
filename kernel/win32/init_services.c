/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "init_services.h"

#include "component.h"
#include "component_boot.h"
#include "kernel32.h"
#include "kernel_log.h"
#include "libk.h"
#include "process.h"
#include "registry.h"
#include "scheduler.h"
#include "serial.h"
#include "thread.h"
#include "user_startup.h"
#include "volume.h"
#include "wait_queue.h"

#ifdef CONFIG_GUI
#include "served.h"
#endif

/*
 * There is one init and one log, both the machine's; init's place in the log
 * is kept here rather than in its memory, so it cannot claim to have read
 * what it never did.
 */
static uint32_t init_pid;
/* How ExitWindowsEx last ended the session, and whether any end asked for a restart. */
static uint32_t session_end;
static bool restart_due;
/* Whether F95 started the kernel from DOS, as the command line said once at boot. */
static bool dos_start;
static uint32_t cursor;
static WaitQueue readers;
static bool readers_ready;
static uint32_t seen;

static WaitQueue *reader_queue(void)
{
    if (!readers_ready) {
        wait_queue_init(&readers);
        readers_ready = true;
    }

    return &readers;
}

void init_services_set(uint32_t pid)
{
    init_pid = pid;
    cursor = 0;
}

bool init_services_is_init(void)
{
    return init_pid != 0 && process_id(process_current()) == init_pid;
}

void init_services_end_session(uint32_t how)
{
    session_end = how;
    restart_due = restart_due || how == INIT_SESSION_RESTART || how == INIT_SESSION_RESTART_DOS;
    process_end_session(init_pid != 0 ? process_find_running(init_pid) : NULL, process_current());
}

uint32_t init_services_session_end(void)
{
    uint32_t how = session_end;

    session_end = INIT_SESSION_NOT_ENDED;

    return how;
}

bool init_services_restart_due(void)
{
    return restart_due;
}

void init_services_set_dos_start(bool from_dos)
{
    dos_start = from_dos;
}

bool init_services_dos_start(void)
{
    return dos_start;
}

uint32_t init_services_read_log(uint32_t buffer, uint32_t size)
{
    uint8_t chunk[INIT_SERVICES_CHUNK];
    uint32_t wanted = size < INIT_SERVICES_CHUNK ? size : INIT_SERVICES_CHUNK;
    uint32_t lost;
    uint32_t got;

    if (wanted == 0) {
        return 0;
    }
    for (;;) {
        got = kernel_log_read(kernel_log_machine(), &cursor, chunk, wanted, &lost);
        if (got != 0) {
            break;
        }
        seen = kernel_log_machine()->total;
        thread_wait_for_log(reader_queue());
    }

    return process_copy_out((void *) (uintptr_t) buffer, chunk, got) ? got : 0;
}

bool init_services_write_log(uint32_t text, uint32_t length)
{
    char line[INIT_SERVICES_CHUNK + 1];
    uint32_t taken = length < INIT_SERVICES_CHUNK ? length : INIT_SERVICES_CHUNK;

    if (!process_copy_in(line, (const void *) (uintptr_t) text, taken)) {
        return false;
    }
    line[taken] = '\0';
    for (uint32_t index = 0; index < taken; index++) {
        if (line[index] == '\r' || line[index] == '\n') {
            line[index] = '\0';
            break;
        }
    }
    serial_write("INIT: ");
    serial_write_line(line);

    return true;
}

/*
 * What init drew last is on the screen before the server that shows it ends:
 * the screen keeps it until the power goes. And no end is told once the
 * machine shuts down: nothing is to be started again.
 */
void init_services_end_others(void)
{
#ifdef CONFIG_GUI
    (void) display_flush();
#endif
    component_ends_silence();
    registry_keep_end();
    process_terminate_others(process_current());
}

uint32_t init_services_wait_end(uint32_t buffer, uint32_t size)
{
    char name[COMPONENT_NAME_SIZE];

    for (;;) {
        if (component_ends_silenced()) {
            return 0;
        }
        if (component_end_take(name)) {
            break;
        }
        thread_wait_for_ends(component_end_waiters());
    }

    uint32_t length = (uint32_t) strlen(name);

    if (length > size) {
        length = size;
    }

    return process_copy_out((void *) (uintptr_t) buffer, name, length) ? length : 0;
}

uint32_t init_services_mount(uint32_t letter)
{
    return volume_mount(letter);
}

/* What the profile calls hold of a file on the drive goes to its disk first (ADR-191). */
uint32_t init_services_unmount(uint32_t letter)
{
    k32_profile_drive_closing(letter);

    return volume_unmount(letter);
}

uint32_t init_services_restart(uint32_t name, uint32_t length)
{
    char text[COMPONENT_NAME_SIZE];

    if (length == 0 || length >= sizeof(text) ||
        !process_copy_in(text, (const void *) (uintptr_t) name, length)) {
        return ComponentRestartUnknown;
    }
    text[length] = '\0';

    return component_boot_restart(text);
}

static bool wake_due(void)
{
    return readers_ready && wait_queue_count(&readers) != 0 &&
           kernel_log_has_news(kernel_log_machine(), seen);
}

void init_services_wake_readers(void)
{
    Thread *waiter;

    if (!wake_due()) {
        return;
    }
    while ((waiter = wait_queue_pop(&readers)) != NULL) {
        scheduler_wake(waiter, 0);
    }
}
