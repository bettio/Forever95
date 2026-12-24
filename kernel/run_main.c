/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include <stdbool.h>
#include <stdint.h>

#include "boot_info.h"
#include "boot_objects.h"
#include "component_boot.h"
#include "init.h"
#include "init_services.h"
#include "process.h"
#include "process_env.h"
#include "process_report.h"
#include "process_spawn.h"
#include "serial.h"
#include "shutdown.h"
#include "volume.h"

#ifdef CONFIG_GUI
#include "scheduler.h"
#include "user32.h"
#endif

/*
 * A kernel without the test controller starts the boot's components, if its
 * start list names any (ADR-177), then runs one program and stops: INIT.EXE
 * when the boot holds it, which starts everything else (ADR-174), and
 * APP.EXE otherwise. The word below on the command line lets the harness end
 * QEMU once it has; without it the machine halts, as it would on hardware
 * with no such device.
 */
#define EXIT_QEMU_WORD "exit=qemu"
/* F95 puts this word on the command line when it starts the kernel from DOS (ADR-450). */
#define DOS_WORD "dos"
/*
 * With this word the boot shows its messages: init's console, with the kernel
 * log, from the first line on. Without it init starts hidden, and shows a
 * window of its own (ADR-800).
 */
#define MESSAGES_WORD "messages"
#define INIT_PROGRAM_NAME "INIT.EXE"

/* Too large for the kernel stack, and there is exactly one bring-up. */
static KernelBoot boot;
static bool messages_asked;

/* Bring-up that works needs no commentary; one step that did not does. */
static void report_failure(const char *name, bool passed)
{
    if (!passed) {
        serial_write("BOOT_FAILED: ");
        serial_write_line(name);
    }
}

static const char *outcome_name(process_outcome_t outcome)
{
    switch (outcome) {
    case ProcessExited:
        return "exited";
    case ProcessFailed:
        return "failed";
    case ProcessFaulted:
        return "faulted";
    case ProcessParked:
        return "parked";
    case ProcessStalled:
        return "stalled";
    }

    return "unknown";
}

/*
 * With a console window in the boot, a console program shows its console
 * there, and its output goes to it as well as to the serial line
 * (ADR-171); without one, or without a window system, it runs as its tests
 * run it. Init's console shows the kernel log, which is on the serial line
 * already, so its output is not sent there again.
 */
static bool console_window_in_boot(void)
{
#ifdef CONFIG_GUI
    return boot_objects_find(&boot.catalog, CONSOLE_VIEW_PROGRAM_NAME) != NULL;
#else
    return false;
#endif
}

/* Without a window system there is nothing init could show in its console's place. */
static bool starts_hidden(const BootObject *init)
{
#ifdef CONFIG_GUI
    return init != NULL && !messages_asked;
#else
    (void) init;

    return false;
#endif
}

static void run_application(void)
{
    const BootObject *input = boot_objects_find(&boot.catalog, BOOT_INPUT_MODULE_NAME);
    Win32Process *process = NULL;
    pe_error_t load_error = PeOk;

    const BootObject *init = boot_objects_find(&boot.catalog, INIT_PROGRAM_NAME);
    const BootObject *application = init != NULL ? init : boot_objects_application(&boot.catalog);
    process_spawn_error_t spawned = ProcessSpawnNotFound;

    if (application != NULL && console_window_in_boot() && !starts_hidden(init)) {
        spawned = process_spawn_shown(&boot.catalog, &boot.allocator, application, input,
                                      init == NULL, &process, &load_error);
    } else if (application != NULL) {
        spawned = process_spawn(&boot.catalog, &boot.allocator, application, input, &process,
                                &load_error);
    }

    switch (spawned) {
    case ProcessSpawnOk:
        break;
    case ProcessSpawnNotFound:
        serial_write_line("RUN: no " BOOT_APPLICATION_MODULE_NAME " module");
        return;
    case ProcessSpawnLoadFailed:
        process_report_load_error(process, load_error);
        process_reap(process);
        return;
    case ProcessSpawnPoolFull:
    case ProcessSpawnNoMemory:
    case ProcessSpawnBadName:
        serial_write_line("RUN: no room for the process");
        return;
    }

    if (init != NULL) {
        init_services_set(process_id(process));
    }
    if (starts_hidden(init)) {
        process_env_start_hidden(process_env_of(process));
    }

    process_outcome_t outcome = process_start(process);

    serial_write("RUN: ");
    serial_write_line(outcome_name(outcome));

    if (outcome == ProcessExited) {
        process_report_exit(process);
    }

    /*
     * What the program started and left behind, stopped for good since nothing
     * can run any more, ends with it; whatever ended is collected (ADR-168).
     */
    process_end_others(process);
    process_reap(process);
}

#ifdef CONFIG_GUI
/*
 * Said once, the first time the program waits for its user: not while a
 * driver waits for its device inside a request (ADR-572), as the disk does
 * while init mounts a drive, which the user does not wait for.
 */
static bool waiting_for_user(void)
{
    static bool said;
    bool waiting = user32_any_waiting();

    if (waiting && !said && !components_awaiting()) {
        said = true;
        serial_write_line("RUN: waiting for input");
    }

    return waiting;
}
#endif

void kmain(uint32_t multiboot_magic, uint32_t multiboot_info_addr);

void kmain(uint32_t multiboot_magic, uint32_t multiboot_info_addr)
{
    serial_init();
    shutdown_use_debug_exit(
        kernel_command_has_word(multiboot_magic, multiboot_info_addr, EXIT_QEMU_WORD));

    kernel_init(multiboot_magic, multiboot_info_addr, report_failure, &boot);
    init_services_set_dos_start(
        kernel_command_has_word(multiboot_magic, multiboot_info_addr, DOS_WORD));
    messages_asked = kernel_command_has_word(multiboot_magic, multiboot_info_addr, MESSAGES_WORD);

#ifdef CONFIG_GUI
    /* A window program waits for its user here, however long that takes. */
    scheduler_set_input_source(waiting_for_user, user32_route_input);
    user32_set_caret_blink(true);
#endif

    /*
     * The components first, each ready before the next, then the program
     * (ADR-177). Init mounts the drives they offer; without init, the kernel
     * has each mounted as it is offered (ADR-183).
     */
    volume_set_automount(boot_objects_find(&boot.catalog, INIT_PROGRAM_NAME) == NULL);
    component_boot_start(&boot.catalog, &boot.allocator, NULL);
    run_application();

    /* A session ended to restart the machine restarts it once all has stopped (ADR-203). */
    bool restart = init_services_restart_due();

    if (restart) {
        serial_write_line("RUN: restart");
    }
    serial_write_line("RUN: done");
    if (restart) {
        shutdown_restart();
    }
    shutdown_exit(SHUTDOWN_EXIT_SUCCESS);
}
