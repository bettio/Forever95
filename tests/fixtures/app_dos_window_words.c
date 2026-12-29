/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A picture only the whole screen shows (ADR-362). C:\DOS\DRAWBOTH.EXE draws in
 * a mode of VESA's, and Alt+Enter leaves a window with no picture in it but
 * the words that say where it is to be seen; Alt+Enter again shows it there.
 * The program's last text is in its console's window, which stays for it.
 *
 * It reports what it found in its exit status (ADR-029).
 */
/* Half a minute a step: an engine that a DOS program runs on draws DRAWBOTH's picture slowly. */
#define TRIES 3000UL
#include "app_dos_window.h"

#define SCREEN_WIDTH 640
#define SCREEN_HEIGHT 480
/* The bars are as for a picture of 640 by 400, which the window has no room for. */
#define WS_BARS (WS_HSCROLL | WS_VSCROLL)
/* What a row of pixels through a line of letters has of them, more or less. */
#define DARK_LEAST 20
#define DARK_MOST 300

void mainCRTStartup(void);

static char command[] = "C:\\DOS\\DRAWBOTH.EXE /B:32 /H";

static int whole(void)
{
    return turns(0, 0, WHITE) && turns(SCREEN_WIDTH - 1, SCREEN_HEIGHT - 1, WHITE) &&
           turns(1, 1, BLACK);
}

/* The black pixels of the row through the words' first line. */
static int dark_there(void)
{
    int left = (int) origin[0];
    int top = (int) origin[1];
    int dark = 0;
    void *dc;

    CALL(dc = GetDC(0));
    for (int x = left; x < left + (int) seen[2]; x++) {
        unsigned long now;

        CALL(now = GetPixel(dc, x, top + (int) seen[3] / 2 - 24));
        dark += now == BLACK;
    }
    CALL(ReleaseDC(0, dc));

    return dark;
}

/* Black on white, in the middle and nowhere near the edges; written after the white is there. */
static int words_there(void)
{
    unsigned long style;
    int left = (int) origin[0];
    int top = (int) origin[1];
    int dark = 0;

    if (!turns(left, top, WHITE) ||
        !turns(left + (int) seen[2] - 1, top + (int) seen[3] - 1, WHITE)) {
        return 0;
    }
    for (unsigned long tries = 0; tries < TRIES && dark <= DARK_LEAST; tries++) {
        rest();
        dark = dark_there();
    }
    CALL(style = (unsigned long) GetWindowLongA(pane, GWL_STYLE));

    return dark > DARK_LEAST && dark < DARK_MOST && (style & WS_BARS) == WS_BARS;
}

static int text_stays(void *process)
{
    void *console;
    unsigned long waited;

    key('X', 0x2D);
    if (!window_is("tty", 1) || !window_is("DosView", 0)) {
        return 0;
    }
    CALL(console = FindWindowA("tty", "Finished - DRAWBOTH"));
    for (unsigned long tries = 0; tries < TRIES && console == 0; tries++) {
        rest();
        CALL(console = FindWindowA("tty", "Finished - DRAWBOTH"));
    }
    CALL(PostMessageA(console, WM_CLOSE, 0, 0));
    CALL(waited = WaitForSingleObject(process, END_WAIT));

    return waited == WAIT_OBJECT_0;
}

void mainCRTStartup(void)
{
    PROCESS_INFORMATION process;
    unsigned long checks = 0;
    int started;

    CALL(FreeConsole());
    started = start_program(command, &process);
    if (started && whole()) {
        alt_enter();
        checks |= framed() && words_there() ? APP_DOS_WINDOW_WORDS_SHOWN : 0;
        CALL(Sleep(HELD));
        alt_enter();
        checks |= whole() ? APP_DOS_WINDOW_WORDS_WHOLE : 0;
        alt_enter();
        checks |= framed() && text_stays(process.hProcess) ? APP_DOS_WINDOW_WORDS_TEXT : 0;
    }
    if (started && (checks & APP_DOS_WINDOW_WORDS_TEXT) == 0) {
        CALL(TerminateProcess(process.hProcess, 0));
    }
    if (stack_balanced) {
        checks |= APP_DOS_WINDOW_WORDS_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
