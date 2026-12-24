/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A DOS program's picture on the whole screen (ADR-360), as a person at the
 * keyboard finds it. The screen is 800 by 600 when C:\DOS\DRAW13.EXE sets its
 * mode: 640 by 480 is taken for it, each of its pixels two by two between two
 * black bars, and its console's window is hidden. The keys and the mouse
 * reach the program; another window that comes in front has its screen back;
 * the program's text is in its console's window again; and when it ends with
 * its picture on the screen nothing of it stays (D3 on Windows 95).
 *
 * It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_dos_view.h"

#define SCREEN_WIDTH 800
#define SCREEN_HEIGHT 600
#define PICTURE_WIDTH 640
#define PICTURE_HEIGHT 480

/* DRAW13's 320 by 200, each pixel two by two, in the middle. */
#define TOP 40
#define BOTTOM 439
#define RIGHT 639
/* A pixel of the square of each of its 256 colours. */
#define COLOUR_X(colour) (2 * (32 + 8 * ((colour) % 16)) + 8)
#define COLOUR_Y(colour) (TOP + 2 * (36 + 8 * ((colour) / 16)) + 8)

#define DARK_BLUE 0x00AA0000UL
#define DARK_CYAN 0x00AAAA00UL
#define BLUE 0x00FF0000UL
/* What P makes of the blue. */
#define ORANGE 0x000482FFUL

/* With the picture ten rows further on, its row 195 is past the memory's 64 KB: the first again. */
#define WRAPPED_Y (TOP + 2 * 195)

/* A movement; the pointer on the desktop goes as far, twice what the mouse counts (ADR-630). */
#define ACROSS 40
#define DOWN 20
/* Where DRAW13 marks the driver's pointer after it: from 320,100, 8 and 16 counts for 8 places. */
#define MARK_X (320 + 2 * ACROSS)
#define MARK_Y (TOP + 2 * (100 + DOWN))

/* DRAW13's exit code. */
#define EXIT_CODE 7UL
#define TITLE "DRAW13"

#define POINTER_X 700
#define POINTER_Y 500

void mainCRTStartup(void);

static char command[] = "C:\\DOS\\DRAW13.EXE";

/* The picture whole: its top left corner is drawn last. */
static int picture_there(void)
{
    return window_is("DosView", 1) && screen_is(PICTURE_WIDTH, PICTURE_HEIGHT) &&
           turns(0, TOP, WHITE);
}

static int drawn(void)
{
    return turns(0, TOP - 1, BLACK) && turns(1, TOP + 1, WHITE) && turns(2, TOP + 2, BLACK) &&
           turns(RIGHT, TOP, WHITE) && turns(RIGHT, BOTTOM, WHITE) &&
           turns(0, BOTTOM + 1, BLACK) && turns(COLOUR_X(0x01), COLOUR_Y(0x01), DARK_BLUE) &&
           turns(COLOUR_X(0x0F), COLOUR_Y(0x0F), WHITE) &&
           turns(COLOUR_X(0x20), COLOUR_Y(0x20), BLUE);
}

/* Its console's window hidden, and titled as if nobody had ever looked for it by its title. */
static int console_hidden(void)
{
    char title[64];

    if (!window_is("tty", 0)) {
        return 0;
    }
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        void *window;

        CALL(window = FindWindowA("tty", 0));
        CALL(GetWindowTextA(window, title, sizeof(title)));
        if (app_text_equal(title, TITLE)) {
            return 1;
        }
        rest();
    }

    return 0;
}

/* The button is let go and pressed again at once, and DRAW13's handler has to hear of each. */
static int mouse_reaches(void)
{
    CALL(mouse_event(MOUSEEVENTF_MOVE, ACROSS, DOWN, 0, 0));
    CALL(mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0));
    CALL(mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0));
    CALL(mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0));
    for (unsigned int passes = 0; passes < 10; passes++) {
        rest();
    }
    CALL(keybd_event(VK_SHIFT, 0x2A, 0, 0));
    key('M', 0x32);
    CALL(keybd_event(VK_SHIFT, 0x2A, KEYEVENTF_KEYUP, 0));

    if (!turns(MARK_X, MARK_Y, DARK_CYAN) || !turns(MARK_X + 7, MARK_Y + 7, DARK_CYAN)) {
        return 0;
    }
    CALL(Sleep(HELD));

    return 1;
}

