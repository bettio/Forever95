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
 * SHELL.EXE, the shell (ADR-220): the desktop and the taskbar, each made of
 * Explorer's windows. It asks the window system for what a taskbar needs:
 * the work area above the bar, minimized windows off the screen, and the
 * notices of the windows coming and going (RegisterShellHook). When it ends,
 * the screen is given back as it was.
 */

#include "shell.h"

/* SHELL.EXE's exit status when its windows could not be made. */
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define EXIT_NO_WINDOW 2U

void WinMainCRTStartup(void);

static Shell shell;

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

/* Where minimized windows go: off the screen while the bar shows them, on the desktop otherwise. */
static void arrange_minimized(int how)
{
    MINIMIZEDMETRICS metrics = {sizeof(metrics), 154, 0, 0, how};

    SystemParametersInfoA(SPI_SETMINIMIZEDMETRICS, sizeof(metrics), &metrics, 0);
}

int shell_screen_width(void)
{
    return GetSystemMetrics(SM_CXSCREEN);
}

int shell_screen_height(void)
{
    return GetSystemMetrics(SM_CYSCREEN);
}

int shell_bar_top(void)
{
    return shell_screen_height() - SHELL_BAR_HEIGHT;
}

/*
 * What a Run key names, started as the shell comes up, as Explorer starts it:
 * each value's command line, in the key's order (ADR-418). A person's own D:
 * names its batch file there, which puts back what installers left in
 * C:\WINDOWS\SYSTEM before a release's clean C:. PROVISIONAL: Windows 95's
 * order across the keys, its RunOnce and its StartUp folder are not measured.
 */
static void run_startup(HKEY root)
{
    HKEY key;

    if (RegOpenKeyA(root, "Software\\Microsoft\\Windows\\CurrentVersion\\Run", &key) != 0) {
        return;
    }
    for (DWORD index = 0;; index++) {
        char name[MAX_PATH];
        char command[2 * MAX_PATH];
        DWORD name_size = sizeof(name);
        DWORD size = sizeof(command);
        DWORD type = 0;
        LONG answer = RegEnumValueA(key, index, name, &name_size, 0, &type, (BYTE *) command, &size);

        if (answer == ERROR_MORE_DATA) {
            continue;
        }
        if (answer != 0) {
            break;
        }
        if (type == REG_SZ && command[0] != '\0') {
            WinExec(command, SW_SHOWNORMAL);
        }
    }
    RegCloseKey(key);
}

void WinMainCRTStartup(void)
{
    RECT work = {0, 0, shell_screen_width(), shell_bar_top()};
    MSG message;

    shell.instance = GetModuleHandleA(0);
    shell.logo = LoadImageA(shell.instance, MAKEINTRESOURCEA(SHELL_ICON_LOGO), IMAGE_ICON,
                            SHELL_LOGO_SIZE, SHELL_LOGO_SIZE, 0);
    shell.application = LoadIconA(0, IDI_APPLICATION);
    make_fonts();

    /* What a maximized window fills stops above the bar (ADR-185). */
    SystemParametersInfoA(SPI_SETWORKAREA, 0, &work, 0);
    arrange_minimized(ARW_HIDE);
    if (!shell_folders_start(shell.instance) || !shell_progman_start(shell.instance) ||
        !shell_desktop_make(shell.instance, &work) ||
        !shell_tray_make(&shell)) {
        ExitProcess(EXIT_NO_WINDOW);
    }
    shell_desktop_watch();
    /* Explorer's desktop takes the foreground as it appears (run 11's Q95PEERA fgc). */
    SetForegroundWindow(shell_desktop());
    run_startup(HKEY_LOCAL_MACHINE);
    run_startup(HKEY_CURRENT_USER);

    while (GetMessageA(&message, 0, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }

    /* The whole screen given back to whatever runs after the shell. */
    shell_tray_end();
    SystemParametersInfoA(SPI_SETWORKAREA, 0, 0, 0);
    arrange_minimized(ARW_BOTTOMLEFT);
    ExitProcess(0);
}
