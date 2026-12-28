/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * Init's supervision of the boot's components (ADR-184): a thread of its
 * own hears of each one that ends, starts it again, with those that call
 * it, and mounts again what init had mounted, since a file system's server
 * that starts again offers its drive unmounted. One that keeps ending is
 * left as it is after three restarts (PROVISIONAL): starting it again would
 * only end it again.
 */

#include "init.h"

#define NAME_SIZE 64
#define RESTARTS_MAX 3U

/* The components that ended, and how often each was started again. */
typedef struct
{
    char name[NAME_SIZE];
    DWORD restarts;
} Restarted;

static Restarted restarted[16];
static DWORD restarted_count;

/* The kernel starts components again for one thread at a time. */
static CRITICAL_SECTION restarting;

DWORD restart_component(const char *name)
{
    DWORD error;

    EnterCriticalSection(&restarting);
    error = init_restart(name);
    LeaveCriticalSection(&restarting);

    return error;
}

static BOOL same_name(const char *first, const char *second)
{
    DWORD i = 0;

    while (first[i] != '\0' && first[i] == second[i]) {
        i++;
    }

    return first[i] == second[i];
}

/* Its record, made on its first end; NULL with no room for one more. */
static Restarted *record_of(const char *name)
{
    for (DWORD i = 0; i < restarted_count; i++) {
        if (same_name(restarted[i].name, name)) {
            return &restarted[i];
        }
    }
    if (restarted_count == sizeof(restarted) / sizeof(restarted[0])) {
        return 0;
    }
    text_copy(restarted[restarted_count].name, name, NAME_SIZE);
    restarted[restarted_count].restarts = 0;

    return &restarted[restarted_count++];
}

static void say_name(const char *before, const char *name, const char *after)
{
    char line[INIT_LINE_SIZE];
    DWORD length = 0;

    length = text_append(line, length, before);
    length = text_append(line, length, name);
    length = text_append(line, length, after);
    init_log_write(line, length);
}

static DWORD WINAPI supervise(void *unused)
{
    static char name[NAME_SIZE];

    (void) unused;
    for (;;) {
        DWORD length = init_wait_end(name, NAME_SIZE - 1);

        if (length == 0) {
            return 0;
        }
        name[length] = '\0';
        say_name("", name, " ended");

        Restarted *record = record_of(name);

        if (record == 0 || record->restarts == RESTARTS_MAX) {
            say_name("", name, " ended again, not restarted");
            continue;
        }
        record->restarts++;
        say_name("restarting ", name, "");

        DWORD error = restart_component(name);

        if (error != 0) {
            char line[INIT_LINE_SIZE];
            DWORD line_length = 0;

            line_length = text_append(line, line_length, name);
            line_length = text_append(line, line_length, " could not start again, error ");
            line_length = text_append_decimal(line, line_length, error);
            init_log_write(line, line_length);
            continue;
        }
        remount_drives();
        if (same_name(name, NETWORK_COMPONENT)) {
            network_configure();
        }
    }
}

void supervise_start(void)
{
    DWORD id;

    InitializeCriticalSection(&restarting);
    CloseHandle(CreateThread(0, 0, supervise, 0, 0, &id));
}
