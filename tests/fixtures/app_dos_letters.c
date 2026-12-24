/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Text in a graphics mode on the whole screen (ADR-366): C:\DOS\LETTERS.EXE's
 * sheet, the BIOS's three sizes of letters, their colours and a line of DOS's,
 * in a white frame, which the suite takes.
 *
 * It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_dos_view_text.h"

void mainCRTStartup(void);

static char writes[] = "C:\\DOS\\LETTERS.EXE /H";

void mainCRTStartup(void)
{
    PROCESS_INFORMATION process;
    unsigned long checks = 0;

    CALL(FreeConsole());
    if (start_program(writes, &process)) {
        /* The frame is drawn last, its right side after all of it. */
        if (window_is("DosView", 1) && turns(0, 0, WHITE) &&
            turns(DESKTOP_WIDTH - 1, DESKTOP_HEIGHT - 2, WHITE)) {
            checks |= APP_DOS_LETTERS_DRAWN;
            CALL(Sleep(HELD));
        }
        key('X', 0x2D);
        if (text_stays(process.hProcess, "Finished - LETTERS")) {
            checks |= APP_DOS_LETTERS_TEXT;
        } else {
            CALL(TerminateProcess(process.hProcess, 0));
        }
    }
    if (stack_balanced) {
        checks |= APP_DOS_LETTERS_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
