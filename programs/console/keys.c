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

/* The console's input, which names the console to the kernel. */
static HANDLE console_input;

static BOOL hand_over(const MSG *message)
{
    unsigned long taken = SYSCALL_CONSOLE_KEY;
    HANDLE handle = console_input;
    const MSG *retrieved = message;

    __asm__ __volatile__("int $0x30"
                         : "+a"(taken), "+c"(handle), "+d"(retrieved)
                         :
                         : "memory");

    return taken != 0;
}

void keys_start(HANDLE input)
{
    console_input = input;
}

BOOL keys_take(const MSG *message)
{
    if (message->message != WM_KEYDOWN && message->message != WM_KEYUP) {
        return FALSE;
    }

    return hand_over(message);
}

/*
 * The window's close goes to the console's programs the same way, as the
 * control event of a close, which only those with a handler hear: the rest
 * run on, and the window with them, as Windows 95's did (Q65RISK).
 */
void keys_close(HWND window)
{
    MSG message = {0};

    message.hwnd = window;
    message.message = WM_CLOSE;
    (void) hand_over(&message);
}
