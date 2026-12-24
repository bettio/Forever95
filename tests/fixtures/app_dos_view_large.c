/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * VESA's pictures on the whole screen (ADR-361). C:\DOS\D3VID.EXE draws one of
 * 800 by 600 and one of 1024 by 768, for each of which the screen takes its
 * size, and has its own again when the program is done. C:\DOS\DRAWBOTH.EXE
 * then draws one of 640 by 480, half of it through the window at A000h and
 * half as one block, which the suite takes. Each program's last words are in
 * its console's window, which stays for them.
 *
 * It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_dos_view.h"

__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);

#define WM_CLOSE 0x0010U
#define DESKTOP_WIDTH 640
#define DESKTOP_HEIGHT 480

void mainCRTStartup(void);

static char draws_600[] = "C:\\DOS\\D3VID.EXE /M:103 /W:1 /T";
static char draws_768[] = "C:\\DOS\\D3VID.EXE /M:105 /W:1 /T";
static char draws_both[] = "C:\\DOS\\DRAWBOTH.EXE /B:32 /H";

/* The console's window with the text of a program that has ended, closed by its box. */
static int text_stays(void *process, const char *title)
{
    void *window = 0;
    unsigned long waited;
    char now[64] = "";

    for (unsigned long tries = 0; tries < TRIES; tries++) {
        int visible = 0;

        CALL(window = FindWindowA("tty", 0));
        if (window != 0) {
            CALL(visible = IsWindowVisible(window));
            CALL(GetWindowTextA(window, now, sizeof(now)));
        }
        if (visible && app_text_equal(now, title)) {
            break;
        }
        rest();
    }
    if (!app_text_equal(now, title) || !screen_is(DESKTOP_WIDTH, DESKTOP_HEIGHT)) {
        return 0;
    }
    CALL(PostMessageA(window, WM_CLOSE, 0, 0));
    CALL(waited = WaitForSingleObject(process, END_WAIT));

    return waited == WAIT_OBJECT_0;
}

/*
 * D3VID's picture, X xor Y, @p width by @p height: its first pixel black and,
 * white, one in its last column and one in its last row.
 */
static int seen_whole(char *line, int width, int height, int white_x, int white_y)
{
    PROCESS_INFORMATION process;
    int seen;

    if (!start_program(line, &process)) {
        return 0;
    }
    seen = screen_is(width, height) && turns(white_x, height - 1, WHITE) &&
           turns(width - 1, white_y, WHITE) && turns(0, 0, BLACK) && window_is("tty", 0);
    if (text_stays(process.hProcess, "Finished - D3VID")) {
        return seen;
    }
    CALL(TerminateProcess(process.hProcess, 0));

    return 0;
}

/* The picture held still until the suite has it, then the key it waits for. */
static unsigned long both_ways(void)
{
    PROCESS_INFORMATION process;
    unsigned long checks = 0;

    if (!start_program(draws_both, &process)) {
        return 0;
    }
    if (window_is("DosView", 1) && turns(0, 0, WHITE) &&
        turns(DESKTOP_WIDTH - 1, DESKTOP_HEIGHT - 1, WHITE)) {
        checks |= APP_DOS_VIEW_LARGE_BOTH;
        CALL(Sleep(HELD));
    }
    key('X', 0x2D);
    if (text_stays(process.hProcess, "Finished - DRAWBOTH")) {
        return checks | APP_DOS_VIEW_LARGE_TEXT;
    }
    CALL(TerminateProcess(process.hProcess, 0));

    return checks;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    CALL(FreeConsole());
    /* Colour 15 is white: 600 and 599 differ in it alone, as do 799 and 528 in their low bytes. */
    checks |= seen_whole(draws_600, 800, 600, 600, 528) ? APP_DOS_VIEW_LARGE_600 : 0;
    checks |= seen_whole(draws_768, 1024, 768, 1008, 752) ? APP_DOS_VIEW_LARGE_768 : 0;
    checks |= both_ways();
    if (stack_balanced) {
        checks |= APP_DOS_VIEW_LARGE_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
