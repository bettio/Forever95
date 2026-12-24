/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The box over the window of a DOS program that an exception ended, against
 * Windows 95's (run D3; ADR-357). BADOP.COM is started three times in a
 * window of its own, and a key sends it to its bad instruction. The first
 * time the box is where the console put its window: its place in the window,
 * its size, its words and what Details>> adds, and OK, which ends the program
 * with Windows 95's code, its window with it though a line is on the screen.
 * The second time the window lies past the screen's last corner: the box is
 * whole on the screen, and once it has grown too, and the window's own close
 * box ends the program with no question. The third time it lies past the
 * first corner, and the box's close box ends the program as OK does. The
 * lines are held in dos/expect/BADOP.txt.
 */

#include "win32.h"

#define CREATE_NEW_CONSOLE 0x00000010UL
#define CONSOLE_CLASS "tty"
#define DIALOG_CLASS "#32770"
#define TITLE "BADOP"
/* What is waited for is looked for every 20 ms, for 20 s at most. */
#define TRIES 1000
#define STEP 20
#define END_WAIT 20000
/* One press of the space bar, and its release, as a message tells it. */
#define SPACE_DOWN 0x00390001L
#define SPACE_UP 0xC0390001L
/* The box's controls, by the numbers Windows 95's have. */
#define BOX_TEXT 3
#define BOX_HINT 0xFFFF
#define BOX_MORE 5
#define BOX_WORDS 6
#define BOX_PLACE 7
#define BOX_SERVED 10

#define SAY(...) say(line, wsprintfA(line, __VA_ARGS__))

static char line[512];

void mainCRTStartup(void);

static void say(const char *text, int length)
{
    DWORD written;

    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, (DWORD) length, &written, 0);
}

/* The program's window of @p class_name, once it is shown, or 0. */
static HWND found(const char *class_name)
{
    for (int tries = 0; tries < TRIES; tries++) {
        HWND window = FindWindowA(class_name, TITLE);

        if (window != 0 && IsWindowVisible(window)) {
            return window;
        }
        Sleep(STEP);
    }

    return 0;
}

static HANDLE start(void)
{
    static char command[] = "BADOP.COM";
    STARTUPINFOA startup = {0};
    PROCESS_INFORMATION process = {0};

    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, command, 0, 0, FALSE, CREATE_NEW_CONSOLE, 0, 0, &startup, &process)) {
        SAY("not started\r\n");
        ExitProcess(1);
    }

    return process.hProcess;
}

/* The key the program waits for, and the box that its bad instruction brings. */
static HWND box_after_key(HWND window)
{
    PostMessageA(window, WM_KEYDOWN, VK_SPACE, SPACE_DOWN);
    PostMessageA(window, WM_KEYUP, VK_SPACE, SPACE_UP);

    return found(DIALOG_CLASS);
}

/* Details>> pressed, and the box's new size waited for. */
static RECT press_more(HWND box)
{
    RECT before;
    RECT now;

    GetWindowRect(box, &before);
    PostMessageA(box, WM_COMMAND, BOX_MORE, 0);
    for (int tries = 0; tries < TRIES; tries++) {
        GetWindowRect(box, &now);
        if (now.bottom - now.top != before.bottom - before.top &&
            !IsWindowEnabled(GetDlgItem(box, BOX_MORE))) {
            break;
        }
        Sleep(STEP);
    }

    return now;
}

static void say_text(HWND box, const char *what, int id)
{
    char text[256];

    GetDlgItemTextA(box, id, text, sizeof(text));
    SAY("text|%s=%s\r\n", what, text);
}

static void say_end(const char *how, HANDLE process, HWND window)
{
    DWORD code = 0;

    WaitForSingleObject(process, END_WAIT);
    GetExitCodeProcess(process, &code);
    CloseHandle(process);
    /* The console's window goes as its host hears that the console has. */
    for (int tries = 0; tries < TRIES && IsWindow(window); tries++) {
        Sleep(STEP);
    }
    SAY("%s|code=%lu|window=%d|boxes=%d\r\n", how, code, IsWindow(window),
        FindWindowA(DIALOG_CLASS, 0) != 0);
}

