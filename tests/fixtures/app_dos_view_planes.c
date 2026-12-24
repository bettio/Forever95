/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Pictures that a DOS program draws in the card's four planes, on the whole
 * screen (ADR-364). C:\DOS\D3VID.EXE draws sixteen bars in 320 by 200, each
 * pixel two by two between bars of black, and in 640 by 480, and four in a
 * CGA's mode, whose pixels are where text is (ADR-365). C:\DOS\PLANES.EXE
 * leaves one of 320 by 240 in 256 colours, a mode of its own making, which the
 * suite takes.
 *
 * It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_dos_view_text.h"

#define BLUE 0x00AA0000UL
#define BROWN 0x000055AAUL
#define CYAN 0x00FFFF55UL
#define MAGENTA 0x00FF55FFUL

void mainCRTStartup(void);

static char draws_200[] = "C:\\DOS\\D3VID.EXE /M:0D /W:1 /T";
static char draws_480[] = "C:\\DOS\\D3VID.EXE /M:12 /W:1 /T";
static char draws_cga[] = "C:\\DOS\\D3VID.EXE /M:04 /W:1 /T";
static char draws_240[] = "C:\\DOS\\PLANES.EXE /H";

/* D3VID's four bars, in the CGA's bright colours. */
static int seen_four(void)
{
    return turns(DESKTOP_WIDTH - 1, 439, WHITE) && turns(159, 40, BLACK) && turns(160, 40, CYAN) &&
           turns(320, 41, MAGENTA) && turns(480, 42, WHITE) && turns(320, 39, BLACK);
}

/* Its sixteen, from row @p top on: the second blue, the seventh brown, the last white. */
static int seen_bars(char *line, int top)
{
    PROCESS_INFORMATION process;
    int seen;

    if (!start_program(line, &process)) {
        return 0;
    }
    if (line == draws_cga) {
        seen = seen_four();
    } else {
        seen = turns(DESKTOP_WIDTH - 1, DESKTOP_HEIGHT - 1 - top, WHITE) &&
               turns(60, top, BLUE) && turns(30, top, BLACK) && turns(260, top, BROWN) &&
               turns(DESKTOP_WIDTH - 1, 0, top == 0 ? WHITE : BLACK);
    }
    if (text_stays(process.hProcess, "Finished - D3VID")) {
        return seen;
    }
    CALL(TerminateProcess(process.hProcess, 0));

    return 0;
}

/* The picture held still until the suite has it, then the key it waits for. */
static unsigned long own_mode(void)
{
    PROCESS_INFORMATION process;
    unsigned long checks = 0;

    if (!start_program(draws_240, &process)) {
        return 0;
    }
    if (window_is("DosView", 1) && turns(0, 0, WHITE) &&
        turns(DESKTOP_WIDTH - 1, DESKTOP_HEIGHT - 1, WHITE)) {
        checks |= APP_DOS_VIEW_PLANES_OWN;
        CALL(Sleep(HELD));
    }
    key('X', 0x2D);
    if (text_stays(process.hProcess, "Finished - PLANES")) {
        return checks | APP_DOS_VIEW_PLANES_TEXT;
    }
    CALL(TerminateProcess(process.hProcess, 0));

    return checks;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    CALL(FreeConsole());
    checks |= seen_bars(draws_200, 40) ? APP_DOS_VIEW_PLANES_200 : 0;
    checks |= seen_bars(draws_480, 0) ? APP_DOS_VIEW_PLANES_480 : 0;
    checks |= seen_bars(draws_cga, 40) ? APP_DOS_VIEW_PLANES_CGA : 0;
    checks |= own_mode();
    if (stack_balanced) {
        checks |= APP_DOS_VIEW_PLANES_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
