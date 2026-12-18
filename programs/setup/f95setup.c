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
 * F95SETUP.EXE, the part of Setup that runs in Forever95 (ADR-455). At
 * Forever95's first start INIT runs it as the shell, as SETUP.EXE left
 * SYSTEM.INI's [boot] shell=: it covers the screen with Setup's backdrop,
 * takes Windows' programs from a source the user picks in its wizard, makes
 * SHELL.EXE the shell from then on, and restarts the machine into F95. Run
 * again later, from the Run box, it does the same work and just closes.
 */

#include "f95setup.h"

#define BACKDROP_CLASS "F95SetupBackdrop"
#define TITLE "Forever95 Setup"
#define DESKTOP_SHELL "SHELL.EXE"
/* The backdrop's blue in bands, lighter at the top and darker down the screen. */
#define BANDS 64
#define BLUE_TOP 224
#define BLUE_BOTTOM 24
#define TITLE_HEIGHT 36
#define TITLE_X 16
#define TITLE_Y 12
#define SHADOW 3

void WinMainCRTStartup(void);

static SetupState state;

static void paint_backdrop(HWND window)
{
    PAINTSTRUCT paint;
    RECT client;
    HDC dc = BeginPaint(window, &paint);

    GetClientRect(window, &client);
    for (int band = 0; band < BANDS; band++) {
        LONG height = client.bottom - client.top;
        RECT stripe = {client.left, client.top + height * band / BANDS, client.right,
                       client.top + height * (band + 1) / BANDS};
        HBRUSH brush =
            CreateSolidBrush(RGB(0, 0, BLUE_TOP - (BLUE_TOP - BLUE_BOTTOM) * band / (BANDS - 1)));

        FillRect(dc, &stripe, brush);
        DeleteObject(brush);
    }

    HFONT font = CreateFontA(-TITLE_HEIGHT, 0, 0, 0, FW_BOLD, TRUE, FALSE, FALSE, ANSI_CHARSET, 0,
                             0, 0, 0, "Times New Roman");
    HGDIOBJ before = SelectObject(dc, font);

    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(0, 0, 0));
    TextOutA(dc, TITLE_X + SHADOW, TITLE_Y + SHADOW, TITLE, sizeof(TITLE) - 1);
    SetTextColor(dc, RGB(255, 255, 255));
    TextOutA(dc, TITLE_X, TITLE_Y, TITLE, sizeof(TITLE) - 1);
    SelectObject(dc, before);
    DeleteObject(font);
    EndPaint(window, &paint);
}

static LRESULT WINAPI backdrop_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case WM_PAINT:
        paint_backdrop(window);
        return 0;
    case WM_ERASEBKGND:
        /* WM_PAINT covers all of it. */
        return 1;
    default:
        return DefWindowProcA(window, message, wparam, lparam);
    }
}

/* Forever95's first start: SYSTEM.INI's shell is still what SETUP.EXE set, not the desktop. */
static BOOL is_first_start(void)
{
    char shell[SETUP_PATH_SIZE];

    GetPrivateProfileStringA("boot", "shell", "", shell, sizeof(shell), "SYSTEM.INI");

    return lstrcmpiA(shell, DESKTOP_SHELL) != 0;
}

void WinMainCRTStartup(void)
{
    WNDCLASSA backdrop_class = {0};
    HWND backdrop;
    int result;

    state.instance = GetModuleHandleA(0);
    state.first_start = is_first_start();
    backdrop_class.lpfnWndProc = backdrop_proc;
    backdrop_class.hInstance = state.instance;
    backdrop_class.hCursor = LoadCursorA(0, IDC_ARROW);
    backdrop_class.lpszClassName = BACKDROP_CLASS;
    if (!RegisterClassA(&backdrop_class) || !setup_progress_register(state.instance)) {
        ExitProcess(1);
    }
    backdrop = CreateWindowExA(0, BACKDROP_CLASS, TITLE, WS_POPUP | WS_VISIBLE, 0, 0,
                               GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), 0, 0,
                               state.instance, 0);
    UpdateWindow(backdrop);
    result = setup_wizard_run(&state, backdrop);

    /*
     * The first start ends with the desktop as the shell, whether Setup
     * finished or was quit: Forever95 is installed either way, and Setup
     * can be run again. The write reaches the disk before the restart.
     */
    if (state.first_start) {
        WritePrivateProfileStringA("boot", "shell", DESKTOP_SHELL, "SYSTEM.INI");
        WritePrivateProfileStringA(0, 0, 0, "SYSTEM.INI");
        ExitWindowsEx(EWX_REBOOT, 0);
    }
    ExitProcess(result == SETUP_ID_NEXT ? 0 : 1);
}