static void box_and_its_end(void)
{
    char text[32];
    POINT client = {0, 0};
    HANDLE process = start();
    HWND window = found(CONSOLE_CLASS);
    HWND box = box_after_key(window);
    HWND owner = GetWindow(box, GW_OWNER);
    RECT at;

    ClientToScreen(window, &client);
    GetWindowRect(box, &at);
    SAY("box|x=%ld|y=%ld|w=%ld|h=%ld|front=%d|topmost=%d|owned=%d|owner_shown=%d\r\n",
        at.left - client.x, at.top - client.y, at.right - at.left, at.bottom - at.top,
        GetForegroundWindow() == box, (GetWindowLongA(box, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0,
        owner != 0, IsWindowVisible(owner));
    say_text(box, "said", BOX_TEXT);
    say_text(box, "hint", BOX_HINT);
    say_text(box, "ok", IDOK);
    say_text(box, "more", BOX_MORE);

    RECT grown = press_more(box);

    SAY("more|x=%ld|y=%ld|w=%ld|h=%ld|greyed=%d\r\n", grown.left - at.left, grown.top - at.top,
        grown.right - grown.left, grown.bottom - grown.top,
        !IsWindowEnabled(GetDlgItem(box, BOX_MORE)));
    say_text(box, "words", BOX_WORDS);
    /* The segment is wherever DOS had room: the offset alone is the program's. */
    GetDlgItemTextA(box, BOX_PLACE, text, sizeof(text));
    SAY("text|place=%s|colon=%d\r\n", &text[5], text[4] == ':');
    say_text(box, "served", BOX_SERVED);
    PostMessageA(box, WM_COMMAND, IDOK, 0);
    say_end("ok", process, window);
}

/* A program whose window is at @p left and @p top once its box comes. */
static HWND box_of_window_at(int left, int top, HANDLE *process_out, HWND *window_out)
{
    RECT at;

    *process_out = start();
    *window_out = found(CONSOLE_CLASS);
    SetWindowPos(*window_out, 0, left, top, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    for (int tries = 0; tries < TRIES; tries++) {
        GetWindowRect(*window_out, &at);
        if (at.left == left && at.top == top) {
            break;
        }
        Sleep(STEP);
    }

    return box_after_key(*window_out);
}

/* How far the box is from the work area's four sides. */
static void say_room(const char *what, const RECT *at)
{
    RECT area;

    SystemParametersInfoA(SPI_GETWORKAREA, 0, &area, 0);
    SAY("%s|left=%ld|top=%ld|right=%ld|bottom=%ld\r\n", what, at->left - area.left,
        at->top - area.top, area.right - at->right, area.bottom - at->bottom);
}

static void box_past_the_last_corner(void)
{
    HANDLE process;
    HWND window;
    HWND box = box_of_window_at(400, 300, &process, &window);
    RECT at;

    GetWindowRect(box, &at);
    say_room("last_corner", &at);
    at = press_more(box);
    say_room("last_corner_more", &at);
    PostMessageA(window, WM_SYSCOMMAND, SC_CLOSE, 0);
    say_end("window_closed", process, window);
}

static void box_past_the_first_corner(void)
{
    HANDLE process;
    HWND window;
    HWND box = box_of_window_at(-200, -150, &process, &window);
    RECT at;

    GetWindowRect(box, &at);
    say_room("first_corner", &at);
    PostMessageA(box, WM_SYSCOMMAND, SC_CLOSE, 0);
    say_end("box_closed", process, window);
}

void mainCRTStartup(void)
{
    box_and_its_end();
    box_past_the_last_corner();
    box_past_the_first_corner();
    ExitProcess(0);
}