/* This program's own window in front, and the picture's again. */
static int gives_way(void)
{
    void *view;
    void *window;
    int iconic = 0;

    CALL(view = FindWindowA("DosView", 0));
    CALL(window = CreateWindowExA(0, "STATIC", "In front", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 400,
                                  300, 200, 100, 0, 0, 0, 0));
    if (view == 0 || window == 0) {
        return 0;
    }
    CALL(SetForegroundWindow(window));
    if (screen_is(SCREEN_WIDTH, SCREEN_HEIGHT)) {
        CALL(iconic = IsIconic(view));
    }
    iconic = iconic && window_is("tty", 0) && turns(SCREEN_WIDTH - 1, 0, DESKTOP);
    CALL(ShowWindow(view, SW_RESTORE));
    CALL(SetForegroundWindow(view));
    iconic = picture_there() && turns(MARK_X, MARK_Y, DARK_CYAN) && iconic;
    CALL(DestroyWindow(window));

    return iconic;
}

/* The program's text in its console's window, which has the keyboard; and its picture again. */
static int goes_to_text(void)
{
    int text;

    key('T', 0x14);
    text = window_is("tty", 1) && window_is("DosView", 0) &&
           screen_is(SCREEN_WIDTH, SCREEN_HEIGHT);
    key('X', 0x2D);

    return picture_there() && window_is("tty", 0) && text;
}

static int ends(void *process)
{
    unsigned long code = 0;
    unsigned long waited;
    long pointer[2] = {0, 0};
    void *view;
    void *console;

    key(VK_ESCAPE, 0x01);
    CALL(waited = WaitForSingleObject(process, END_WAIT));
    CALL(GetExitCodeProcess(process, &code));
    if (waited != WAIT_OBJECT_0 || code != EXIT_CODE || !screen_is(SCREEN_WIDTH, SCREEN_HEIGHT)) {
        return 0;
    }
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        CALL(view = FindWindowA("DosView", 0));
        CALL(console = FindWindowA("tty", 0));
        if (view == 0 && console == 0) {
            break;
        }
        rest();
    }
    CALL(GetCursorPos(pointer));

    return view == 0 && console == 0 && turns(SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2, DESKTOP) &&
           pointer[0] == POINTER_X && pointer[1] == POINTER_Y;
}

void mainCRTStartup(void)
{
    PROCESS_INFORMATION process;
    unsigned long checks = 0;
    int started;
    int back;

    CALL(FreeConsole());
    started = set_screen(SCREEN_WIDTH, SCREEN_HEIGHT);
    CALL(SetCursorPos(POINTER_X, POINTER_Y));
    started = started && start_program(command, &process);
    if (started) {
        checks |= picture_there() ? APP_DOS_VIEW_SHOWN : 0;
    }
    if ((checks & APP_DOS_VIEW_SHOWN) != 0) {
        checks |= drawn() ? APP_DOS_VIEW_DRAWN : 0;
        checks |= console_hidden() ? APP_DOS_VIEW_CONSOLE : 0;
        key('P', 0x19);
        checks |= turns(COLOUR_X(0x20), COLOUR_Y(0x20), ORANGE) ? APP_DOS_VIEW_COLOURS : 0;
        key('S', 0x1F);
        checks |= turns(COLOUR_X(0x20), COLOUR_Y(0x20) - 20, ORANGE) && turns(8, WRAPPED_Y, WHITE)
                      ? APP_DOS_VIEW_MOVED
                      : 0;
        key('S', 0x1F);
        back = turns(COLOUR_X(0x20), COLOUR_Y(0x20) - 20, BLACK);
        checks |= mouse_reaches() && back ? APP_DOS_VIEW_MOUSE : 0;
        checks |= gives_way() ? APP_DOS_VIEW_AWAY : 0;
        CALL(mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0));
        checks |= goes_to_text() ? APP_DOS_VIEW_TEXT : 0;
        checks |= ends(process.hProcess) ? APP_DOS_VIEW_ENDED : 0;
    }
    if (started && (checks & APP_DOS_VIEW_ENDED) == 0) {
        /* It would wait for its keys for ever, and the suite for it. */
        CALL(TerminateProcess(process.hProcess, 0));
    }
    if (!set_screen(PICTURE_WIDTH, PICTURE_HEIGHT)) {
        checks = 0;
    }
    if (stack_balanced) {
        checks |= APP_DOS_VIEW_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
