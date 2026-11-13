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
 * SHELL.EXE's taskbar window and its loop (ADR-186). Init starts it as the
 * boot's shell when SYSTEM.INI names it; it ends when Shut Down is chosen,
 * and init then asks what to do, as for any shell that ends.
 *
 * The bar is topmost, and asks for minimized windows to be hidden
 * (ARW_HIDE), so that their buttons are where they are found again
 * (ADR-187, ADR-188). A shortcut this version takes, to go when what it
 * stands in for is built: the windows are listed again on a timer (there
 * are no shell notifications).
 */

#include "shell.h"

#define EXIT_NO_WINDOW 2U

/* Windows 95's name for the taskbar's class, which programs look for. */
#define BAR_CLASS "Shell_TrayWnd"

/* How often the windows and the clock are looked at. */
#define POLL_TIMER 1
#define POLL_MS 500U

void WinMainCRTStartup(void);

static Shell shell;

static void poll(void)
{
    if (shell_tasks_refresh(&shell.tasks, shell.bar)) {
        InvalidateRect(shell.bar, 0, FALSE);
    }
    if (shell_clock_update(&shell)) {
        RECT clock = shell_clock_rect();

        InvalidateRect(shell.bar, &clock, FALSE);
    }
}

static void pressed(LPARAM lparam)
{
    POINT point = {(short) (lparam & 0xFFFF), (short) ((lparam >> 16) & 0xFFFF)};
    RECT start = shell_start_rect();
    int task;

    if (point.x >= start.left && point.x < start.right && point.y >= start.top &&
        point.y < start.bottom) {
        shell.start_down = TRUE;
        InvalidateRect(shell.bar, &start, FALSE);
        UpdateWindow(shell.bar);
        if (!shell_start_menu(&shell)) {
            DestroyWindow(shell.bar);
            return;
        }
        shell.start_down = FALSE;
        InvalidateRect(shell.bar, &start, FALSE);
        return;
    }

    /*
     * A button minimizes the window in front, restores a minimized one, and
     * brings any other to the front, as Windows 95's taskbar does. The
     * commands are posted: the window is another program's, and its own
     * thread minimizes or restores it.
     */
    task = shell_task_at(&shell.tasks, point);
    if (task >= 0) {
        HWND window = shell.tasks.tasks[task].window;

        if (IsIconic(window)) {
            PostMessageA(window, WM_SYSCOMMAND, SC_RESTORE, 0);
            SetForegroundWindow(window);
        } else if (window == shell.tasks.front) {
            PostMessageA(window, WM_SYSCOMMAND, SC_MINIMIZE, 0);
        } else {
            SetForegroundWindow(window);
        }
        poll();
    }
}

static LRESULT WINAPI bar_procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case WM_PAINT: {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(hwnd, &paint);

        shell_paint(&shell, dc);
        EndPaint(hwnd, &paint);
        return 0;
    }
    case WM_TIMER:
        poll();
        return 0;
    case WM_LBUTTONDOWN:
        pressed(lparam);
        return 0;
    case WM_MEASUREITEM:
        shell_start_measure((MEASUREITEMSTRUCT *) lparam);
        return TRUE;
    case WM_DRAWITEM:
        shell_start_draw(&shell, (const DRAWITEMSTRUCT *) lparam);
        return TRUE;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcA(hwnd, message, wparam, lparam);
    }
}

static HWND make_bar(HINSTANCE instance)
{
    static WNDCLASSA class_info;

    class_info.lpfnWndProc = bar_procedure;
    class_info.hInstance = instance;
    class_info.hIcon = shell.logo;
    class_info.hCursor = LoadCursorA(0, IDC_ARROW);
    class_info.hbrBackground = (HBRUSH) (COLOR_3DFACE + 1);
    class_info.lpszClassName = BAR_CLASS;
    if (RegisterClassA(&class_info) == 0) {
        return 0;
    }

    /* A tool window, so no taskbar button stands for the taskbar itself, and above every other. */
    return CreateWindowExA(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, BAR_CLASS, "", WS_POPUP, 0, SHELL_BAR_TOP,
                           SHELL_SCREEN_WIDTH, SHELL_BAR_HEIGHT, 0, 0, instance, 0);
}

/* The faces the bar writes in: its buttons' and the Start button's bold. */
static void make_fonts(void)
{
    shell.normal = GetStockObject(DEFAULT_GUI_FONT);
    shell.bold = CreateFontA(-11, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, ANSI_CHARSET, 0, 0, 0,
                             0, "MS Sans Serif");
    if (shell.bold == 0) {
        shell.bold = shell.normal;
    }
}

/* Where minimized windows go: hidden while the bar shows them, on the desktop otherwise. */
static void arrange_minimized(int how)
{
    MINIMIZEDMETRICS metrics = {sizeof(metrics), 154, 0, 0, how};

    SystemParametersInfoA(SPI_SETMINIMIZEDMETRICS, sizeof(metrics), &metrics, 0);
}

void WinMainCRTStartup(void)
{
    RECT work = {0, 0, SHELL_SCREEN_WIDTH, SHELL_BAR_TOP};
    MSG message;

    shell.instance = GetModuleHandleA(0);
    shell.logo = LoadIconA(shell.instance, MAKEINTRESOURCEA(1));
    shell.application = LoadIconA(0, IDI_APPLICATION);
    make_fonts();
    shell.bar = make_bar(shell.instance);
    if (shell.bar == 0) {
        ExitProcess(EXIT_NO_WINDOW);
    }

    /* What a maximized window fills stops above the bar (ADR-185). */
    SystemParametersInfoA(SPI_SETWORKAREA, 0, &work, 0);
    arrange_minimized(ARW_HIDE);
    shell_tasks_refresh(&shell.tasks, shell.bar);
    shell_clock_update(&shell);
    ShowWindow(shell.bar, SW_SHOWNOACTIVATE);
    UpdateWindow(shell.bar);
    SetTimer(shell.bar, POLL_TIMER, POLL_MS, 0);

    while (GetMessageA(&message, 0, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }

    /* The whole screen given back to whatever runs after the shell. */
    SystemParametersInfoA(SPI_SETWORKAREA, 0, 0, 0);
    arrange_minimized(ARW_BOTTOMLEFT);
    ExitProcess(0);
}
