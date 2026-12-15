/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What a DOS host tells the window of the console it runs in. The window is
 * another program's, CONSOLE.EXE's, and what it does at its close box and
 * with a key depends on the host's program: whether it runs, whether it
 * takes the close command itself, whether it has ended.
 *
 * The kernel keeps one word for a console, through a call of its own: a
 * program of the console leaves the word there, and the console's viewer
 * reads it. The kernel reads nothing in it. These are its values.
 */
#ifndef FOREVER95_CONSOLE_HOST_H
#define FOREVER95_CONSOLE_HOST_H

/*
 * ECX is the caller's handle to the console's input. From a program of the
 * console EDX is the word to leave, and EAX comes back TRUE; from the
 * console's viewer EAX comes back as the word last left, 0 when none was.
 */
#define SYSCALL_CONSOLE_HOST 0xF032UL

/*
 * No DOS host has said anything: a console program's window. A DOS host
 * leaves it too for a program that is to be closed without a question.
 */
#define CONSOLE_HOST_NONE 0UL
/* Its program runs and takes no close command: a close is asked about first. */
#define CONSOLE_HOST_RUNNING 1UL
/* Its program runs and takes the close command itself. */
#define CONSOLE_HOST_CLOSE_AWARE 2UL
/* Its program has ended, and the window stays for what it left. */
#define CONSOLE_HOST_FINISHED 3UL

#endif
