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
 * CONSOLE.EXE, a console's window (ADR-171). The kernel starts one beside
 * each console it shows, attached to that console as its viewer, and it
 * reads the console through the console calls any program makes. Started
 * any other way, it serves no console, and ends at once with exit code 1.
 *
 * The kernel ends it once the console and the program it was made for have
 * both gone; until then the window stays, as Windows 95's did after
 * FreeConsole (Q57CON `after`).
 */

#include "view.h"

#define EXIT_NO_CONSOLE 1U
#define EXIT_NO_WINDOW 2U

/* A console title's longest, with its terminator. */
#define TITLE_SIZE 256

void WinMainCRTStartup(void);

/* GetConsoleTitleA leaves no room for a terminator, so one is kept back. */
static void read_title(char *title)
{
    DWORD length = GetConsoleTitleA(title, TITLE_SIZE - 1);

    title[length < TITLE_SIZE ? length : 0] = '\0';
}

static HWND make_window(HINSTANCE instance)
{
    static char title[TITLE_SIZE];
    static char now[TITLE_SIZE];
    WNDCLASSA class_info = {0};

    class_info.lpfnWndProc = view_procedure;
    class_info.hInstance = instance;
    class_info.hIcon = LoadIconA(instance, MAKEINTRESOURCEA(1));
    class_info.hCursor = LoadCursorA(0, IDC_ARROW);
    class_info.hbrBackground = (HBRUSH) (COLOR_3DFACE + 1);
    class_info.lpszClassName = VIEW_CLASS;
    if (RegisterClassA(&class_info) == 0) {
        return 0;
    }

    /*
     * Made where the window system puts a new window and the size it makes
     * one (D2), which says the cell the text starts in (view_start).
     */
    read_title(title);

    /*
     * Windows 95's window clips its children (D2: style 16CF0000 once shown),
     * so the band is never drawn over the font list.
     */
    HWND window = CreateWindowExA(
        0, VIEW_CLASS, title, WS_OVERLAPPEDWINDOW | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, 0, 0, instance, 0);

    if (window != 0) {
        view_start(window);
    }

    /*
     * The kernel tells the window of every title set from now on; one set
     * while it was being made was told to nobody.
     */
    read_title(now);
    if (window != 0 && lstrcmpA(now, title) != 0) {
        SetWindowTextA(window, now);
    }

    return window;
}

void WinMainCRTStartup(void)
{
    HANDLE input = CreateFileA("CONIN$", GENERIC_READ | GENERIC_WRITE,
                               FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
    STARTUPINFOA startup;
    MSG message;
    BOOL closed = FALSE;

    if (input == INVALID_HANDLE_VALUE) {
        ExitProcess(EXIT_NO_CONSOLE);
    }
    keys_start(input);

    HINSTANCE instance = GetModuleHandleA(0);
    HWND window = make_window(instance);

    if (window == 0) {
        ExitProcess(EXIT_NO_WINDOW);
    }
    console_bar_create(window, instance, fonts_chosen());
    console_bar_menu(window);
    /* As its program was started: a console made hidden stays so (Q102RED com_hidden). */
    GetStartupInfoA(&startup);
    ShowWindow(window, (startup.dwFlags & STARTF_USESHOWWINDOW) != 0 ? startup.wShowWindow
                                                                      : SW_SHOWNORMAL);
    UpdateWindow(window);

    /*
     * The window's keys are the console's, given to it before they could
     * become characters; the font list's, while it has the focus, are its own.
     */
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        if (message.hwnd != window || !keys_take(&message)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        /*
         * A console that is gone takes its window with it. The window is
         * closed here, by its own thread, as any window is closed: whichever
         * window was active before it takes the foreground, where a process
         * ended with the active window leaves none (D2: Notepad was the
         * foreground again after Alt+F4 on a finished DOS box). It is looked
         * for after every message, a key's too: the news may have come while
         * one of the window's boxes was up, inside either.
         */
        if (!closed && view_console_gone()) {
            closed = TRUE;
            DestroyWindow(window);
        }
    }

    ExitProcess((UINT) message.wParam);
}
