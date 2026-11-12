/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The restart program (ADR-184): named init by its suite, over the restart
 * test's list, a toy file server that offers C: and a client that calls it,
 * which share a region where the server counts the calls it answered; C:'s
 * \SERVED reads as that count. It starts the client again alone: the server
 * answers on, and the new client's call finds the region as the server left
 * it. It has the client call the server to end it, which leaves C: answering
 * nothing and the client waiting in that call for good, then starts the server
 * again, which starts the client again with it: C: answers again, and the
 * region they share is a new one, with the new client's call alone counted.
 * Init is told of the server's end, and of nothing a restart ended. The
 * client started again while the server has ended never becomes ready, and
 * the restart says so. A name the list lacks is no restart. It reports what it found in its exit status
 * (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);

#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFUL
#define FILE_ATTRIBUTE_ARCHIVE 0x20UL

/* Init's calls, which the suite lets this program make (kernel/win32/user_startup.h). */
#define SYSCALL_INIT_WAIT_END 0xF014UL
#define SYSCALL_INIT_RESTART 0xF015UL
#define RESTART_OK 0UL
#define RESTART_UNKNOWN 1UL
#define RESTART_FAILED 2UL

/* How long the server may take to end once told to: 3 s. */
#define END_TRIES 150
#define END_TRY_MS 20UL

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static unsigned long restart(const char *name)
{
    unsigned long id = SYSCALL_INIT_RESTART;
    unsigned long length = app_strlen(name);

    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(name), "+d"(length) : : "memory");

    return id;
}

/* The name of the next component init is told ended, as long as its text is. */
static unsigned long wait_end(char *name, unsigned long size)
{
    unsigned long id = SYSCALL_INIT_WAIT_END;

    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(name), "+d"(size) : : "memory");

    return id;
}

static unsigned long attributes_of(const char *name)
{
    unsigned long attributes;

    CALL(attributes = GetFileAttributesA(name));

    return attributes;
}

/* The server answers, and has answered as many calls as given. */
static int serves(unsigned long calls)
{
    return attributes_of("C:\\ALIVE.TXT") == FILE_ATTRIBUTE_ARCHIVE &&
           attributes_of("C:\\SERVED") == calls;
}

void mainCRTStartup(void)
{
    static char ended[64];
    unsigned long checks = 0;

    /* The client called the server once as it started. */
    if (serves(1)) {
        checks |= APP_RESTART_ALIVE;
    }
    /* The client alone: the server, which the client calls, lives on, and so does their region. */
    if (restart("client") == RESTART_OK && serves(2)) {
        checks |= APP_RESTART_CLIENT;
    }
    /*
     * The client, told by the server, calls it to end it: C: answers nothing
     * more, not ready until the server's drive goes, then nobody's.
     */
    if (attributes_of("C:\\CALL") == FILE_ATTRIBUTE_ARCHIVE) {
        for (int tries = 0; tries < END_TRIES; tries++) {
            if (attributes_of("C:\\ALIVE.TXT") == INVALID_FILE_ATTRIBUTES) {
                checks |= APP_RESTART_ENDED;
                break;
            }
            CALL(Sleep(END_TRY_MS));
        }
    }
    /*
     * Init is told the server ended, and that first: the client's end, which
     * the restart above caused, was not told.
     */
    if (wait_end(ended, sizeof(ended)) == 6 && app_bytes_equal(ended, "server", 6)) {
        checks |= APP_RESTART_TOLD;
    }
    /*
     * The client alone, while the server it calls has ended: with no server at
     * the channel's other end its call is refused, and it ends before it is
     * ready, which the restart says.
     */
    if (restart("client") == RESTART_FAILED) {
        checks |= APP_RESTART_UNREADY;
    }
    /* The server, and the client waiting in a call to it: a new region, one call counted. */
    if (restart("server") == RESTART_OK && serves(1)) {
        checks |= APP_RESTART_SERVER;
    }
    if (restart("nobody") == RESTART_UNKNOWN && restart("") == RESTART_UNKNOWN) {
        checks |= APP_RESTART_UNKNOWN;
    }
    if (stack_balanced) {
        checks |= APP_RESTART_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
