/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The network's restart program (ADR-699): named init by its suite, over the
 * card's driver, the network process and a client that talks to another
 * machine each time it starts. It starts the client again; the driver, and
 * then the client, whose conversation needs the network process to have begun
 * anew with the driver; and the network process, and then the client. It
 * reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

/* Init's call, which the suite lets this program make (kernel/win32/user_startup.h). */
#define SYSCALL_INIT_RESTART 0xF015UL
#define RESTART_OK 0UL

static int restart(const char *name)
{
    unsigned long id = SYSCALL_INIT_RESTART;
    unsigned long length = app_strlen(name);

    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(name), "+d"(length) : : "memory");

    return id == RESTART_OK;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (restart("nettalk")) {
        checks |= APP_NET_RESTART_CLIENT;
    }
    if (restart("rtl8139") && restart("nettalk")) {
        checks |= APP_NET_RESTART_DRIVER;
    }
    if (restart("tcpip") && restart("nettalk")) {
        checks |= APP_NET_RESTART_STACK;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
