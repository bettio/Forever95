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
 * The keys typed into the window are the console's input. Each WM_KEYDOWN
 * and WM_KEYUP the window retrieves is handed to the kernel, which makes the
 * console's input records of it as Windows 95 did, through a call of its own
 * (ADR-171): the one thing this program asks for that no Windows export
 * gives. The window's system keys stay its own, so that Alt+Space opens its
 * menu.
 */

#include "view.h"

#define SYSCALL_CONSOLE_KEY 0xF00EUL

BOOL keys_take(HANDLE input, const MSG *message)
{
    unsigned long taken = SYSCALL_CONSOLE_KEY;
    HANDLE handle = input;
    const MSG *retrieved = message;

    if (message->message != WM_KEYDOWN && message->message != WM_KEYUP) {
        return FALSE;
    }
    __asm__ __volatile__("int $0x30"
                         : "+a"(taken), "+c"(handle), "+d"(retrieved)
                         :
                         : "memory");

    return taken != 0;
}
